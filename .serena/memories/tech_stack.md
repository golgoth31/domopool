# Tech stack

- Language: Arduino C++ (`gnu++11`) on ESP32
- Build: PlatformIO, env `esp32dev`, board `esp32dev`, framework `arduino`
- Platform pin: `platformio/espressif32@^3.5.0` in `platformio.ini`
- Deps declared in `platformio.ini` `lib_deps` (registry `owner/name @ version`, plus git URLs)
- Git deps: `https://github.com/golgoth31/domopool-proto.git`, pinned to a release tag (`#vX.Y.Z`) and tracked by a Renovate regex manager
- Built-in lib: `SPI` (no version)
- Upload: OTA `espota` to LAN IP in `platformio.ini`
- Display: TFT_eSPI with `USER_SETUP_LOADED` pins in `build_flags`
- Config/state: ESP32 Preferences + nanopb `domopool_Config`
- Renovate: no native PlatformIO manager; `renovate.json` uses regex customManagers + PlatformIO registry datasources
- Serena C++: needs root `compile_commands.json` from `pio run -t compiledb`, then `python3 scripts/prepare_clangd.py`; `.clangd` strips Xtensa-only flags
