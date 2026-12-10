/*
This contains the code for the pressure sensor and all that belongs to it

author: E.J.J. (Joris) Kampman, fall 2026
*/
#include <math.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/projdefs.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"

#include "pressure_sensor.h"
#include "adc_hub.h"

#define N 64
#define MASK (N - 1);
#define F_SAMPLE_HZ 5.0f
#define LOG_EVERY_X_S 2.0f
#define ADC_CH ADC_CHANNEL_4

static const char* TAG = "PRES_SENS";
static uint16_t buf[N];
static uint32_t idx, count, s1;
static uint64_t s2;
size_t len_buf = N;
static pres_sens_stats_t stats;

// what does this do?
static void push(uint16_t x) {
  uint16_t old = buf[idx];
  s1 += x;
  s1 -= old;
  
  s2 += (uint32_t)x*x;
  s2 -= (uint32_t)old*old;

  buf[idx] = x;
  idx = (idx + 1) & MASK;
  if (count < N) {
    count++;
  }
}


// spread_calc: calculate the spread between peaks
void spread_calc(float *spread) {
  int32_t max1 = -1;
  int32_t max2 = -1;
  int32_t min1 = 65536;
  int32_t min2 = 65536;

  for (int i = 0; i < N; i++) {
    int32_t v = buf[i];

    // if value larger than max1, move max1 to max2 and replace
    if (v > max1) {
      max2 = max1;
      max1 = v;
    } else if (v > max2) {
      max2 = v;
    }

    if (v < min1) {
      min2 = min1;
      min1 = v;
    } else if (v < min2) {
      min2 = v;
    }
  }
  *spread = 0.5*((float)(max1 + max2) - (float)(min1 + min2));
}

void mean_calc(float* mean) {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < N; i++) {
    sum += (uint32_t)buf[i];
  }
  *mean = ((float)sum)/N;
}

void print_buffer(uint8_t nof_to_show) {
  // print part of the buffer
  size_t start;
  if (idx < nof_to_show) {
    start = len_buf - (nof_to_show - idx);
    for (size_t i = start; i < len_buf; i++) {
      printf("%u ", buf[i]);
    }
  }
  start = (idx >= nof_to_show) ? (idx - nof_to_show) : 0;
  for (size_t i = start; i < idx; i++) {
    printf("%u ", buf[i]);
  }
  printf("\n");
}


static void pres_sens_task(void *arg) {

  // get the adc_unit handle
  adc_oneshot_unit_handle_t adc_unit = (adc_oneshot_unit_handle_t)arg;

  // initialize some values
  TickType_t last = xTaskGetTickCount();
  uint32_t n_samples = 0;
  bool active = false;

  // infinite while loop
  while(1) {
    vTaskDelayUntil(&last, pdMS_TO_TICKS(1000.0f/F_SAMPLE_HZ));

    int raw;  // new declaration to keep it 'fresh'
    ESP_ERROR_CHECK(adc_oneshot_read(adc_unit, ADC_CH, &raw));
    ESP_LOGI(TAG, "pressure raw value: %d", raw);

    // push the value into the buffer
    push((uint16_t) raw);
    // ESP_LOGI(TAG, "pushed at index %d", idx);

    // print the last 8 in the buffer
    // print_buffer(12);
    spread_calc(&stats.spread);
    mean_calc(&stats.mean);

    ESP_LOGI(TAG, "mean: %f, spread: %f", stats.mean, stats.spread);
  }
}


void pres_sens_start(void) {

  adc_oneshot_unit_handle_t adc_unit = adc_hub_get(ADC_UNIT_1);

  adc_oneshot_chan_cfg_t chn_cfg = {
    .atten = ADC_ATTEN_DB_2_5,
    .bitwidth = ADC_BITWIDTH_DEFAULT,
  };
  ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_unit, ADC_CH, &chn_cfg));

  // create this as task
  xTaskCreate(pres_sens_task, "pressure_sensor", 3072, (void*)adc_unit, 5, NULL);

}
