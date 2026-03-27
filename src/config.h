#pragma once

#include <Arduino.h>
#include <stdint.h>

/** Compile-time defaults; overridden by /config.json on LittleFS when present. */
#define DEFAULT_WIFI_SSID ""
#define DEFAULT_WIFI_PASSWORD ""
#define DEFAULT_CTA_API_KEY ""
#define DEFAULT_POLL_INTERVAL_MS 15000
#define DEFAULT_LED_PIN 5
/** WS2812 data pin — must be compile-time for FastLED on ESP32. Override with build_flags -DLED_DATA_PIN=n */
#ifndef LED_DATA_PIN
#define LED_DATA_PIN DEFAULT_LED_PIN
#endif
#define DEFAULT_LED_COUNT 33
#define DEFAULT_BRIGHTNESS 96
#define DEFAULT_MAX_BRIGHTNESS 160
#define DEFAULT_ANIMATION_FPS 45
#define DEFAULT_IDLE_BRIGHTNESS 12
#define DEFAULT_SMOOTHING_MS 400
#define DEFAULT_MIN_LED_HOLD_MS 200
#define DEFAULT_WEB_PORT 80

#define CTA_POSITIONS_URL "https://lapi.transitchicago.com/api/1.0/ttpositions.aspx"
#define MAX_TRAINS 64
#define MAX_LEDS 320
#define MAX_ROUTES 8
#define MAX_ROUTE_CODE_LEN 8
#define MAX_WIFI_SSID_LEN 64
#define MAX_WIFI_PASS_LEN 64
#define MAX_API_KEY_LEN 96
#define MAX_STATIONS_PER_LINE 48
#define WDT_TIMEOUT_SEC 30

struct RuntimeConfig {
  char wifi_ssid[MAX_WIFI_SSID_LEN];
  char wifi_password[MAX_WIFI_PASS_LEN];
  char cta_api_key[MAX_API_KEY_LEN];
  uint32_t poll_interval_ms;
  int8_t led_pin;
  uint16_t led_count;
  uint8_t brightness;
  uint8_t max_brightness;
  bool demo_mode;
  bool debug_serial;
  bool enable_web_ui;
  uint16_t web_port;
  /** Route codes: Red, Blue, Brn, G, Org, P, Pink, Y */
  char routes[MAX_ROUTES][MAX_ROUTE_CODE_LEN];
  uint8_t route_count;
  bool route_enabled[MAX_ROUTES];
  uint8_t animation_fps;
  uint8_t idle_brightness;
  uint16_t smoothing_ms;
  uint16_t min_led_hold_ms;
};

extern RuntimeConfig g_cfg;

void config_apply_defaults();

/** Load /config.json from LittleFS; merges into g_cfg. Returns false if missing or parse error (defaults kept). */
bool config_load_from_littlefs();
