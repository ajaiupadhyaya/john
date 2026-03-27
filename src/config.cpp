#include "config.h"
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <string.h>

RuntimeConfig g_cfg;

void config_apply_defaults() {
  memset(&g_cfg, 0, sizeof(g_cfg));
  strlcpy(g_cfg.wifi_ssid, DEFAULT_WIFI_SSID, sizeof(g_cfg.wifi_ssid));
  strlcpy(g_cfg.wifi_password, DEFAULT_WIFI_PASSWORD, sizeof(g_cfg.wifi_password));
  strlcpy(g_cfg.cta_api_key, DEFAULT_CTA_API_KEY, sizeof(g_cfg.cta_api_key));
  g_cfg.poll_interval_ms = DEFAULT_POLL_INTERVAL_MS;
  g_cfg.led_pin = DEFAULT_LED_PIN;
  g_cfg.led_count = DEFAULT_LED_COUNT;
  g_cfg.brightness = DEFAULT_BRIGHTNESS;
  g_cfg.max_brightness = DEFAULT_MAX_BRIGHTNESS;
  g_cfg.demo_mode = false;
  g_cfg.debug_serial = true;
  g_cfg.enable_web_ui = true;
  g_cfg.web_port = DEFAULT_WEB_PORT;
  const char* all[] = {"Red", "Blue", "Brn", "G", "Org", "P", "Pink", "Y"};
  g_cfg.route_count = 8;
  for (uint8_t i = 0; i < g_cfg.route_count; i++) {
    strlcpy(g_cfg.routes[i], all[i], MAX_ROUTE_CODE_LEN);
    g_cfg.route_enabled[i] = (strcmp(all[i], "Red") == 0);
  }
  g_cfg.animation_fps = DEFAULT_ANIMATION_FPS;
  g_cfg.idle_brightness = DEFAULT_IDLE_BRIGHTNESS;
  g_cfg.smoothing_ms = DEFAULT_SMOOTHING_MS;
  g_cfg.min_led_hold_ms = DEFAULT_MIN_LED_HOLD_MS;
}

static void apply_json_route_flags(JsonDocument& doc) {
  JsonArray en = doc["enabled_routes"].as<JsonArray>();
  if (en.isNull()) {
    return;
  }
  for (uint8_t i = 0; i < g_cfg.route_count; i++) {
    g_cfg.route_enabled[i] = false;
  }
  for (JsonVariant v : en) {
    if (!v.is<const char*>()) {
      continue;
    }
    const char* code = v.as<const char*>();
    for (uint8_t i = 0; i < g_cfg.route_count; i++) {
      if (strcasecmp(g_cfg.routes[i], code) == 0) {
        g_cfg.route_enabled[i] = true;
        break;
      }
    }
  }
}

bool config_load_from_littlefs() {
  if (!LittleFS.exists("/config.json")) {
    return false;
  }
  File f = LittleFS.open("/config.json", "r");
  if (!f) {
    return false;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    return false;
  }
  if (const char* s = doc["wifi_ssid"]) {
    strlcpy(g_cfg.wifi_ssid, s, sizeof(g_cfg.wifi_ssid));
  }
  if (const char* s = doc["wifi_password"]) {
    strlcpy(g_cfg.wifi_password, s, sizeof(g_cfg.wifi_password));
  }
  if (const char* s = doc["cta_api_key"]) {
    strlcpy(g_cfg.cta_api_key, s, sizeof(g_cfg.cta_api_key));
  }
  if (!doc["poll_interval_ms"].isNull()) {
    g_cfg.poll_interval_ms = doc["poll_interval_ms"].as<uint32_t>();
  }
  if (!doc["led_pin"].isNull()) {
    g_cfg.led_pin = doc["led_pin"].as<int8_t>();
  }
  if (!doc["led_count"].isNull()) {
    g_cfg.led_count = doc["led_count"].as<uint16_t>();
  }
  if (!doc["brightness"].isNull()) {
    g_cfg.brightness = doc["brightness"].as<uint8_t>();
  }
  if (!doc["max_brightness"].isNull()) {
    g_cfg.max_brightness = doc["max_brightness"].as<uint8_t>();
  }
  if (!doc["demo_mode"].isNull()) {
    g_cfg.demo_mode = doc["demo_mode"].as<bool>();
  }
  if (!doc["debug_serial"].isNull()) {
    g_cfg.debug_serial = doc["debug_serial"].as<bool>();
  }
  if (!doc["enable_web_ui"].isNull()) {
    g_cfg.enable_web_ui = doc["enable_web_ui"].as<bool>();
  }
  if (!doc["web_port"].isNull()) {
    g_cfg.web_port = doc["web_port"].as<uint16_t>();
  }
  JsonArray routes = doc["routes"].as<JsonArray>();
  if (!routes.isNull() && routes.size() > 0) {
    g_cfg.route_count = 0;
    for (JsonVariant v : routes) {
      if (g_cfg.route_count >= MAX_ROUTES) {
        break;
      }
      if (v.is<const char*>()) {
        strlcpy(g_cfg.routes[g_cfg.route_count], v.as<const char*>(), MAX_ROUTE_CODE_LEN);
        g_cfg.route_count++;
      }
    }
  }
  apply_json_route_flags(doc);
  if (!doc["animation_fps"].isNull()) {
    g_cfg.animation_fps = doc["animation_fps"].as<uint8_t>();
  }
  if (!doc["idle_brightness"].isNull()) {
    g_cfg.idle_brightness = doc["idle_brightness"].as<uint8_t>();
  }
  if (!doc["smoothing_ms"].isNull()) {
    g_cfg.smoothing_ms = doc["smoothing_ms"].as<uint16_t>();
  }
  if (!doc["min_led_hold_ms"].isNull()) {
    g_cfg.min_led_hold_ms = doc["min_led_hold_ms"].as<uint16_t>();
  }
  return true;
}
