/*
frequency_adjust.c

contains code to use a pot-meter or similar to adjust the frequency

author: Joris Kampman, fall 2026
*/
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "frequency_adjust.h"
#include "driver/pulse_cnt.h"  // pcnt things
#include "driver/gpio.h"
#include "hal/gpio_types.h"
#include "hal/pcnt_types.h"
#include "portmacro.h"
#include "display_component.h"


#define PCNT_LOW_LIMIT -100
#define PCNT_HIGH_LIMIT 100
#define POLLING_MS 100
#define PCNT_CHN_GPIO_A 25
#define PCNT_CHN_GPIO_B 26
#define RESET_GPIO 27
#define DEBOUNCE_US 20000  // 20 ms
#define TASK_PRIO 5
#define PUMP_BPM_INC_PER_CNT 5.0f
#define PUMP_BPM_MIN 30.0f
#define PUMP_BPM_MAX 160.0f

static SemaphoreHandle_t s_mtx_bpm;  // for pump_bpm
static const char* TAG = "FREQ_ADJ";
static const float pump_bpm_reset = 70.0f;
static float pump_bpm = pump_bpm_reset;
static TaskHandle_t s_reset_task;


// new struct for passing pointers to task function
typedef struct {
  QueueHandle_t queue;
  pcnt_unit_handle_t pcnt_unit;
} freq_adj_ctx_t;
static freq_adj_ctx_t s_ctx;


static inline float clamp_bpm(float val) {
  return val < PUMP_BPM_MIN ? PUMP_BPM_MIN : (val > PUMP_BPM_MAX ? PUMP_BPM_MAX : val);
}

// interrupt signal
static void IRAM_ATTR sig_isr(void* arg) {
  BaseType_t woken = pdFALSE;
  vTaskNotifyGiveFromISR(s_reset_task, &woken);
  portYIELD_FROM_ISR(woken);
}


static void reset_task(void *arg) {
  int64_t last_us = 0;
  while (1) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    int64_t now_us = esp_timer_get_time();
    if (now_us - last_us < DEBOUNCE_US) {
      continue;
    }
    last_us = now_us;

    xSemaphoreTake(s_mtx_bpm, portMAX_DELAY);
    pump_bpm = pump_bpm_reset;
    xSemaphoreGive(s_mtx_bpm);
    ESP_LOGI(TAG, "Falling edge: frequency reset to %.0f", pump_bpm_reset);
  }
}
// setters and getters
float pump_freq_bpm_get(void) {
  return pump_bpm;
}


// watchpoints
static bool pcnt_on_reach(pcnt_unit_handle_t pcnt_unit,
                          const pcnt_watch_event_data_t* edata,
                          void* user_ctx) {
  QueueHandle_t queue = (QueueHandle_t)user_ctx;
  // send event data to queue, from this interrupt callback
  xQueueSendFromISR(queue, &(edata->watch_point_value), NULL);
  return false;  // false: no high priority task was woken
}



void freq_adj_task(void* arg) {

  s_mtx_bpm = xSemaphoreCreateMutex();  // create the actual mutex
  
  // handle arguments
  freq_adj_ctx_t* ctx = (freq_adj_ctx_t*)arg;


  int pulse_count = 0;
  int event_count = 0;

  float pump_bpm_new;
  // some variables
  while (1) {
    ESP_ERROR_CHECK(pcnt_unit_get_count(ctx->pcnt_unit, &pulse_count));
    ESP_LOGI(TAG, "pulse count: %d", pulse_count);
    pump_bpm_new = pump_bpm + (float)pulse_count*PUMP_BPM_INC_PER_CNT;
    xSemaphoreTake(s_mtx_bpm, portMAX_DELAY);
    pump_bpm = clamp_bpm(pump_bpm_new);
    if (pump_bpm_new != pump_bpm) {
      ESP_LOGW(TAG, "Some frequency clamping occurred! %.0f was clamped to %.0f",
          pump_bpm_new, pump_bpm);
    }
    ESP_LOGI(TAG, "--> new pump rhythm: %.0f [bpm]", pump_bpm);
    xSemaphoreGive(s_mtx_bpm);
    pcnt_unit_clear_count(ctx->pcnt_unit);

    // check the difference with the last one.. just add the delta
    printf("  --> pump rhythm (reset value): %.0f [bpm]\n", pump_bpm_reset);
    printf("  --> pump rhythm: %.0f [bpm]\n", pump_bpm);
  }  // while (1)
}  // task definition

