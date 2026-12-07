idf_component_register(
  SRCS "pressure_sensor.c"
  INCLUDE_DIRS "include"
  PRIV_REQUIRES adc_hub esp_adc
)
