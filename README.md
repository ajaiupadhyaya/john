# CTA real-time LED subway map (ESP32)

Firmware for a WS2812B strip where each LED maps to a CTA ‘L’ station. Live train positions come from the [CTA Train Tracker API](https://www.transitchicago.com/developers/ttdocs/) (`ttpositions`, JSON via `outputType=JSON`). Includes demo mode (no network), smoothing, line colors, optional web UI, and a Red Line mapping example.

## Requirements

- [PlatformIO](https://platformio.org/) (or install into a venv: `python3 -m venv .venv && .venv/bin/pip install platformio`)
- ESP32 (Arduino framework)
- WS2812B strip, 5 V adequate supply, common ground with ESP32, data line resistor (e.g. 330 Ω) as usual
- [CTA API key](https://www.transitchicago.com/developers/traintrackerapply/) for live data

## Quick start

1. Clone this repo and open it in PlatformIO (or run `./.venv/bin/pio run` from the project root).

2. **LED data pin:** FastLED on ESP32 needs a **compile-time** pin. Default is GPIO **5** (`LED_DATA_PIN` in [`src/config.h`](src/config.h)). To change it, add to `platformio.ini`:

   ```ini
   build_flags = -DLED_DATA_PIN=17
   ```

   Use the same physical pin as in your wiring.

3. **Secrets (Wi‑Fi + CTA key):** Copy [`data/config.json.example`](data/config.json.example) to **`data/config.json`** and fill in `wifi_ssid`, `wifi_password`, and `cta_api_key`. **`data/config.json` is gitignored**—do not commit it. If you ever pasted a real key into a tracked file and pushed to a public repo, request a new key from the [CTA developer portal](https://www.transitchicago.com/developers/traintrackerapply/).

4. **LittleFS (load config + map on the ESP32):**

   ```bash
   pio run -t uploadfs
   pio run -t upload
   ```

   Run **`uploadfs` before** (or whenever you change `data/config.json` or `data/red_line_map.json`), then `upload` firmware. Without LittleFS upload, the device uses compile-time defaults and has **no** API key from disk (mapping still works from embedded JSON in [`src/station_mapper.cpp`](src/station_mapper.cpp)).

5. **Serial monitor:** `pio device monitor` at 115200 baud. On boot you should see `Map OK:` with station count and max LED index, or a warning if `led_count` is too small for the map. With `debug_serial: true`, you get periodic train dumps and API status.

## Physical board (deployment checklist)

| Item | Notes |
|------|--------|
| **Power** | WS2812s can draw on the order of ~60 mA per LED at 5 V at full white. Budget **≥2 A** for 33 LEDs with headroom; lower average current by reducing `brightness` / `max_brightness`. **Common ground** between ESP32, strip, and 5 V supply. |
| **Data** | Strip DIN → GPIO defined by `LED_DATA_PIN` (default 5). Use a series resistor (~330 Ω) on the data line. For long wires or flaky behavior, use a **5 V level shifter** (3.3 V ESP32 → 5 V strip). |
| **LED order** | Default map: `led_index` **0 = Howard (north)** … **32 = 95th (south)**. Edit [`data/red_line_map.json`](data/red_line_map.json) if your strip is wired differently. |
| **Boot check** | Firmware verifies `led_count` ≥ max map index + 1. Fix any Serial warning before closing up the build. |

After assembly: confirm live data (or demo), optional web UI, and Wi‑Fi after power cycle.

## Demo mode (no internet)

Demo runs automatically when:

- `demo_mode` is true in config, or  
- Wi‑Fi is disconnected, or  
- `cta_api_key` is empty  

You can also enable demo from the web UI. Fake trains cycle along Red Line MAP IDs.

## Web dashboard (bonus)

When `enable_web_ui` is true and Wi‑Fi is connected, browse to the ESP32’s IP address (printed on Serial on connect). You can change brightness, toggle demo mode, and fetch [`/api/status`](http://device-ip/api/status) (JSON).

## Station → LED mapping (Red Line example)

- Human-editable file: [`data/red_line_map.json`](data/red_line_map.json)  
- `map_id` values align with CTA **MAP_ID** from [Chicago open data](https://data.cityofchicago.org/) (stops) and the Train Tracker `nextStaId` field.  
- `led_index` is **0 = north (Howard)** through **32 = south (95th)** for the default strip layout—reorder to match your physical wiring.

Upload with LittleFS (`uploadfs`) or rely on the embedded copy if the file is missing.

### Extending to more lines

1. Add another JSON file (e.g. `data/blue_line_map.json`) with the same schema (`line_id`, `stations[]` with `map_id`, `name`, `aliases`, `led_index`).

2. Either extend `station_mapper` to load multiple files and merge lookups, or merge all stations into one table (resolve conflicts at shared stops by assigning one LED or priority—document your rule).

3. In [`data/config.json.example`](data/config.json.example), add route codes to `enabled_routes` (e.g. `"Blue"`). Codes must match CTA `rt` parameter: `Red`, `Blue`, `Brn`, `G`, `Org`, `P`, `Pink`, `Y`.

4. Ensure `led_count` covers the maximum LED index you use across all lines.

## API details

- Endpoint pattern: `https://lapi.transitchicago.com/api/1.0/ttpositions.aspx?key=KEY&outputType=JSON&rt=Red`  
- One request per enabled route; results are merged and deduplicated by `(route, run_id)`.

## Testing checklist

- [ ] With **demo only**: LEDs animate without Wi‑Fi or API key.  
- [ ] With **API key + Wi‑Fi**: Serial shows successful fetches; LEDs track `nextStaId` / names.  
- [ ] **Unplug Wi‑Fi**: device falls back to demo or idle animation.  
- [ ] **Web UI**: reachable on LAN; brightness and demo toggle work.  
- [ ] **Watchdog**: long HTTP calls use WDT reset in [`src/cta_api.cpp`](src/cta_api.cpp); loop stays responsive.

## Performance notes

- Default poll interval: 15 s (configurable).  
- Animation rate is driven by the main loop; visualization blends frames using `smoothing_ms`.  
- Flash/RAM usage is shown in the PlatformIO build summary (~1 MB flash with current libs).

## Sample JSON

See [`fixtures/sample_cta_ttpositions.json`](fixtures/sample_cta_ttpositions.json) for a minimal successful response shape.

## Project layout (from spec)

| File | Role |
|------|------|
| [`src/main.ino`](src/main.ino) | Setup, loop, demo trains, debug prints |
| [`src/config.h`](src/config.h) / [`src/config.cpp`](src/config.cpp) | Runtime configuration |
| [`src/wifi_manager.*`](src/wifi_manager.cpp) | Non-blocking Wi‑Fi |
| [`src/cta_api.*`](src/cta_api.cpp) | HTTP + JSON + normalized trains |
| [`src/station_mapper.*`](src/station_mapper.cpp) | MAP_ID / name → LED |
| [`src/visualization.*`](src/visualization.cpp) | Colors, smoothing, idle, multi-train blend |
| [`src/led_controller.*`](src/led_controller.cpp) | FastLED / WS2812 |
| [`src/web_server.*`](src/web_server.cpp) | Optional HTTP UI |

---

*CTA Train Tracker is a beta service; outages and withheld predictions can occur during disruptions or work.*
