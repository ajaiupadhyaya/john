#pragma once

#include <Arduino.h>

enum class WifiState : uint8_t { Disconnected, Connecting, Connected, Failed };

void wifi_manager_init();
/** Non-blocking: call from setup once. */
void wifi_manager_begin(const char* ssid, const char* password);
/** Call every loop iteration. */
void wifi_manager_loop();
WifiState wifi_manager_get_state();
bool wifi_manager_is_connected();
uint32_t wifi_manager_last_connect_attempt_ms();
