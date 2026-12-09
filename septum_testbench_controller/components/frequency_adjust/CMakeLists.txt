idf_component_register(
  SRCS "frequency_adjust.c"
  INCLUDE_DIRS "include"
  PRIV_REQUIRES esp_driver_pcnt esp_driver_gpio esp_timer display_component
)
