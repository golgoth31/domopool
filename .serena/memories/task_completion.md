# Task completion

This firmware repo has no unit tests (`test/` is a PlatformIO stub).

When a coding task is done:
1. Ensure `src/config.h` exists (`cp src/config.h.sample src/config.h` if needed)
2. `pio run` and confirm SUCCESS for env `esp32dev`
3. If C++ sources or `platformio.ini` changed: `pio run -t compiledb && python3 scripts/prepare_clangd.py`
4. If `renovate.json` changed: `npx --yes --package renovate@latest -- renovate-config-validator renovate.json`

Do not treat clangd host diagnostics as a substitute for `pio run`.
