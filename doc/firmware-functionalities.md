# Domopool firmware — functionality inventory (current `main`)

**Reference:** `origin/main` at commit `dedb07a10966a6a6d40ed40165840359b9269be0`

**Scope:** complete current firmware source, not a diff.

**Historical reference:** the separate [commit `fcee9d30` inventory](firmware-functionalities-fcee9d30.md) describes an earlier revision and must not be used as the current `main` reference.

## 1. Architecture

| Module | Main files | Responsibility |
|---|---|---|
| Entry point | `src/main.cpp` | Hardware initialization, main loop, watchdog and reboot |
| Configuration | `lib/Aconfig/src/Aconfig.cpp`, `.h` | NVS persistence, dirty tracking, relay commands, limits and JSON serialization |
| Sensors | `lib/Asensors/src/Asensors.cpp`, `.h` | DS18B20, ADS1115, temperature, pressure and calibration |
| Pump and relays | `lib/Apump/src/Apump.cpp`, `.h` | Filtration schedules, CH, pH, light and relay transitions |
| Network | `lib/Anetwork/src/Anetwork.cpp`, `.h` | Wi-Fi, HTTP, protobuf APIs, SPIFFS UI, OTA and MQTT |
| Display | `lib/Adisplay/src/Adisplay.cpp`, `.h` | ILI9341 touch UI, status displays and buzzer |
| Time | `lib/Atime/src/Atime.cpp`, `.h` | NTP, DS3231 RTC, TimeLib and date/time formatting |

The current build targets `esp32dev` with Arduino and PlatformIO Espressif32 `^9.0.0`.

## 2. Hardware and configuration

| Function | GPIO / setting |
|---|---|
| OneWire DS18B20 bus | GPIO 25 |
| Filter relay | GPIO 13 |
| pH relay | GPIO 32 |
| CH relay | GPIO 33 |
| Light relay | GPIO 16 |
| ADS1115 and DS3231 I²C | SDA GPIO 26, SCL GPIO 27 |
| Pressure ADC channel | `pressure_adc_pin = 3` |
| Buzzer | GPIO 21 |
| ILI9341 | MISO 19, MOSI 23, SCLK 18, CS 5, DC 4, RST 22 |
| Touch | CS 14, IRQ 2 |
| LCD backlight | GPIO 15 through TFT_eSPI |

Relays are active-low. `src/config.h` must provide `ssid`, `password` and `otaPassword`; only `src/config.h.sample` is included in the repository.

## 3. Implemented functionality

### 3.1 Configuration and persistence

- NVS storage through `Preferences` in the `domopool`, `pump` and `sensors` namespaces.
- Default configuration on first boot and persistence of network, sensor, pump, limit and relay settings.
- Dirty tracking through `markConfigDirty()`/`configNeedsReload()`; preferences are reloaded after a change or at least every 30 seconds.
- Manual/automatic relay commands, filtration programme selection, forced duration, MQTT settings, sensor/ADC settings, limits, configuration reset and reboot requests.
- JSON serialization for metrics, temperatures, states and alarms.

### 3.2 Temperature sensors

- DS18B20 initialization and address registration using stable keys such as `twout0`…`twout7`.
- Water temperature from `twout`, optional `twin` averaging or fallback when one probe is invalid, and ambient temperature from `tamb`.
- Invalid/disconnected temperature values are detected and do not overwrite the last valid water/ambient value.
- Configurable resolution, conversion waiting and precision factor.
- A test mode can inject values, but it is disabled during setup.
- Water frost, ambient frost and high-water-temperature alarms.

### 3.3 Water pressure and ADS1115

- ADS1115 initialization on the shared I²C bus with configurable gain, data rate and mode.
- Pressure voltage acquisition and conversion, including signed pressure calculation and clamping of the published metric at zero below the threshold.
- Pressure acquisition runs every main-loop sensor cycle even when `wp_enabled=false`.
- `wp_enabled` gates automatic low-pressure enforcement and display behavior; it does not disable acquisition, calibration or alarm updates.
- Automatic zero-pressure calibration support when the filter is off and drift exceeds `wp_0_derive`.
- High-pressure and low-pressure alarms remain latched until `/api/v1/alarms/reset` or reboot.
- **Low-pressure enforcement only applies in automatic mode** when `wp_enabled=true`; manual/forced filtration is not stopped by `wp_low`.
- **High-pressure automatic shutdown is not active**: the shutdown block is commented out.

### 3.4 Filtration and relay control

Three automatic programmes are available:

| Programme | Behavior |
|---|---|
| `dynamic` | 31-row hourly table indexed by saved water temperature, clamped to 0–30; hour is clamped to 0–23 |
| `half_day` | Hours 8 through 20 inclusive |
| `full_day` | All 24 hours |

Additional behavior:

