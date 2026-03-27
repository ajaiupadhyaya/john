#include "led_controller.h"
#include "config.h"

static CRGB* s_leds = nullptr;
static uint16_t s_count = 0;
static uint8_t s_max_b = 255;

void led_controller_init(int8_t pin, uint16_t count, uint8_t brightness, uint8_t max_brightness) {
  (void)pin;
  s_max_b = max_brightness;
  if (count > MAX_LEDS) {
    count = MAX_LEDS;
  }
  s_count = count;
  if (s_leds) {
    delete[] s_leds;
    s_leds = nullptr;
  }
  s_leds = new CRGB[s_count];
  memset(s_leds, 0, sizeof(CRGB) * s_count);
  FastLED.addLeds<WS2812, LED_DATA_PIN, GRB>(s_leds, s_count);
  uint8_t bb = brightness < s_max_b ? brightness : s_max_b;
  FastLED.setBrightness(bb);
  FastLED.clear(true);
}

void led_controller_set_brightness(uint8_t b) {
  FastLED.setBrightness(min(b, s_max_b));
}

void led_controller_set_max_brightness(uint8_t m) {
  s_max_b = m;
}

CRGB* led_controller_pixels() {
  return s_leds;
}

uint16_t led_controller_count() {
  return s_count;
}

void led_controller_clear() {
  if (s_leds && s_count) {
    memset(s_leds, 0, sizeof(CRGB) * s_count);
  }
}

void led_controller_show() {
  FastLED.show();
}

void led_controller_startup_sequence() {
  if (!s_leds || !s_count) {
    return;
  }
  fill_solid(s_leds, s_count, CRGB::DarkGreen);
  uint8_t su = 32 < s_max_b ? 32 : s_max_b;
  FastLED.setBrightness(su);
  FastLED.show();
}

void led_controller_shutdown_sequence() {
  if (!s_leds || !s_count) {
    return;
  }
  fill_solid(s_leds, s_count, CRGB::Black);
  FastLED.show();
}
