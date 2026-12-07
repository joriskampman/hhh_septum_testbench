#include "esp_check.h"
#include "adc_hub.h"

#define UNITS 2
static adc_oneshot_unit_handle_t handles[UNITS];

adc_oneshot_unit_handle_t adc_hub_get(adc_unit_t unit) {
  if (!handles[unit]) {
    adc_oneshot_unit_init_cfg_t cfg = {
      .unit_id = unit,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&cfg, &handles[unit]));
  }
  return handles[unit];
}
