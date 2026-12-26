# Conventions

- Indent 4 spaces, UTF-8, LF, trailing whitespace trimmed (`.editorconfig`)
- Module files: `lib/<Name>/src/<Name>.h` and `.cpp`; include as `<Aconfig.h>` etc.
- Functions: camelCase (`initConfig`, `setFilterState`); globals often camelCase or short nouns
- Config object passed by non-const ref: `domopool_Config &config`
- User-facing logs prefixed like `[Sens]`, `[Eth]`, `[Time]`
- `platformio.ini` comments use `;`; keep registry pins as `owner/Name @ version`
- Do not commit `src/config.h` or `compile_commands.json`
- Prefer editing existing `lib/A*` modules over adding new top-level sketches
