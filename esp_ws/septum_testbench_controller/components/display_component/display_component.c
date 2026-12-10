/* display.c

   Contains all headers and code to display the current settings and running time

author: Joris Kampman, fall 2026
*/
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_lvgl_port_disp.h"
#include "include/lvgl/core/lv_obj_pos.h"
#include "include/lvgl/display/lv_display.h"
#include "include/lvgl/draw/lv_palette.h"
#include "lvgl.h"
#include "esp_timer.h"


#define LCD_HOST SPI3_HOST
#define PIN_SCLK 18
#define PIN_MOSI 23
#define PIN_CS 5
#define PIN_DC 21
#define PIN_RST 22
#define H_RES 240
#define V_RES 320
#define LINES 32

static lv_obj_t* s_uptime;
static const char* TAG = "LCD_DISP";

static void uptime_cb(lv_timer_t* t) {
  uint32_t s = esp_timer_get_time()/1000000;
  lv_label_set_text_fmt(s_uptime, "ON: %02lu:%02lu:%02lu",
      (unsigned long)(s/3600),
      (unsigned long)((s/60)%60),
      (unsigned long)(s%60));
}


void display_start(void) {
  ESP_LOGI(TAG, "Starting LCD display");

  spi_bus_config_t bus = {
    .sclk_io_num = PIN_SCLK,
    .mosi_io_num = PIN_MOSI,
    .miso_io_num = -1,
    .quadwp_io_num = -1,
    .quadhd_io_num = -1,
    .max_transfer_sz = H_RES*V_RES*sizeof(uint16_t),
  };
  ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &bus, SPI_DMA_CH_AUTO));

  esp_lcd_panel_io_handle_t io = NULL;
  esp_lcd_panel_io_spi_config_t io_cfg = {
    .dc_gpio_num = PIN_DC,
    .cs_gpio_num = PIN_CS,
    .pclk_hz = 10*1000*1000,
    .lcd_cmd_bits = 8,
    .lcd_param_bits = 8,
    .spi_mode = 0,
    .trans_queue_depth = 10,
  };
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &io_cfg, &io));

  esp_lcd_panel_handle_t panel = NULL;
  esp_lcd_panel_dev_config_t panel_cfg = {
    .reset_gpio_num = PIN_RST,
    .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
    .bits_per_pixel = 16,
  };
  ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_cfg, &panel));
  ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
  ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
  ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, true));  // apparently often needed for these panels
  ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

  // 1. LVGL-port starting (initiates mutex creation)
  const lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
  ESP_ERROR_CHECK(lvgl_port_init(&lvgl_cfg));

  // 2. register display
  const lvgl_port_display_cfg_t disp_cfg = {
    .io_handle = io,
    .panel_handle = panel,
    .buffer_size = H_RES*40,
    .double_buffer = true,
    .hres = H_RES,
    .vres = V_RES,
    .monochrome = false,
    .color_format = LV_COLOR_FORMAT_RGB565,
    .rotation = {
      .swap_xy = false,
      .mirror_x = false,
      .mirror_y = false,
    },
    .flags = {
      .buff_dma = true,
      .swap_bytes = true,
    },
  };
  lv_display_t* disp = lvgl_port_add_disp(&disp_cfg);
  ESP_ERROR_CHECK(disp ? ESP_OK : ESP_FAIL);

  // 3. now call LVGL
  lvgl_port_lock(0);
  lv_obj_t* title = lv_label_create(lv_screen_active());
  lv_label_set_text(title, "-- Sarah's Septums --");
  // lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);

  s_uptime = lv_label_create(lv_screen_active());
  // lv_obj_set_style_text_font(s_uptime, &lv_font_montserrat_12, 0);
  lv_obj_set_style_text_color(s_uptime, lv_palette_main(LV_PALETTE_BLUE), 0);
  lv_obj_align_to(s_uptime, title, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 4);
  lv_timer_create(uptime_cb, 1000, NULL);
  uptime_cb(NULL);

  lv_obj_t* s_bpm = lv_label_create(lv_screen_active());
  lv_label_set_text_fmt(s_bpm, "Pump frequency: %d bpm", (int)70.0);
  lv_obj_align_to(s_bpm, s_uptime, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 4);

  lvgl_port_unlock();


  /* // display some lines
  uint16_t* buf = heap_caps_malloc(H_RES*LINES*2, MALLOC_CAP_DMA);
  uint16_t colors[] = {0xF800, 0x07E0, 0x001F};  // red, green blue (rgb565)
  for (int y = 0; y < V_RES; y += LINES) {
    uint16_t c = colors[(y/LINES)%3];
    for (int i = 0; i < H_RES*LINES; i++) {
      buf[i] = c;
    }
    esp_lcd_panel_draw_bitmap(panel, 0, y, H_RES, y + LINES, buf);
  } */

  // try some text via lvgl
}
