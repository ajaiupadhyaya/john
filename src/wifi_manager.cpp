#include "wifi_manager.h"
#include <WiFi.h>

static WifiState s_state = WifiState::Disconnected;
static uint32_t s_last_attempt_ms = 0;
static uint32_t s_connect_started_ms = 0;
static const char* s_ssid = nullptr;
static const char* s_pass = nullptr;
static constexpr uint32_t kReconnectIntervalMs = 8000;
static constexpr uint32_t kConnectTimeoutMs = 25000;

void wifi_manager_init() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
}

void wifi_manager_begin(const char* ssid, const char* password) {
  s_ssid = ssid;
  s_pass = password;
  s_state = WifiState::Connecting;
  s_connect_started_ms = millis();
  s_last_attempt_ms = s_connect_started_ms;
  WiFi.begin(s_ssid, s_pass);
}

void wifi_manager_loop() {
  uint32_t now = millis();
  if (WiFi.status() == WL_CONNECTED) {
    if (s_state != WifiState::Connected) {
      s_state = WifiState::Connected;
    }
    return;
  }
  if (s_state == WifiState::Connected) {
    s_state = WifiState::Disconnected;
  }
  if (s_ssid == nullptr || strlen(s_ssid) == 0) {
    s_state = WifiState::Failed;
    return;
  }
  if (s_state == WifiState::Connecting) {
    if (now - s_connect_started_ms > kConnectTimeoutMs) {
      WiFi.disconnect(true);
      s_state = WifiState::Disconnected;
      s_last_attempt_ms = now;
    }
    return;
  }
  if (now - s_last_attempt_ms >= kReconnectIntervalMs) {
    s_state = WifiState::Connecting;
    s_connect_started_ms = now;
    s_last_attempt_ms = now;
    WiFi.disconnect(true);
    WiFi.begin(s_ssid, s_pass);
  }
}

WifiState wifi_manager_get_state() {
  return s_state;
}

bool wifi_manager_is_connected() {
  return WiFi.status() == WL_CONNECTED;
}

uint32_t wifi_manager_last_connect_attempt_ms() {
  return s_last_attempt_ms;
}