- Manual/forced control through `force_filter`, `force_ch` and `force_ph`.
- Frost, ambient frost, high water temperature and `recover` can force filtration in automatic mode, subject to the low-pressure rule.
- Filter and CH relay outputs are written only on state transitions; light and pH outputs are rewritten on each call to their respective functions.
- In automatic mode, table selection is re-evaluated only when the hour changes or `force_check` is set; otherwise the previous filter state is retained.
- One shared forced duration/start timestamp is stored. CH, pH and “all” commands also force the filter; expiry calls `stopRelay(filter)` and clears the forced filter, CH and pH flags. There is no independent per-relay timer.
- The complete dynamic schedule is defined by `tabDynamic` in `lib/Apump/src/Apump.cpp`:

| Saved-temperature index | Hours ON |
|---|---|
| 0–1 | 0–23 |
| 2–5 | 3, 4 |
| 6 | 4, 5, 11 |
| 7 | 5, 10, 11 |
| 8 | 10, 11, 14 |
| 9 | 9, 10, 11, 14 |
| 10–11 | 9, 10, 11, 14, 15 |
| 12–14 | 9, 10, 14, 15, 16 |
| 15–17 | 9, 10, 14, 15, 16, 17 |
| 18–20 | 9, 10, 11, 14, 15, 16, 17 |
| 21–22 | 9, 10, 11, 14, 15, 16, 17, 18 |
| 23–25 | 3, 4, 9, 10, 11, 14, 15, 16, 17, 18, 19 |
| 26–27 | 3, 4, 5, 9, 10, 11, 14, 15, 16, 17, 18, 19, 20 |
| 28–29 | 3, 4, 5, 6, 9, 10, 11, 14, 15, 16, 17, 18, 19, 20, 21 |
| 30 | 0–23 |

### 3.5 CH, pH and light

- In automatic mode, CH follows the filter when saved water temperature reaches `ch_t_high` (default 15 °C); otherwise it is off.
- `ch_enabled` does not gate CH relay control, and CH remains subordinate to the filter being on.
- pH logic uses 600-second cycles. The code selects 0 s at or below the threshold, 120 s in `(threshold, threshold+0.15]`, 300 s in `(threshold+0.15, threshold+0.30]`, 450 s in `(threshold+0.30, threshold+0.45]`, and 600 s above `threshold+0.45`.
- `setPhState()` is called only when `ph_enabled=true`; pH relay activation also requires the filter to be on.
- No pH/CH analog acquisition is implemented in this snapshot, so `metrics.ph` and `metrics.ch` are not populated by a measurement function.
- `underChTempDuration` is never updated; `overChTempDuration` is only loaded/reset at boot, not measured continuously.
- Light is controlled by `forceLight`; no automatic light schedule is implemented.

### 3.6 Time

- NTP configuration with server, timezone and daylight-saving offset.
- DS3231 RTC initialization and RTC/NTP TimeLib synchronization.
- Periodic NTP/RTC synchronization approximately every 30 minutes.
- Date, time and ISO-like timestamp formatting for display and MQTT metrics.
- Manual time fallback when both NTP and RTC are unavailable remains a TODO.

### 3.7 Wi-Fi, HTTP, UI and OTA

- Wi-Fi connection and IP/gateway/DNS/netmask reporting.
- Asynchronous HTTP server on port 80.
- Static web UI from SPIFFS, including `/ui/upload` for uploading UI files.
- Arduino OTA with hostname `domopool`, mDNS and an optional password from `otaPassword`.
- OTA progress display and HTTP server shutdown during an update.
- CORS is open (`Access-Control-Allow-Origin: *`); no API authentication is implemented in this snapshot.

### 3.8 MQTT

- MQTT on port 1883 with a random `domopool-<hex>` client ID.
- At most one reconnect attempt per 5 seconds, only while Wi-Fi is connected and MQTT is enabled.
- `mqttClient.loop()` runs while connected; incoming messages are logged, but no command subscription is registered.
- JSON publication of metrics, states, alarms and temperatures.

### 3.9 Display and touch

- ILI9341 initialization, touch calibration, startup progress and main status page.
- Water, ambient, pH, pressure, date/time, IP and NET/MQTT/TIME indicators.
- Touch buttons for `Dyn`, `Half`, `Full`, `Filter`, `Ch` and the pressure area.
- The `Ph` button is displayed but has no touch handler.
- Audible acknowledgement on touch and redraw optimizations for repeated values.

## 4. HTTP API

The server listens on port 80. API POST routes with a protobuf decoder assemble request bodies across chunks with a 512-byte maximum and decode them using Nanopb. POST routes without a protobuf decoder, including multipart `/ui/upload`, are handled separately; an empty body sent to a protobuf route is rejected with HTTP 400. `GET /` and `GET /api/v1/config` return binary protobuf messages served as `text/plain`.

