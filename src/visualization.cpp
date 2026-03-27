#include "visualization.h"
#include "config.h"
#include "led_controller.h"
#include "station_mapper.h"
#include <string.h>

static CRGB s_smooth[MAX_LEDS];
static CRGB s_target[MAX_LEDS];
static CRGB s_train_raw[MAX_LEDS];
static CRGB s_prev_hold[MAX_LEDS];
static uint32_t s_led_last_lit_ms[MAX_LEDS];
static uint32_t s_last_frame_ms = 0;

static bool pixel_is_dark(CRGB c) {
  return (uint16_t)c.r + c.g + c.b < 8;
}

/** Per-train segment interpolation when next-station LED changes (ms). */
static constexpr uint32_t k_segment_interp_ms = 2200;

struct SegmentAnim {
  char run_id[12];
  char route[8];
  int16_t from_led;
  int16_t to_led;
  uint32_t t0_ms;
  bool transitioning;
};

static SegmentAnim s_seg[MAX_TRAINS];
static size_t s_seg_used = 0;

static SegmentAnim* seg_find_or_add(const char* run, const char* route) {
  for (size_t i = 0; i < s_seg_used; i++) {
    if (strcmp(s_seg[i].run_id, run) == 0 && strcasecmp(s_seg[i].route, route) == 0) {
      return &s_seg[i];
    }
  }
  if (s_seg_used >= MAX_TRAINS) {
    return nullptr;
  }
  SegmentAnim* s = &s_seg[s_seg_used++];
  memset(s, 0, sizeof(*s));
  strlcpy(s->run_id, run, sizeof(s->run_id));
  strlcpy(s->route, route, sizeof(s->route));
  s->from_led = -1;
  s->to_led = -1;
  s->transitioning = false;
  return s;
}

static CRGB route_color(const char* route) {
  if (!route) {
    return CRGB::White;
  }
  if (strcasecmp(route, "Red") == 0) {
    return CRGB(198, 12, 48);
  }
  if (strcasecmp(route, "Blue") == 0) {
    return CRGB(0, 161, 222);
  }
  if (strcasecmp(route, "Brn") == 0 || strcasecmp(route, "Brown") == 0) {
    return CRGB(98, 54, 27);
  }
  if (strcasecmp(route, "G") == 0 || strcasecmp(route, "Green") == 0) {
    return CRGB(0, 155, 58);
  }
  if (strcasecmp(route, "Org") == 0 || strcasecmp(route, "Orange") == 0) {
    return CRGB(249, 70, 28);
  }
  if (strcasecmp(route, "P") == 0 || strcasecmp(route, "Purple") == 0) {
    return CRGB(82, 35, 152);
  }
  if (strcasecmp(route, "Pink") == 0) {
    return CRGB(226, 126, 166);
  }
  if (strcasecmp(route, "Y") == 0 || strcasecmp(route, "Yellow") == 0) {
    return CRGB(249, 227, 0);
  }
  return CRGB(200, 200, 200);
}

static uint8_t route_priority_index(const char* route) {
  for (uint8_t i = 0; i < g_cfg.route_count; i++) {
    if (strcasecmp(g_cfg.routes[i], route) == 0) {
      return i;
    }
  }
  return 99;
}

static void sort_trains_by_priority(CtaTrain* arr, size_t n) {
  for (size_t i = 0; i + 1 < n; i++) {
    for (size_t j = 0; j + 1 < n - i; j++) {
      uint8_t pj = route_priority_index(arr[j].route);
      uint8_t pk = route_priority_index(arr[j + 1].route);
      if (pj > pk) {
        CtaTrain tmp = arr[j];
        arr[j] = arr[j + 1];
        arr[j + 1] = tmp;
      }
    }
  }
}

static CRGB add_clamped(CRGB a, CRGB b) {
  CRGB c;
  c.r = (uint8_t)((a.r + b.r) > 255 ? 255 : (a.r + b.r));
  c.g = (uint8_t)((a.g + b.g) > 255 ? 255 : (a.g + b.g));
  c.b = (uint8_t)((a.b + b.b) > 255 ? 255 : (a.b + b.b));
  return c;
}

static CRGB dim_color(CRGB c, uint8_t scale) {
  CRGB o = c;
  o.nscale8_video(scale);
  return o;
}

void visualization_init() {
  memset(s_smooth, 0, sizeof(s_smooth));
  memset(s_target, 0, sizeof(s_target));
  memset(s_train_raw, 0, sizeof(s_train_raw));
  memset(s_prev_hold, 0, sizeof(s_prev_hold));
  memset(s_led_last_lit_ms, 0, sizeof(s_led_last_lit_ms));
  s_last_frame_ms = millis();
}

