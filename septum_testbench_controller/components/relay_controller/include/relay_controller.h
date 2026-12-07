#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/i2c_master.h"

#ifdef __cplusplus
extern "C" {
#endif

// functions
esp_err_t relay_controller_init(void);

uint8_t scan_for_i2c_relay_device(i2c_master_bus_handle_t s_bus_handle);

esp_err_t relay_controller_set_channel(int channel, bool on);

esp_err_t relay_controller_set_via_mask(uint8_t mask);

esp_err_t relay_controller_unset_all(void);

esp_err_t enable_grip_mode(void);

esp_err_t enable_release_mode(void);

esp_err_t enable_relax_mode(void);

#ifdef __cplusplus
}
#endif
