# Commands

Darwin host. PlatformIO CLI: `pio` (also `platformio`).

- Build: `pio run`
- Upload OTA: `pio run -t upload`
- Monitor: `pio device monitor`
- Compilation DB for clangd/Serena: `pio run -t compiledb && python3 scripts/prepare_clangd.py`
- Clean: `pio run -t clean`
- Renovate extract locally: `npx --yes --package renovate@latest -- renovate --platform=local --dry-run=extract`
- Renovate lookup locally: `npx --yes --package renovate@latest -- renovate --platform=local --dry-run=lookup`

`src/config.h` is required to compile and is gitignored.
`nanopb/Nanopb @ 0.4.6+3` is no longer on the PlatformIO registry; compiledb/build may fail until that pin is updated.