| Method and path | Body / response | Action |
|---|---|---|
| `GET /` | `domopool_Infos` | Board information, compile time and library versions |
| `GET /favicon.*` | SPIFFS image | Favicon |
| `GET /bundle.js` | Redirect | Redirect to `/ui/bundle.js` |
| `GET /ui/...` | SPIFFS files | Static web UI |
| `POST /ui/upload` | Multipart file | Write a file to SPIFFS |
| `POST /api/v1/relay` | `domopool_Relay` | Start/stop a relay; shared duration semantics apply |
| `POST /api/v1/auto/disable` | — | Disable automatic pump control |
| `POST /api/v1/pump/time` | `domopool_Pump` | Select filtration programme |
| `POST /api/v1/mqtt/set` | `domopool_Mqtt` | Set MQTT server |
| `POST /api/v1/mqtt/enable` | — | Enable MQTT |
| `POST /api/v1/mqtt/disable` | — | Disable MQTT |
| `POST /api/v1/sensors/reset` | — | Clear DS18B20 addresses; registration reruns at boot/reinitialization |
| `POST /api/v1/alarms/reset` | — | Reset in-memory alarms |
| `POST /api/v1/wp/set` | `domopool_AnalogSensor` | Configure water pressure sensor |
| `POST /api/v1/wp/enable` | — | Enable pressure monitoring |
| `POST /api/v1/wp/disable` | — | Disable pressure monitoring |
| `POST /api/v1/adc/set` | `domopool_Sensors` | Configure ADC mode/gain/data rate |
| `POST /api/v1/limits/set` | `domopool_Limits` | Update limits |
| `POST /api/v1/reboot` | — | Save configuration and request reboot |
| `GET /api/v1/config` | `domopool_Config` | Return current configuration |
| `POST /api/v1/config/reset` | — | Mark defaults for reset and request reboot at the next loop cycle |

Selecting the already active filtration programme also toggles automatic mode. The protobuf schema is supplied by the external `domopool-proto` dependency.

## 5. MQTT topics

| Topic | JSON fields | Publication behavior |
|---|---|---|
| `domopool/metrics` | `overChTempDuration`, `underChTempDuration`, `ch`, `ph`, `wp`, `wpVolt`, `time` | Throttled to approximately every 10 seconds |
| `domopool/states` | `filterOn`, `phOn`, `chOn`, `automatic`, `startup`, `ntp`, `rtc`, `netActive`, `lightOn`, `dynamic`, `halfDay`, `fullDay` | On change or at least every 30 seconds |
| `domopool/alarms` | `ch`, `filter`, `ph`, `rtc`, `tambFrost`, `twFrost`, `wpBroken`, `wpHigh`, `wpLow`, `wpValue`, `reboot` | On change or at least every 30 seconds |
| `domopool/temps` | `tamb`, `twater`, `hour`, `savedTwater` | At startup and approximately every 10 minutes |

Failed publishes set the corresponding internal MQTT alarm flags; successful-publish clearing is commented out.

## 6. Main-loop schedule and watchdog

| Event | Approximate period | Action |
|---|---|---|
| Touch and network | Every loop | Touch handling, OTA, MQTT and Wi-Fi state |
| Pressure, display and relays | Every 2 seconds | Sensor cycle and relay updates |
| Preferences reload | On dirty flag or every 30 seconds | Reload NVS configuration |
| Metrics MQTT | Approximately every 10 seconds | Publish metrics |
| States/alarms MQTT | On change or every 30 seconds | Publish state/alarm JSON |
| Forced DS18B20 read | Every 30 seconds when `force_filter` | Refresh temperatures |
| Automatic DS18B20 read | Every 10 minutes when automatic | Refresh temperatures |
| Temperature MQTT publication | Every 10 minutes regardless of automatic mode | Publish `domopool/temps` |
| Network/time maintenance | Every 30 minutes | Restart network if down and synchronize time |
| Watchdog | Default 60 seconds | Reset each 2-second sensor cycle; configurable with `wdtDuration` |

## 7. Current limitations and TODOs

- High-pressure shutdown is commented out; pressure high/low alarms are latched.
- Low-pressure relay enforcement is automatic-mode only.
- pH/CH analog acquisition is absent; CH duration metrics are incomplete.
- `ch_enabled` does not gate CH relay control; pH control requires `ph_enabled=true`.
- The pH touch button is not handled.
- MQTT incoming messages are logged but there is no command subscription.
- HTTP protobuf bodies are limited to 512 bytes and the API has no authentication with open CORS.
- TODOs: H-bridge for the peristaltic pH pump, user-defined filtration schedules, time fallback when NTP and RTC are unavailable, and hardware/functional tests with enabled CI.

## 8. Historical reference

The earlier [`fcee9d30` functionality inventory](firmware-functionalities-fcee9d30.md) is retained as a historical appendix. It contains several behaviors that were fixed in later `main` commits and is not the reference for the current README.
