idf_component_register(
  SRCS "main.c"
  INCLUDE_DIRS "."
  PRIV_REQUIRES
    display_component
    relay_controller
    esp_timer
    esp_adc
    pressure_sensor
    adc_hub
    frequency_adjust
)