void visualization_render(uint32_t now_ms, const CtaTrain* trains, size_t train_count, bool idle_when_empty) {
  uint16_t n = led_controller_count();
  if (n == 0) {
    return;
  }
  if (n > MAX_LEDS) {
    n = MAX_LEDS;
  }
  uint32_t dt = now_ms - s_last_frame_ms;
  if (dt > 200) {
    dt = 200;
  }
  s_last_frame_ms = now_ms;
  memset(s_target, 0, sizeof(CRGB) * n);
  size_t active = 0;
  for (size_t i = 0; i < train_count; i++) {
    if (trains[i].valid) {
      active++;
    }
  }
  if (idle_when_empty && active == 0) {
    memset(s_prev_hold, 0, sizeof(CRGB) * n);
    memset(s_led_last_lit_ms, 0, sizeof(uint32_t) * n);
    for (uint16_t i = 0; i < n; i++) {
      uint8_t hue = (uint8_t)((now_ms / 28 + i * 9) & 0xff);
      CHSV h(hue, 220, g_cfg.idle_brightness);
      CRGB rgb;
      hsv2rgb_rainbow(h, rgb);
      s_target[i] = rgb;
    }
  } else {
    memset(s_train_raw, 0, sizeof(CRGB) * n);
    CtaTrain local[MAX_TRAINS];
    size_t m = train_count;
    if (m > MAX_TRAINS) {
      m = MAX_TRAINS;
    }
    memcpy(local, trains, sizeof(CtaTrain) * m);
    sort_trains_by_priority(local, m);
    for (size_t ti = 0; ti < m; ti++) {
      if (!local[ti].valid) {
        continue;
      }
      int16_t led = station_mapper_led_for_map_id(local[ti].next_station_id);
      if (led < 0) {
        led = station_mapper_led_for_name(local[ti].next_station_name);
      }
      if (led < 0 || (uint16_t)led >= n) {
        continue;
      }
      CRGB col = route_color(local[ti].route);
      SegmentAnim* seg = seg_find_or_add(local[ti].run_id, local[ti].route);
      if (!seg) {
        s_train_raw[(uint16_t)led] = add_clamped(s_train_raw[(uint16_t)led], col);
        continue;
      }
      if (seg->to_led < 0) {
        seg->to_led = led;
        seg->from_led = led;
        seg->transitioning = false;
      } else if (seg->to_led != led) {
        seg->from_led = seg->to_led;
        seg->to_led = led;
        seg->t0_ms = now_ms;
        seg->transitioning = true;
      }
      float fr = 1.0f;
      if (seg->transitioning) {
        fr = (float)(now_ms - seg->t0_ms) / (float)k_segment_interp_ms;
        if (fr >= 1.0f) {
          fr = 1.0f;
          seg->transitioning = false;
          seg->from_led = seg->to_led;
        }
      }
      if (seg->transitioning && fr < 1.0f && seg->from_led >= 0 && (uint16_t)seg->from_led < n) {
        CRGB c0 = col;
        c0.nscale8_video((uint8_t)(255.0f * (1.0f - fr)));
        s_train_raw[(uint16_t)seg->from_led] = add_clamped(s_train_raw[(uint16_t)seg->from_led], c0);
      }
      if (seg->to_led >= 0 && (uint16_t)seg->to_led < n) {
        CRGB c1 = col;
        if (seg->transitioning && fr < 1.0f) {
          c1.nscale8_video((uint8_t)(255.0f * fr));
        }
        s_train_raw[(uint16_t)seg->to_led] = add_clamped(s_train_raw[(uint16_t)seg->to_led], c1);
      }
      int16_t behind = station_mapper_led_behind_next(seg->to_led, local[ti].direction);
      if (behind >= 0 && (uint16_t)behind < n) {
        CRGB d = dim_color(col, 100);
        s_train_raw[(uint16_t)behind] = add_clamped(s_train_raw[(uint16_t)behind], d);
      }
    }
    for (uint16_t i = 0; i < n; i++) {
      if (!pixel_is_dark(s_train_raw[i])) {
        s_led_last_lit_ms[i] = now_ms;
      }
    }
    if (g_cfg.min_led_hold_ms == 0) {
      memcpy(s_target, s_train_raw, sizeof(CRGB) * n);
      memcpy(s_prev_hold, s_target, sizeof(CRGB) * n);
    } else {
      for (uint16_t i = 0; i < n; i++) {
        if (pixel_is_dark(s_train_raw[i]) && !pixel_is_dark(s_prev_hold[i]) &&
            (now_ms - s_led_last_lit_ms[i]) < (uint32_t)g_cfg.min_led_hold_ms) {
          s_target[i] = s_prev_hold[i];
        } else {
          s_target[i] = s_train_raw[i];
        }
        s_prev_hold[i] = s_target[i];
      }
    }
  }
  uint8_t blend_amt = 255;
  if (g_cfg.smoothing_ms > 0 && dt > 0) {
    uint32_t x = (uint32_t)255 * dt / (uint32_t)g_cfg.smoothing_ms;
    if (x > 255) {
      x = 255;
    }
    blend_amt = (uint8_t)x;
    if (blend_amt < 12) {
      blend_amt = 12;
    }
  }
  CRGB* leds = led_controller_pixels();
  for (uint16_t i = 0; i < n; i++) {
    s_smooth[i] = blend(s_smooth[i], s_target[i], blend_amt);
    leds[i] = s_smooth[i];
  }
}
