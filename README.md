# Domopool

## Goal

The goal of this project is to automate parts of a pool, mainly the filter pump based on water temperature. There is also support for pH and CH relay control.

## Hardware

The base hardware is an ESP32 DevKitC.

Other hardware:

- Box: [arduitouch](https://www.az-delivery.de/en/products/az-touch-wandgehauseset-mit-touchscreen-fur-esp8266-und-esp32?_pos=4&_sid=61b662d69&_ss=r)
    - LCD: ILI9341 240x320 RGB touch screen
    - Power: integrated 5V voltage regulator (input voltage 9–35V DC)
    - Built-in piezo buzzer
- Controller: [ESP32 development board](https://www.az-delivery.de/en/collections/more-products-4/products/esp32-developmentboard)
- Temperatures (water and ambient): DS18B20 sensors; an optional second water probe is supported
- Water pressure: GS07381-06 (200 PSI) with an ADS1115 ADC
- RTC: DS3231
- Level shifter: TXS0108E
- Relay: 4-relay module 5V with optocoupler, low-level trigger

The firmware expects `src/config.h` with `ssid`, `password` and `otaPassword`. See `src/config.h.sample`.

### Pictures

- The box
  ![Domopool box](doc/pictures/domopool-box.png)
- The pressure sensor on top of the sand filter
  ![Domopool pressure sensor](doc/pictures/domopool-press.png)

## Functionalities

The firmware provides:

- Persistent NVS configuration through `Preferences`, with dirty tracking and periodic reload.
- DS18B20 water and ambient temperature measurement, optional second-water-probe averaging/fallback, and invalid-reading handling.
- ADS1115 water-pressure measurement, calibration support and pressure alarms. Pressure acquisition and alarm updates run even when pressure monitoring is disabled.
- Automatic filtration with three programmes:
  - dynamic hourly schedule based on saved water temperature, clamped to the supported table range;
  - half-day schedule (hours 8–20 inclusive);
  - full-day schedule (24 hours).
- Manual and forced relay control for filtration, CH and pH, forced light control, and a shared relay duration rather than independent per-relay timers.
- Temperature-based CH control logic and timed pH injection logic. pH/CH analog acquisition is not implemented in this revision; see the limitations below.
- Frost and high-temperature protection that can force filtration in automatic mode.
- Pressure high/low alarms are latched until `POST /api/v1/alarms/reset` or a reboot. With pressure protection enabled, either trip stops filtration and CH.
- A broken pressure sensor also stops filtration and CH while pressure protection is enabled; it clears when valid readings return.
- ILI9341 touchscreen status display, relay controls, service indicators and acknowledgement buzzer.
- Wi-Fi, an asynchronous HTTP server and a SPIFFS-hosted web UI.
- HTTP APIs using Nanopb protobuf messages for configuration, relays, sensors, limits and system operations. This is **HTTP + protobuf**, not gRPC.
- Arduino OTA firmware/filesystem updates with an optional password.
- MQTT JSON publication of metrics, states, alarms and temperatures, with reconnection and connected-client loop handling. No MQTT command subscription is registered.
- NTP and DS3231 RTC time management.
- Watchdog monitoring and reboot requests through the API.

### Documentation

- [Baseline functionality inventory](doc/firmware-functionalities.md) — architecture, HTTP API, MQTT topics and scheduler at commit `dedb07a`; see the safety and API sections below for this branch's updates.
- [Historical commit `fcee9d30` inventory](doc/firmware-functionalities-fcee9d30.md) — detailed analysis of the earlier revision, retained as a historical appendix.

### Configuration

To ease configuration updates, two front-ends are under development:

- CLI: [domopool-cli](https://github.com/golgoth31/domopool-cli)
- UI: [domopool-cli web](https://github.com/golgoth31/domopool-cli/tree/master/web)

### HTTP and MQTT interfaces

The HTTP server listens on port 80. API request bodies with a protobuf decoder and the binary responses from `/` and `/api/v1/config` use Nanopb; protobuf responses are served as `text/plain`. POST routes without a protobuf decoder, including multipart `/ui/upload`, are handled separately; an empty body sent to a protobuf route is rejected with HTTP 400. Protobuf request bodies are limited to 512 bytes.

MQTT uses port 1883 and is disabled by default. The firmware publishes JSON to:

| Topic | Payload |
|---|---|
| `domopool/metrics` | CH/pH/pressure metrics, durations and timestamp |
| `domopool/states` | Relay, automatic-mode, startup, network, NTP/RTC and programme states |
| `domopool/alarms` | Temperature, pressure, relay, RTC and reboot alarms |
| `domopool/temps` | Ambient/water temperatures, hour and saved water temperature |

See [the baseline functionality inventory](doc/firmware-functionalities.md) for every HTTP endpoint, payload field and publication interval.

### Temp/filter time

The dynamic schedule is defined by `tabDynamic` in `lib/Apump/src/Apump.cpp`. The saved water temperature is clamped to indices 0–30 and the hour to 0–23. In automatic mode, table selection is re-evaluated only when the hour changes or `force_check` is set. The half-day programme uses hours 8–20 inclusive; the full-day programme uses all 24 hours.

The complete 31-row schedule is reproduced below (`X` = filtration ON). It is also available in [the baseline functionality inventory](doc/firmware-functionalities.md).

| Temp index \ Hour | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 | 21 | 22 | 23 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X |
| 1 | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X |
| 2 |  |  |  | X | X |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |
| 3 |  |  |  | X | X |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |
| 4 |  |  |  | X | X |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |
| 5 |  |  |  | X | X |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |
| 6 |  |  |  |  | X | X |  |  |  |  |  | X |  |  |  |  |  |  |  |  |  |  |  |  |
| 7 |  |  |  |  |  | X |  |  |  |  | X | X |  |  |  |  |  |  |  |  |  |  |  |  |
| 8 |  |  |  |  |  |  |  |  |  |  | X | X |  |  | X |  |  |  |  |  |  |  |  |  |
| 9 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X |  |  |  |  |  |  |  |  |  |
| 10 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X | X |  |  |  |  |  |  |  |  |
| 11 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X | X |  |  |  |  |  |  |  |  |
| 12 |  |  |  |  |  |  |  |  |  | X | X |  |  |  | X | X | X |  |  |  |  |  |  |  |
| 13 |  |  |  |  |  |  |  |  |  | X | X |  |  |  | X | X | X |  |  |  |  |  |  |  |
| 14 |  |  |  |  |  |  |  |  |  | X | X |  |  |  | X | X | X |  |  |  |  |  |  |  |
| 15 |  |  |  |  |  |  |  |  |  | X | X |  |  |  | X | X | X | X |  |  |  |  |  |  |
| 16 |  |  |  |  |  |  |  |  |  | X | X |  |  |  | X | X | X | X |  |  |  |  |  |  |
| 17 |  |  |  |  |  |  |  |  |  | X | X |  |  |  | X | X | X | X |  |  |  |  |  |  |
| 18 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X | X | X | X |  |  |  |  |  |  |
| 19 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X | X | X | X |  |  |  |  |  |  |
| 20 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X | X | X | X |  |  |  |  |  |  |
| 21 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X | X | X | X | X |  |  |  |  |  |
| 22 |  |  |  |  |  |  |  |  |  | X | X | X |  |  | X | X | X | X | X |  |  |  |  |  |
| 23 |  |  |  | X | X |  |  |  |  | X | X | X |  |  | X | X | X | X | X | X |  |  |  |  |
| 24 |  |  |  | X | X |  |  |  |  | X | X | X |  |  | X | X | X | X | X | X |  |  |  |  |
| 25 |  |  |  | X | X |  |  |  |  | X | X | X |  |  | X | X | X | X | X | X |  |  |  |  |
| 26 |  |  |  | X | X | X |  |  |  | X | X | X |  |  | X | X | X | X | X | X | X |  |  |  |
| 27 |  |  |  | X | X | X |  |  |  | X | X | X |  |  | X | X | X | X | X | X | X |  |  |  |
| 28 |  |  |  | X | X | X | X |  |  | X | X | X |  |  | X | X | X | X | X | X | X | X |  |  |
| 29 |  |  |  | X | X | X | X |  |  | X | X | X |  |  | X | X | X | X | X | X | X | X |  |  |
| 30 | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X | X |

## Verification

Verification requires PlatformIO 6.2.0, Bash, Python 3, and a C++17 compiler. Build the ESP32 target first so PlatformIO generates the `.pio` dependencies used by the runtime host runners, then run the host tests:

```sh
# Only creates the file: an existing src/config.h holds your real credentials.
[ -f src/config.h ] || cp src/config.h.sample src/config.h
pio run -e esp32dev
scripts/run_host_tests.sh
```

### Known limits

- The checks above run on a host. ADS1115/DS18B20/DS3231 failures have not been tested on hardware.
- pH and chlorine acquisition is not implemented: `metrics.ph` and `metrics.ch` are never measured, and the `filter`, `ch` and `ph` alarms are never raised.

## Safety behaviour

- With pressure protection enabled, a high or low pressure trip stops filtration and CH and stays latched until `POST /api/v1/alarms/reset` or a reboot. Fix the cause first: after reset, the pumps can restart if they are still requested.
- `wp_broken` keeps filtration and CH off while pressure protection is enabled and the pressure sensor cannot be read or, with the filter off and `auto_cal` enabled, reads below its idle voltage. It clears when the sensor works again. Only an explicit request disables pressure protection.
- Losing the water temperature probe stops filtration, except when the ambient probe reports frost. Losing the ambient probe only disables ambient frost detection. Failed probes are read again about every 30 seconds.
- The MQTT topic `domopool/alarms` also reports `twaterFault`, `tambFault` and `storage` (a settings write failed since the last boot).

## API changes

- All `POST` routes and `/api/v1/config` require HTTP Basic authentication (user `domopool`, password `otaPassword`).
- The wildcard CORS headers are no longer sent. A web UI must be served by the controller itself (`/ui/`) or through a proxy.
- `wp/set` and `limits/set` keep the current value of omitted `v_accuracy`, `adc_pin`, `threshold`, `threshold_accuracy`, `vmin`/`vmax` (both omitted) and `wp_0_derive`. Proto3 does not distinguish an omitted field from zero.
- `relay` accepts `filter`, `ch`, `ph` and `all`; `pump/time` accepts `dynamic`, `half_day` and `full_day`. Other values return 400.
- `200` means that a command was queued. It is applied by the main loop.

## ToDo

- Set the hour when both NTP and RTC are unavailable.
- Add an H-bridge driver for the peristaltic pH pump.
- Allow users to redefine filtration schedules.
- Validate pressure protection and alarm reset behavior on hardware.
- Add pH/CH analog acquisition and complete CH duration metrics.
- Add MQTT command subscriptions.
- Test sensor and relay failure behavior on hardware.
