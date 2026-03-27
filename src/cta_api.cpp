#include "cta_api.h"
#include "config.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_task_wdt.h>
#include <string.h>

static CtaTrain s_trains[MAX_TRAINS];
static size_t s_train_count = 0;
static uint32_t s_stale_count = 0;
static uint32_t s_last_success_ms = 0;
static char s_last_err[96];

static void set_err(const char* msg) {
  strlcpy(s_last_err, msg, sizeof(s_last_err));
}

static int32_t json_to_i32(JsonVariant v) {
  if (v.is<int32_t>()) {
    return v.as<int32_t>();
  }
  if (v.is<int>()) {
    return (int32_t)v.as<int>();
  }
  if (v.is<const char*>()) {
    return (int32_t)atol(v.as<const char*>());
  }
  return 0;
}

static void append_train(JsonObject t, const char* routeName, CtaTrain* out, size_t max, size_t* count) {
  if (*count >= max) {
    return;
  }
  CtaTrain tr;
  memset(&tr, 0, sizeof(tr));
  tr.valid = true;
  strlcpy(tr.route, routeName ? routeName : "?", sizeof(tr.route));
  const char* rn = t["rn"].as<const char*>();
  if (!rn) {
    rn = t["runnumber"].as<const char*>();
  }
  strlcpy(tr.run_id, rn ? rn : "?", sizeof(tr.run_id));
  tr.next_station_id = json_to_i32(t["nextStaId"]);
  const char* nm = t["nextStaNm"].as<const char*>();
  strlcpy(tr.next_station_name, nm ? nm : "", sizeof(tr.next_station_name));
  JsonVariant trdr = t["trDr"];
  if (trdr.is<const char*>()) {
    tr.direction = (int8_t)atoi(trdr.as<const char*>());
  } else if (trdr.is<int>()) {
    tr.direction = (int8_t)trdr.as<int>();
  } else {
    tr.direction = 0;
  }
  if (tr.next_station_id == 0 && tr.next_station_name[0] == '\0') {
    return;
  }
  for (size_t i = 0; i < *count; i++) {
    if (strcmp(out[i].run_id, tr.run_id) == 0 && strcasecmp(out[i].route, tr.route) == 0) {
      return;
    }
  }
  out[*count] = tr;
  (*count)++;
}

static void parse_route_object(JsonObject routeObj, CtaTrain* out, size_t max, size_t* count) {
  const char* routeName = nullptr;
  if (!routeObj["@name"].isNull()) {
    routeName = routeObj["@name"].as<const char*>();
  }
  if (!routeName) {
    routeName = routeObj["name"].as<const char*>();
  }
  JsonVariant tv = routeObj["train"];
  if (tv.isNull()) {
    return;
  }
  if (tv.is<JsonArray>()) {
    for (JsonObject t : tv.as<JsonArray>()) {
      append_train(t, routeName, out, max, count);
    }
  } else if (tv.is<JsonObject>()) {
    append_train(tv.as<JsonObject>(), routeName, out, max, count);
  }
}

void cta_api_init() {
  s_train_count = 0;
  memset(s_trains, 0, sizeof(s_trains));
  s_last_err[0] = '\0';
}

bool cta_api_fetch_trains() {
  if (!WiFi.isConnected()) {
    set_err("no WiFi");
    s_stale_count++;
    return false;
  }
  if (!g_cfg.cta_api_key[0]) {
    set_err("no API key");
    s_stale_count++;
    return false;
  }
  esp_task_wdt_reset();
  CtaTrain merged[MAX_TRAINS];
  size_t cnt = 0;
  memset(merged, 0, sizeof(merged));
  bool any_ok = false;
  for (uint8_t i = 0; i < g_cfg.route_count; i++) {
    if (!g_cfg.route_enabled[i]) {
      continue;
    }
    esp_task_wdt_reset();
    char url[320];
    snprintf(url, sizeof(url), "%s?key=%s&outputType=JSON&rt=%s", CTA_POSITIONS_URL, g_cfg.cta_api_key,
             g_cfg.routes[i]);
    WiFiClientSecure cli;
    cli.setInsecure();
    HTTPClient http;
    http.setTimeout(12000);
    if (!http.begin(cli, url)) {
      continue;
    }
    int code = http.GET();
    if (code != HTTP_CODE_OK) {
      snprintf(s_last_err, sizeof(s_last_err), "rt=%s HTTP %d", g_cfg.routes[i], code);
      http.end();
      continue;
    }
    JsonDocument doc;
    DeserializationError jerr = deserializeJson(doc, http.getStream());
    http.end();
    if (jerr) {
      snprintf(s_last_err, sizeof(s_last_err), "rt=%s json %s", g_cfg.routes[i], jerr.c_str());
      continue;
    }
    JsonObject ctatt = doc["ctatt"].as<JsonObject>();
    if (ctatt.isNull()) {
      continue;
    }
    JsonVariant errCd = ctatt["errCd"];
    if (errCd.is<const char*>()) {
      const char* e = errCd.as<const char*>();
      if (e && e[0] && strcmp(e, "0") != 0) {
        snprintf(s_last_err, sizeof(s_last_err), "rt=%s api %s", g_cfg.routes[i], e);
        continue;
      }
    }
    JsonVariant routes = ctatt["route"];
    if (routes.is<JsonArray>()) {
      for (JsonObject r : routes.as<JsonArray>()) {
        parse_route_object(r, merged, MAX_TRAINS, &cnt);
      }
    } else if (routes.is<JsonObject>()) {
      parse_route_object(routes.as<JsonObject>(), merged, MAX_TRAINS, &cnt);
    }
    any_ok = true;
  }
  esp_task_wdt_reset();
  if (!any_ok && cnt == 0) {
    s_stale_count++;
    return false;
  }
  memcpy(s_trains, merged, sizeof(CtaTrain) * cnt);
  s_train_count = cnt;
  s_last_success_ms = millis();
  s_stale_count = 0;
  s_last_err[0] = '\0';
  return true;
}

size_t cta_api_copy_trains(CtaTrain* out, size_t max_out) {
  size_t n = s_train_count;
  if (n > max_out) {
    n = max_out;
  }
  memcpy(out, s_trains, sizeof(CtaTrain) * n);
  return n;
}

size_t cta_api_train_count() {
  return s_train_count;
}

uint32_t cta_api_stale_count() {
  return s_stale_count;
}

void cta_api_reset_stale() {
  s_stale_count = 0;
}

uint32_t cta_api_last_success_ms() {
  return s_last_success_ms;
}

const char* cta_api_last_error_message() {
  return s_last_err;
}
