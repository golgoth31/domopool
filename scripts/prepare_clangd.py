#!/usr/bin/env python3
"""Rewrite PlatformIO compile_commands.json so host clangd can parse ESP32 sources."""

from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DB_PATH = ROOT / "compile_commands.json"
PLATFORMIO = Path.home() / ".platformio"
TOOLCHAIN = PLATFORMIO / "packages" / "toolchain-xtensa32"
STRIP_FLAGS = (
    "-mlongcalls",
    "-fstrict-volatile-bitfields",
    "-nostdlib",
    "-fno-tree-switch-conversion",
)


def toolchain_includes() -> list[str]:
    cxx = TOOLCHAIN / "xtensa-esp32-elf" / "include" / "c++" / "5.2.0"
    paths = [
        cxx,
        cxx / "xtensa-esp32-elf",
        TOOLCHAIN / "xtensa-esp32-elf" / "include",
        TOOLCHAIN / "lib" / "gcc" / "xtensa-esp32-elf" / "5.2.0" / "include",
        ROOT / ".pio" / "libdeps" / "esp32dev" / "Nanopb",
        ROOT / ".serena" / "clangd-stubs",
    ]
    return [f"-I{path}" for path in paths if path.exists()]


def rewrite_command(command: str) -> str:
    parts = command.split()
    if not parts:
        return command
    rewritten = ["clang++", "--target=xtensa", "-D__XTENSA__", *toolchain_includes()]
    for part in parts[1:]:
        if part in STRIP_FLAGS:
            continue
        rewritten.append(part)
    return " ".join(rewritten)


def main() -> None:
    if not DB_PATH.exists():
        raise SystemExit(f"missing {DB_PATH}")
    entries = json.loads(DB_PATH.read_text())
    for entry in entries:
        if "command" in entry:
            entry["command"] = rewrite_command(entry["command"])
        elif "arguments" in entry:
            entry["command"] = rewrite_command(" ".join(entry["arguments"]))
            entry.pop("arguments", None)
    DB_PATH.write_text(json.dumps(entries, indent=2) + "\n")


if __name__ == "__main__":
    main()
