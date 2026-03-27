#pragma once

#include <Arduino.h>

/** Load mapping from LittleFS /red_line_map.json or embedded fallback. */
bool station_mapper_init();

/** Resolve CTA MAP_ID (nextStaId) to physical LED index, or -1. */
int16_t station_mapper_led_for_map_id(int32_t map_id);

/** Resolve station name from API (nextStaNm) to LED index; case-insensitive, alias-aware. */
int16_t station_mapper_led_for_name(const char* name);

/** Sequence index along Red line (0 = north); -1 if unknown. */
int16_t station_mapper_sequence_for_led(int16_t led_index);

/** LED "behind" the train relative to next stop for motion accent (may be -1). */
int16_t station_mapper_led_behind_next(int16_t next_led, int8_t tr_dr);

uint16_t station_mapper_station_count();

/** Largest `led_index` in the loaded map (0-based); used to validate `led_count`. */
uint16_t station_mapper_max_led_index();
