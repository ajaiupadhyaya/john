#pragma once

#include <Arduino.h>

struct CtaTrain {
  char run_id[12];
  char route[8];
  int8_t direction;
  int32_t next_station_id;
  char next_station_name[48];
  bool valid;
};

void cta_api_init();

/** Fetch live positions for all enabled routes (blocking HTTP; call WDT reset before if needed). */
bool cta_api_fetch_trains();

/** Copy last successful train list (may be stale). */
size_t cta_api_copy_trains(CtaTrain* out, size_t max_out);

size_t cta_api_train_count();

uint32_t cta_api_stale_count();
void cta_api_reset_stale();
uint32_t cta_api_last_success_ms();
const char* cta_api_last_error_message();