void freq_adj_start(void) {
  // initialization
  ESP_LOGI(TAG, "initialized PCNT unit");
  pcnt_unit_config_t unit_cfg = {
    .low_limit = PCNT_LOW_LIMIT,
    .high_limit = PCNT_HIGH_LIMIT,
  };
  pcnt_unit_handle_t pcnt_unit;
  
  // create the new PCNT unit
  ESP_ERROR_CHECK(pcnt_new_unit(&unit_cfg, &pcnt_unit));

  // set glitch filter
  ESP_LOGI(TAG, "Setting glitch filter");
  pcnt_glitch_filter_config_t filt_cfg = {
    .max_glitch_ns = 1000,
  };
  ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(pcnt_unit, &filt_cfg));

  // enable pullup resistors in gpios
  ESP_LOGI(TAG, "Enabling internal pullups for all 3 GPIOs");
  ESP_ERROR_CHECK(gpio_pullup_en(PCNT_CHN_GPIO_A));
  ESP_ERROR_CHECK(gpio_pullup_en(PCNT_CHN_GPIO_B));


  // create a pcnt channel
  ESP_LOGI(TAG, "install pcnt channel");

  pcnt_chan_config_t pcnt_chn_cfg = {
    .edge_gpio_num = PCNT_CHN_GPIO_A,
    .level_gpio_num = PCNT_CHN_GPIO_B,  // -1 means virtual/not used
  };

  pcnt_channel_handle_t pcnt_chn;
  ESP_ERROR_CHECK(pcnt_new_channel(pcnt_unit, &pcnt_chn_cfg, &pcnt_chn));
  
  // add the actions to take
  // A rising + B low = +1
  // A rising + B high = -1
  ESP_LOGI(TAG, "Set directional change actions");
  
  // arguments order: channel handle, rising edge action, falling edge action
  ESP_ERROR_CHECK(pcnt_channel_set_edge_action(pcnt_chn, PCNT_CHANNEL_EDGE_ACTION_INCREASE,
        PCNT_CHANNEL_EDGE_ACTION_HOLD));
  // arguments: channel handle, high level, low level
  ESP_ERROR_CHECK(pcnt_channel_set_level_action(pcnt_chn, PCNT_CHANNEL_LEVEL_ACTION_INVERSE,
        PCNT_CHANNEL_LEVEL_ACTION_KEEP));
  
  // add watchpoints when the limits are reached!
  ESP_ERROR_CHECK(pcnt_unit_add_watch_point(pcnt_unit, 0));  // watched when crossing zero
  ESP_ERROR_CHECK(pcnt_unit_add_watch_point(pcnt_unit, PCNT_LOW_LIMIT));
  ESP_ERROR_CHECK(pcnt_unit_add_watch_point(pcnt_unit, PCNT_HIGH_LIMIT));
  
  pcnt_event_callbacks_t cbs = {
    .on_reach = pcnt_on_reach,
  };
  QueueHandle_t queue = xQueueCreate(10, sizeof(int));  // 10 items in queue accepted
  // place events in the queue
  ESP_ERROR_CHECK(pcnt_unit_register_event_callbacks(pcnt_unit, &cbs, queue));


  // start the show
  ESP_LOGI(TAG, "enable pcnt unit");
  ESP_ERROR_CHECK(pcnt_unit_enable(pcnt_unit));
  ESP_LOGI(TAG, "clear pcnt unit");
  ESP_ERROR_CHECK(pcnt_unit_clear_count(pcnt_unit));
  ESP_LOGI(TAG, "start pcnt unit");
  ESP_ERROR_CHECK(pcnt_unit_start(pcnt_unit));

  // create a task
  s_ctx.queue = queue;
  s_ctx.pcnt_unit = pcnt_unit;

  xTaskCreate(freq_adj_task, "frequency_adjust", 3072, &s_ctx, TASK_PRIO, NULL);


  //---------------------- interrupt to reset the frequency ------------------------
  xTaskCreate(reset_task, "reset_task", 3072, NULL, 10, &s_reset_task);

  gpio_config_t io = {
    .pin_bit_mask = 1ULL << RESET_GPIO,
    .mode = GPIO_MODE_INPUT,
    .pull_up_en = GPIO_PULLUP_ENABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_NEGEDGE,
  };
  ESP_ERROR_CHECK(gpio_config(&io));

  ESP_ERROR_CHECK(gpio_install_isr_service(0));
  ESP_ERROR_CHECK(gpio_isr_handler_add(RESET_GPIO, sig_isr, NULL));


}

