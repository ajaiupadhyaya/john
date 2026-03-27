#include "station_mapper.h"
#include "config.h"
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <ctype.h>
#include <string.h>

static int32_t s_map_ids[MAX_STATIONS_PER_LINE];
static uint16_t s_led_indices[MAX_STATIONS_PER_LINE];
static char s_names[MAX_STATIONS_PER_LINE][40];
static char s_aliases[MAX_STATIONS_PER_LINE][3][48];
static uint8_t s_alias_n[MAX_STATIONS_PER_LINE];
static uint8_t s_station_count = 0;
static uint16_t s_max_led_seen = 0;

/** Embedded default Red Line map (same as data/red_line_map.json). */
static const char EMBEDDED_MAP_JSON[] =
    "{\"line_id\":\"Red\",\"stations\":[{\"map_id\":40900,\"name\":\"Howard\",\"aliases\":[\"Howard (Red, Purple & Yellow lines)\"],\"led_index\":0},{\"map_id\":41190,\"name\":\"Jarvis\",\"aliases\":[],\"led_index\":1},{\"map_id\":40100,\"name\":\"Morse\",\"aliases\":[],\"led_index\":2},{\"map_id\":41300,\"name\":\"Loyola\",\"aliases\":[],\"led_index\":3},{\"map_id\":40760,\"name\":\"Granville\",\"aliases\":[],\"led_index\":4},{\"map_id\":40880,\"name\":\"Thorndale\",\"aliases\":[],\"led_index\":5},{\"map_id\":41380,\"name\":\"Bryn Mawr\",\"aliases\":[],\"led_index\":6},{\"map_id\":40340,\"name\":\"Berwyn\",\"aliases\":[],\"led_index\":7},{\"map_id\":41200,\"name\":\"Argyle\",\"aliases\":[],\"led_index\":8},{\"map_id\":40770,\"name\":\"Lawrence\",\"aliases\":[],\"led_index\":9},{\"map_id\":40540,\"name\":\"Wilson\",\"aliases\":[\"Wilson (Red & Purple lines)\"],\"led_index\":10},{\"map_id\":40080,\"name\":\"Sheridan\",\"aliases\":[],\"led_index\":11},{\"map_id\":41420,\"name\":\"Addison\",\"aliases\":[],\"led_index\":12},{\"map_id\":41320,\"name\":\"Belmont\",\"aliases\":[\"Belmont (Red, Brown & Purple lines)\"],\"led_index\":13},{\"map_id\":41220,\"name\":\"Fullerton\",\"aliases\":[\"Fullerton (Red, Brown & Purple lines)\"],\"led_index\":14},{\"map_id\":40650,\"name\":\"North/Clybourn\",\"aliases\":[],\"led_index\":15},{\"map_id\":40630,\"name\":\"Clark/Division\",\"aliases\":[],\"led_index\":16},{\"map_id\":41450,\"name\":\"Chicago\",\"aliases\":[],\"led_index\":17},{\"map_id\":40330,\"name\":\"Grand\",\"aliases\":[\"Grand/State\"],\"led_index\":18},{\"map_id\":41660,\"name\":\"Lake\",\"aliases\":[],\"led_index\":19},{\"map_id\":41090,\"name\":\"Monroe\",\"aliases\":[],\"led_index\":20},{\"map_id\":40560,\"name\":\"Jackson\",\"aliases\":[],\"led_index\":21},{\"map_id\":41490,\"name\":\"Harrison\",\"aliases\":[],\"led_index\":22},{\"map_id\":41400,\"name\":\"Roosevelt\",\"aliases\":[\"Roosevelt (Red, Orange & Green lines)\"],\"led_index\":23},{\"map_id\":41000,\"name\":\"Cermak-Chinatown\",\"aliases\":[],\"led_index\":24},{\"map_id\":40190,\"name\":\"Sox-35th\",\"aliases\":[],\"led_index\":25},{\"map_id\":41230,\"name\":\"47th\",\"aliases\":[],\"led_index\":26},{\"map_id\":41170,\"name\":\"Garfield\",\"aliases\":[],\"led_index\":27},{\"map_id\":40910,\"name\":\"63rd\",\"aliases\":[],\"led_index\":28},{\"map_id\":40990,\"name\":\"69th\",\"aliases\":[],\"led_index\":29},{\"map_id\":40240,\"name\":\"79th\",\"aliases\":[],\"led_index\":30},{\"map_id\":41430,\"name\":\"87th\",\"aliases\":[],\"led_index\":31},{\"map_id\":40450,\"name\":\"95th/Dan Ryan\",\"aliases\":[\"95th/Dan Ryan\"],\"led_index\":32}]}";

