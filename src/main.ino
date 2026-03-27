#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_task_wdt.h>
#include <string.h>
#include "config.h"
#include "wifi_manager.h"
#include "cta_api.h"
#include "led_controller.h"
#include "station_mapper.h"
#include "visualization.h"
#include "web_server.h"

static CtaTrain s_trains[MAX_TRAINS];
static uint32_t s_last_poll_ms = 0;
static bool s_was_wifi = false;

static const int32_t k_demo_seq[] = {
    40900, 41190, 40100, 41300, 40760, 40880, 41380, 40340, 41200, 40770, 40540, 40080, 41420, 41320,
    41220, 40650, 40630, 41450, 40330, 41660, 41090, 40560, 41490, 41400, 41000, 40190, 41230, 41170,
    40910, 40990, 40240, 41430, 40450};
static const size_t k_demo_n = sizeof(k_demo_seq) / sizeof(k_demo_seq[0]);

static void demo_fill_trains(CtaTrain* out, size_t max, size_t* count, uint32_t t) {
  *count = 0;
  if (max < 1) {
    return;
  }
  uint32_t base = (t / 2500) % k_demo_n;
  size_t num_trains = 4;
  if (num_trains > max) {
    num_trains = max;
  }
  for (size_t k = 0; k < num_trains; k++) {
    CtaTrain& tr = out[k];
    memset(&tr, 0, sizeof(tr));
    tr.valid = true;
    snprintf(tr.run_id, sizeof(tr.run_id), "D%u", (unsigned)(k + 1));
    strlcpy(tr.route, "Red", sizeof(tr.route));
    tr.direction = (int8_t)((k % 2) == 0 ? 5 : 1);
    tr.next_station_id = k_demo_seq[(base + k * 3) % k_demo_n];
    tr.next_station_name[0] = '\0';
    (*count)++;
  }
}

static bool should_use_demo() {
  if (g_cfg.demo_mode) {
    return true;
  }
  if (!g_cfg.cta_api_key[0]) {
    return true;
  }
  if (!wifi_manager_is_connected()) {
    return true;
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(20);
  esp_task_wdt_init(WDT_TIMEOUT_SEC, true);
  esp_task_wdt_add(NULL);
  config_apply_defaults();
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS mount failed; using defaults + embedded map");
  } else {
    config_load_from_littlefs();
  }
  cta_api_init();
  led_controller_init(g_cfg.led_pin, g_cfg.led_count, g_cfg.brightness, g_cfg.max_brightness);
  led_controller_startup_sequence();
  if (!station_mapper_init()) {
    Serial.println("station_mapper_init failed");
  } else {
    uint16_t map_max = station_mapper_max_led_index();
    if (g_cfg.led_count < map_max + 1) {
      Serial.printf(
          "\n*** CONFIG: led_count=%u but red_line_map uses LED indices 0..%u. "
          "Set led_count to at least %u or fix the map. ***\n\n",
          (unsigned)g_cfg.led_count, (unsigned)map_max, (unsigned)(map_max + 1));
    } else if (g_cfg.debug_serial) {
      Serial.printf("Map OK: %u stations, max LED index %u, strip leds=%u\n",
                    (unsigned)station_mapper_station_count(), (unsigned)map_max, (unsigned)g_cfg.led_count);
    }
  }
  visualization_init();
  wifi_manager_init();
  if (g_cfg.wifi_ssid[0]) {
    wifi_manager_begin(g_cfg.wifi_ssid, g_cfg.wifi_password);
  }
  web_server_init();
  Serial.println("CTA LED map ready");
}

void loop() {
  esp_task_wdt_reset();
  wifi_manager_loop();
  uint32_t now = millis();
  if (wifi_manager_is_connected() && !s_was_wifi) {
    s_was_wifi = true;
    web_server_on_wifi_connected();
    if (g_cfg.debug_serial) {
      Serial.print("WiFi IP: ");
      Serial.println(WiFi.localIP());
    }
  }
  if (!wifi_manager_is_connected()) {
    s_was_wifi = false;
  }
  web_server_loop();
  size_t train_n = 0;
  bool use_demo = should_use_demo();
  if (use_demo) {
    demo_fill_trains(s_trains, MAX_TRAINS, &train_n, now);
  } else {
    if (s_last_poll_ms == 0 || (now - s_last_poll_ms >= g_cfg.poll_interval_ms)) {
      s_last_poll_ms = now;
      if (g_cfg.debug_serial) {
        Serial.println("Fetching CTA positions...");
      }
      cta_api_fetch_trains();
      if (g_cfg.debug_serial) {
        Serial.printf("API err: %s\n", cta_api_last_error_message());
      }
    }
    train_n = cta_api_copy_trains(s_trains, MAX_TRAINS);
  }
  bool idle = !use_demo && train_n == 0;
  visualization_render(now, s_trains, train_n, idle);
  led_controller_show();
  static uint32_t s_last_dbg = 0;
  if (g_cfg.debug_serial && (now - s_last_dbg >= 8000)) {
    s_last_dbg = now;
    Serial.printf("[dbg] demo=%d trains=%u stale=%lu api_err=%s\n", use_demo ? 1 : 0, (unsigned)train_n,
                  (unsigned long)cta_api_stale_count(), cta_api_last_error_message());
    for (size_t i = 0; i < train_n && i < 8; i++) {
      if (s_trains[i].valid) {
        Serial.printf("  %s #%s next=%ld %s trDr=%d\n", s_trains[i].route, s_trains[i].run_id,
                      (long)s_trains[i].next_station_id, s_trains[i].next_station_name, (int)s_trains[i].direction);
      }
    }
  }
}
