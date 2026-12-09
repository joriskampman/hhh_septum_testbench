/* frequency_adjust.h */
#pragma once

typedef struct {
  float start_freq_bpm;
  float min_freq_bpm;
  float max_freq_bpm;
} freq_cfg_t;

float pump_freq_bpm_get(void);

void freq_adj_start(void);

