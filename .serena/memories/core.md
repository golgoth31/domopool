# Domopool

ESP32 pool controller. Firmware entry: `src/main.cpp` (`setup`/`loop`).
Local modules live under `lib/` with matching `src/*.h` + `src/*.cpp`:
- `lib/Aconfig` — NVS prefs, relays, MQTT payloads, protobuf config
- `lib/Anetwork` — WiFi, OTA, async web, MQTT, protobuf
- `lib/Apump` — filter/pH/CH/light relays and daily timing tables
- `lib/Asensors` — DS18B20 + ADS1115 pressure/pH/CH
- `lib/Atime` — NTP + DS3231 RTC
- `lib/Adisplay` — TFT_eSPI UI

Shared protobuf types come from PlatformIO git dep `golgoth31/domopool-proto` (`domopool.pb.h`).
WiFi credentials: copy `src/config.h.sample` to gitignored `src/config.h`.
Hardware notes and pinout: `README.md`. KiCad files: `wiring/`.

See `mem:tech_stack`, `mem:suggested_commands`, `mem:conventions`, `mem:task_completion`.
