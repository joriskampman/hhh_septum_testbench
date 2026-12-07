/*
header file for the pressure_sensor component

author: Joris Kampman, fall 2026
*/
#pragma once
#include <stdint.h>
#include <stdbool.h>

#define PRES_SENS_N_ADC_SAMPLES 64

typedef struct {
  float mean;
  float sigma;
  float spread;
  float ratio;
  bool active;
} pres_sens_stats_t;

void mean_calc(float* mean);
void spread_calc(float* spread);
void print_buffer(uint8_t nof_to_show);
void pres_sens_start(void);

