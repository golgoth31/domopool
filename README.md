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

The current `main` firmware provides:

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
- Low-pressure protection that stops filtration and CH **only in automatic mode** when pressure monitoring is enabled. Manual/forced filtration is not stopped by `wp_low`.
- High-pressure alarm reporting. **High-pressure automatic shutdown is not active in this revision.** Pressure high/low alarms are latched until alarm reset or reboot.
- ILI9341 touchscreen status display, relay controls, service indicators and acknowledgement buzzer.
- Wi-Fi, an asynchronous HTTP server and a SPIFFS-hosted web UI.
- HTTP APIs using Nanopb protobuf messages for configuration, relays, sensors, limits and system operations. This is **HTTP + protobuf**, not gRPC.
- Arduino OTA firmware/filesystem updates with an optional password.
- MQTT JSON publication of metrics, states, alarms and temperatures, with reconnection and connected-client loop handling. No MQTT command subscription is registered.
- NTP and DS3231 RTC time management.
- Watchdog monitoring and reboot requests through the API.

### Documentation

- [Current `main` functionality inventory](doc/firmware-functionalities.md) — architecture, complete HTTP API, MQTT topics, scheduler and current limitations.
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

See [the current functionality inventory](doc/firmware-functionalities.md) for every HTTP endpoint, payload field and publication interval.

### Temp/filter time

The dynamic schedule is defined by `tabDynamic` in `lib/Apump/src/Apump.cpp`. The saved water temperature is clamped to indices 0–30 and the hour to 0–23. In automatic mode, table selection is re-evaluated only when the hour changes or `force_check` is set. The half-day programme uses hours 8–20 inclusive; the full-day programme uses all 24 hours.

The complete 31-row schedule is reproduced below (`X` = filtration ON). It is also available in [the current functionality inventory](doc/firmware-functionalities.md).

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

## ToDo

- Set the hour when both NTP and RTC are unavailable.
- Add an H-bridge driver for the peristaltic pH pump.
- Allow users to redefine filtration schedules.
- Complete high-pressure protection and review pressure alarm reset behavior.
- Add pH/CH analog acquisition and complete CH duration metrics.
- Add MQTT command subscriptions.
- Add hardware/functional tests and enable CI.