static void normalize_copy(char* out, size_t outsz, const char* in) {
  size_t j = 0;
  bool space = false;
  for (size_t i = 0; in[i] && j + 1 < outsz; i++) {
    char c = in[i];
    if (isspace((unsigned char)c)) {
      space = true;
      continue;
    }
    if (space && j > 0) {
      out[j++] = ' ';
    }
    space = false;
    out[j++] = (char)tolower((unsigned char)c);
  }
  out[j] = '\0';
}

static bool name_match(const char* api_name, const char* station_name, uint8_t si) {
  char a[96];
  char b[96];
  normalize_copy(a, sizeof(a), api_name);
  normalize_copy(b, sizeof(b), station_name);
  if (strcmp(a, b) == 0) {
    return true;
  }
  for (uint8_t k = 0; k < s_alias_n[si]; k++) {
    normalize_copy(b, sizeof(b), s_aliases[si][k]);
    if (strcmp(a, b) == 0) {
      return true;
    }
  }
  return false;
}

static bool parse_stations_json(JsonDocument& doc) {
  JsonArray arr = doc["stations"].as<JsonArray>();
  if (arr.isNull()) {
    return false;
  }
  s_station_count = 0;
  s_max_led_seen = 0;
  for (JsonObject st : arr) {
    if (s_station_count >= MAX_STATIONS_PER_LINE) {
      break;
    }
    uint8_t i = s_station_count;
    s_map_ids[i] = st["map_id"].as<int32_t>();
    s_led_indices[i] = st["led_index"].as<uint16_t>();
    if (s_led_indices[i] > s_max_led_seen) {
      s_max_led_seen = s_led_indices[i];
    }
    {
      const char* nm = st["name"].as<const char*>();
      strlcpy(s_names[i], nm ? nm : "", sizeof(s_names[i]));
    }
    s_alias_n[i] = 0;
    JsonArray als = st["aliases"].as<JsonArray>();
    if (!als.isNull()) {
      for (JsonVariant v : als) {
        if (s_alias_n[i] >= 3) {
          break;
        }
        if (v.is<const char*>()) {
          strlcpy(s_aliases[i][s_alias_n[i]++], v.as<const char*>(), sizeof(s_aliases[i][0]));
        }
      }
    }
    s_station_count++;
  }
  return s_station_count > 0;
}

bool station_mapper_init() {
  JsonDocument doc;
  DeserializationError err;
  if (LittleFS.exists("/red_line_map.json")) {
    File f = LittleFS.open("/red_line_map.json", "r");
    if (f) {
      err = deserializeJson(doc, f);
      f.close();
      if (!err && parse_stations_json(doc)) {
        return true;
      }
    }
  }
  err = deserializeJson(doc, EMBEDDED_MAP_JSON);
  if (err) {
    return false;
  }
  return parse_stations_json(doc);
}

int16_t station_mapper_led_for_map_id(int32_t map_id) {
  for (uint8_t i = 0; i < s_station_count; i++) {
    if (s_map_ids[i] == map_id) {
      return (int16_t)s_led_indices[i];
    }
  }
  return -1;
}

int16_t station_mapper_led_for_name(const char* name) {
  if (!name || !name[0]) {
    return -1;
  }
  for (uint8_t i = 0; i < s_station_count; i++) {
    if (name_match(name, s_names[i], i)) {
      return (int16_t)s_led_indices[i];
    }
  }
  return -1;
}

int16_t station_mapper_sequence_for_led(int16_t led_index) {
  for (uint8_t i = 0; i < s_station_count; i++) {
    if ((int16_t)s_led_indices[i] == led_index) {
      return (int16_t)i;
    }
  }
  return -1;
}

int16_t station_mapper_led_behind_next(int16_t next_led, int8_t tr_dr) {
  if (next_led < 0) {
    return -1;
  }
  /** CTA trDr: 1 = toward first station in line order (north on Red), 5 = toward last (south). */
  if (tr_dr == 5) {
    int16_t prev = next_led - 1;
    return prev >= 0 ? prev : -1;
  }
  if (tr_dr == 1) {
    int16_t mx = (int16_t)(s_max_led_seen > 0 ? s_max_led_seen : g_cfg.led_count - 1);
    int16_t nxt = next_led + 1;
    return nxt <= mx ? nxt : -1;
  }
  return -1;
}

uint16_t station_mapper_station_count() {
  return s_station_count;
}

uint16_t station_mapper_max_led_index() {
  return s_max_led_seen;
}
