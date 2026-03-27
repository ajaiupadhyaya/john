#pragma once

#include <Arduino.h>
#include <FastLED.h>

void led_controller_init(int8_t pin, uint16_t count, uint8_t brightness, uint8_t max_brightness);
void led_controller_set_brightness(uint8_t b);
void led_controller_set_max_brightness(uint8_t m);
CRGB* led_controller_pixels();
uint16_t led_controller_count();
void led_controller_clear();
void led_controller_show();
/** Solid dim color during boot / fault. */
void led_controller_startup_sequence();
void led_controller_shutdown_sequence();
