#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "hal/adc_types.h"
#include "soc/adc_channel.h"
#include "esp_adc/adc_oneshot.h"

// public interfaces for my components
#include "relay_controller.h"
#include "adc_hub.h"
#include "pressure_sensor.h"
#include "frequency_adjust.h"
#include "display_component.h"


static const char *TAG = "APP_MAIN";
QueueHandle_t queue = NULL;

static uint16_t pres_sens_adc_raw[2][10];

void app_main(void) {
  ESP_LOGI(TAG, "Application starting ..");

  // 1 -  initialize hardware modules
  // ESP_ERROR_CHECK(relay_controller_init());

  ESP_LOGI(TAG, "All modules initialized! Starting main loop ..");

  // 2 - main application loop (thin, delegate work to components)
  /* 
  uint8_t irel;
  uint8_t counter = 0;  // test relay
  uint8_t max_relays = 4;
  uint32_t delay_ms = 800;
  
  // define test pattern
  uint8_t mask = 0;  // starts at 0
  uint8_t timeout_s = 5;
  int64_t run_duration_s = 20;
  bool done = false;
  int64_t deadline = esp_timer_get_time() + run_duration_s*1000000LL;
  ESP_LOGI(TAG, "Deadline set at %lld [us]", deadline);
  bool wrap_up = false; 

  adc_oneshot_unit_handle_t adc1_handle;
  adc_oneshot_unit_init_cfg_t init_cfg1 = {
    .unit_id = ADC_UNIT_1,
    .ulp_mode = ADC_ULP_MODE_DISABLE,
  };
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_cfg1, &adc1_handle));

  adc_oneshot_chan_cfg_t pres_adc_chn_cfg = {
    .atten = ADC_ATTEN_DB_0,
    .bitwidth = ADC_BITWIDTH_DEFAULT,
  };
  ESP_ERROR_CHECK(adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL_4, &pres_adc_chn_cfg));

  */
  // start pressure sensor (pres_sens) task
  // pres_sens_start();
  // freq_adj_start(); 
  QueueHandle_t queue = xQueueCreate(5, sizeof(float));
  
  ESP_LOGI(TAG, "Attempting to start DISPLAY");
  display_start();
  // relay_controller_start();

  /*

  while (1) {
    done = (bool)(deadline < esp_timer_get_time());
    ESP_LOGI(TAG, "done = %d", done);
    while (!done) {
      ESP_LOGI(TAG, "Remaining time %lld [us]", deadline - esp_timer_get_time());
      enable_grip_mode();
      vTaskDelay(pdMS_TO_TICKS(delay_ms));  // hold for a while
      enable_relax_mode();
      vTaskDelay(pdMS_TO_TICKS(10));
      enable_release_mode();
      vTaskDelay(pdMS_TO_TICKS(delay_ms));
      enable_relax_mode();
      vTaskDelay(pdMS_TO_TICKS(10));
      done = (bool)(deadline < esp_timer_get_time());
      ESP_LOGI(TAG, "done = %d", done);
      wrap_up = true;
    }
    
    if (wrap_up) {
      relay_controller_unset_all();
      ESP_LOGI(TAG, "Opened all relays. Pump dead!");
      wrap_up = false;
    }
    vTaskDelay(pdMS_TO_TICKS(100));
    ESP_LOGI(TAG, "waiting ..");

    // test the pressure sensor
    ESP_ERROR_CHECK(adc_oneshot_read(adc1_handle, ADC_CHANNEL_4, &adc_raw[0][0]));
    ESP_LOGI(TAG, "ADC raw data value: %d", adc_raw[0][0]);
  }
  */
}

