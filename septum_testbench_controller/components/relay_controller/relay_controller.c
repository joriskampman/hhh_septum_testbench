// relay_controller.c
#include "relay_controller.h"
#include "freertos/idf_additions.h"
#include "freertos/projdefs.h"
#include "frequency_adjust.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_check.h"


static const char *TAG = "RELAY_CONTROL"; 
static relay_cfg_t rel_cfg;
static i2c_master_bus_handle_t s_bus_handle = NULL;
static i2c_master_dev_handle_t s_dev_handle = NULL;



// some defines
#define CMD_CHANNEL_CTRL 0x10       // set 1 or more relay channels
#define RELAY_I2C_ADDR    0x11      // example find out on device wiki (0x11 or 0x12)
#define I2C_TIMEOUT_MS    100       // timeout for i2c messages on reception
#define RELAY_I2C_SPEED   100000    // 100 kHz (see wiki)

#define CMD_SAVE_I2C_ADDR 0x11      // set the wanted i2c device address
#define CMD_READ_I2C_ADDR 0x12      // reads the (saved) i2c address
#define CMD_READ_FIRMWARE_VER 0x13  // reads the current firmware version

#define CMD_CBOX_RELEASE  0b1101u  // means relay 1= off, and relays 0, 2, 4 are ON
#define CMD_CBOX_GRIP     0b0100u
#define CMD_CBOX_RELAX    0b1001u

static esp_err_t relay_controller_init(void) {

  const i2c_master_bus_config_t bus_cfg = {
    .i2c_port = I2C_NUM_0,  // auto-select available port
    .sda_io_num = 21,  // default SDA pin
    .scl_io_num = 22,  // default SCL pin
    .clk_source = I2C_CLK_SRC_DEFAULT,
    .glitch_ignore_cnt = 7,
    .flags.enable_internal_pullup = true,  // enable internal pullup
  };
  ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &s_bus_handle),
                      TAG, "Failed to create i2c bus");

  
  // search the device address
  uint8_t relay_i2c_addr = 0xff;
  for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
    if (i2c_master_probe(s_bus_handle, addr, 50) == ESP_OK) {
      relay_i2c_addr = addr;
      break;
    }
  }
  if (relay_i2c_addr == 0xff) {
    ESP_LOGE(TAG, "I2C device not found (address returned 0x%0x)", relay_i2c_addr);
  } else {
    ESP_LOGI(TAG, "Address found: 0x%0x", relay_i2c_addr);
    if (relay_i2c_addr != RELAY_I2C_ADDR) {
      ESP_LOGE(TAG, "The device address found (0x%02x) is not equal to what is expected (0x%02x)",
          relay_i2c_addr, RELAY_I2C_ADDR);
    } else {
      ESP_LOGI(TAG, "Device 'Grove 4x SPDT board' found at address 0x%0x", relay_i2c_addr);
    }
  }
  
  // add a device on the bus with the address obtained
  const i2c_device_config_t dev_cfg = {
    .dev_addr_length = I2C_ADDR_BIT_LEN_7,
    .device_address = 0x11,
    .scl_speed_hz = RELAY_I2C_SPEED,
  };
  ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(s_bus_handle, &dev_cfg, &s_dev_handle),
                      TAG, "Failed to add relay device");
  ESP_LOGI(TAG, "Relay controller initialized at address 0x%02x", relay_i2c_addr);
  return ESP_OK;
}


static uint8_t scan_for_i2c_device(i2c_master_bus_handle_t s_bus_handle) {
  for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
    if (i2c_master_probe(s_bus_handle, addr, 50) == ESP_OK) {
      return addr;
    }
  }  // for: all addressess
  return 0x00;
}  // fcn: scan_i2c_device


static esp_err_t relay_controller_set_channel(int channel, bool on) {
  // TODO: read-modify-write the relay expander's output register
  // for now this is a placeholder
  uint8_t buf[2];
  buf[0] = CMD_CHANNEL_CTRL;
  buf[1] = (uint8_t)(on ? (1u << channel) : 0);
  printf("value = %" PRIu8 " (0x%02" PRIx8 ")\n", buf[1], buf[1]);
  return i2c_master_transmit(s_dev_handle, buf, sizeof(buf), I2C_TIMEOUT_MS);
}


static esp_err_t relay_controller_set_via_mask(uint8_t mask) {
  uint8_t buf[] = {CMD_CHANNEL_CTRL, mask};
  return i2c_master_transmit(s_dev_handle, buf, sizeof(buf), I2C_TIMEOUT_MS);
}


static esp_err_t relay_controller_unset_all(void) {
  uint8_t buf[] = {CMD_CHANNEL_CTRL, 0};
  return i2c_master_transmit(s_dev_handle, buf, sizeof(buf), I2C_TIMEOUT_MS);
}


static esp_err_t enable_grip_mode() {
  // enable grip mode
  // 00100
  return relay_controller_set_via_mask(CMD_CBOX_GRIP);
}


static esp_err_t enable_release_mode(void) {
  // enable release mode
  // bits: 10101
  return relay_controller_set_via_mask(CMD_CBOX_RELEASE);
}


static esp_err_t enable_relax_mode(void) {
  // enable RELAX mode
  // transition of bits 1 and 5 from high to low or low to high. bit 3 must be low
  return relay_controller_set_via_mask(CMD_CBOX_RELAX);
}

static void relay_controller_task(void* arg) {

  while (1) {
    vTaskDelay(pdMS_TO_TICKS(1000.0f));
    ESP_LOGI(TAG, "waiting ...");
  }
}


// start the relay controller
void relay_controller_start(void) {
  xTaskCreate(relay_controller_task, "relay_controller", 3072, NULL, 5, NULL);
}
