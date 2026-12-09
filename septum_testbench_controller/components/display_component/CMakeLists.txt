idf_component_register(
  SRCS "display_component.c"
  INCLUDE_DIRS "include"
  PRIV_REQUIRES esp_lcd driver espressif__esp_lvgl_port esp_timer
)
