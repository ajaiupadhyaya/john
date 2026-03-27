#include "web_server.h"
#include "config.h"
#include "cta_api.h"
#include "led_controller.h"
#include <WebServer.h>
#include <WiFi.h>

static WebServer* s_server = nullptr;
static bool s_started = false;

static void handle_root() {
  const char* html =
      "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width'>"
      "<title>CTA LED Map</title></head><body style='font-family:sans-serif;max-width:420px;margin:1rem'>"
      "<h2>CTA LED Map</h2>"
      "<form method='POST' action='/save'>"
      "<label>Brightness (0-255)</label><br><input name='brightness' type='number' min='0' max='255' "
      "value='%d'><br><br>"
      "<label><input type='checkbox' name='demo' value='1' %s> Demo mode (fake trains)</label><br><br>"
      "<label><input type='checkbox' name='web' value='1' checked> Keep web UI enabled</label><br><br>"
      "<button type='submit'>Save</button></form>"
      "<p><a href='/api/status'>JSON status</a></p>"
      "<p>IP: %s</p></body></html>";
  char buf[1400];
  snprintf(buf, sizeof(buf), html, (int)g_cfg.brightness, g_cfg.demo_mode ? "checked" : "",
           WiFi.localIP().toString().c_str());
  s_server->send(200, "text/html", buf);
}

static void handle_save() {
  if (s_server->hasArg("brightness")) {
    int b = s_server->arg("brightness").toInt();
    if (b < 0) {
      b = 0;
    }
    if (b > 255) {
      b = 255;
    }
    g_cfg.brightness = (uint8_t)b;
    led_controller_set_brightness(g_cfg.brightness);
  }
  g_cfg.demo_mode = s_server->hasArg("demo");
  g_cfg.enable_web_ui = s_server->hasArg("web");
  s_server->sendHeader("Location", "/");
  s_server->send(303);
}

static void handle_status() {
  const char* err = cta_api_last_error_message();
  char esc[80];
  esc[0] = '\0';
  if (err) {
    size_t j = 0;
    for (size_t i = 0; err[i] && j + 1 < sizeof(esc); i++) {
      char c = err[i];
      if (c == '"' || c == '\\') {
        if (j + 2 < sizeof(esc)) {
          esc[j++] = '\\';
        }
      }
      esc[j++] = c;
    }
    esc[j] = '\0';
  }
  char j[512];
  snprintf(j, sizeof(j),
           "{\"wifi\":%d,\"demo\":%s,\"brightness\":%u,\"stale\":%lu,\"trains\":%u,\"err\":\"%s\"}",
           WiFi.isConnected() ? 1 : 0, g_cfg.demo_mode ? "true" : "false", (unsigned)g_cfg.brightness,
           (unsigned long)cta_api_stale_count(), (unsigned)cta_api_train_count(), esc);
  s_server->send(200, "application/json", j);
}

void web_server_init() {
  if (!g_cfg.enable_web_ui) {
    return;
  }
  if (s_server) {
    return;
  }
  s_server = new WebServer(g_cfg.web_port);
  s_server->on("/", HTTP_GET, handle_root);
  s_server->on("/save", HTTP_POST, handle_save);
  s_server->on("/api/status", HTTP_GET, handle_status);
}

void web_server_on_wifi_connected() {
  if (!g_cfg.enable_web_ui || !s_server || s_started) {
    return;
  }
  s_server->begin();
  s_started = true;
}

void web_server_loop() {
  if (!s_server || !s_started || !WiFi.isConnected()) {
    return;
  }
  s_server->handleClient();
}
