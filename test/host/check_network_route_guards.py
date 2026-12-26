#!/usr/bin/env python3
import re
import sys
from pathlib import Path

EXPECTED_SENSITIVE_ROUTES = {
    "/ui/upload",
    "/api/v1/relay",
    "/api/v1/auto/disable",
    "/api/v1/pump/time",
    "/api/v1/mqtt/set",
    "/api/v1/mqtt/enable",
    "/api/v1/mqtt/disable",
    "/api/v1/sensors/reset",
    "/api/v1/alarms/reset",
    "/api/v1/wp/set",
    "/api/v1/wp/enable",
    "/api/v1/wp/disable",
    "/api/v1/adc/set",
    "/api/v1/limits/set",
    "/api/v1/reboot",
    "/api/v1/config",
    "/api/v1/config/reset",
}
CALLBACK = re.compile(r"AsyncWebServerRequest \*request\b")
GUARDED_CALLBACK = re.compile(
    r"AsyncWebServerRequest \*request\b[^)]*\)\s*\{\s*"
    r"if \(!authorizeRequest\(request\)\)"
)


def server_blocks(source):
    marker = "server.on("
    start = 0
    while True:
        start = source.find(marker, start)
        if start < 0:
            return
        index = start + len(marker)
        depth = 1
        in_string = False
        escaped = False
        while depth:
            char = source[index]
            if in_string:
                if escaped:
                    escaped = False
                elif char == "\\":
                    escaped = True
                elif char == '"':
                    in_string = False
            elif char == '"':
                in_string = True
            elif char == "(":
                depth += 1
            elif char == ")":
                depth -= 1
            index += 1
        yield source[start:index]
        start = index


def main():
    root = Path(__file__).resolve().parents[2]
    source = (root / "lib/Anetwork/src/Anetwork.cpp").read_text()
    routes = {}
    for block in server_blocks(source):
        match = re.match(r'server\.on\(\s*"([^"]+)"', block)
        if match:
            routes[match.group(1)] = block

    sensitive = {
        path for path in routes
        if path == "/ui/upload" or path.startswith("/api/v1/")
    }
    errors = []
    if sensitive != EXPECTED_SENSITIVE_ROUTES:
        errors.append(
            f"sensitive routes differ: missing={EXPECTED_SENSITIVE_ROUTES - sensitive}, "
            f"unexpected={sensitive - EXPECTED_SENSITIVE_ROUTES}"
        )

    callback_total = 0
    guard_total = 0
    for path in sorted(sensitive & EXPECTED_SENSITIVE_ROUTES):
        block = routes[path]
        callbacks = len(CALLBACK.findall(block))
        guards = len(GUARDED_CALLBACK.findall(block))
        callback_total += callbacks
        guard_total += guards
        if callbacks == 0 or guards != callbacks:
            errors.append(f"{path}: {guards} entry guards for {callbacks} callbacks")

    if callback_total != 24 or guard_total != 24:
        errors.append(f"expected 24 callbacks/guards, got {callback_total}/{guard_total}")

    if errors:
        for error in errors:
            print(f"FAIL: {error}", file=sys.stderr)
        return 1
    print(f"OK: {len(sensitive)} sensitive routes, {guard_total} entry guards")
    return 0


if __name__ == "__main__":
    sys.exit(main())
