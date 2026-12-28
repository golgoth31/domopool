#!/usr/bin/env python3
import re
import sys
from pathlib import Path

# Everything else must authorize in each callback. test_network_production_routes
# checks the behaviour of the individual routes.
PUBLIC_ROUTES = {'"/"', '"/favicon.*"', '"/bundle.js"'}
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
    errors = []
    guard_total = 0
    for block in server_blocks(source):
        path = re.match(r"server\.on\(\s*([^,]+),", block).group(1).strip()
        if path in PUBLIC_ROUTES and "HTTP_POST" not in block:
            continue
        callbacks = len(CALLBACK.findall(block))
        guards = len(GUARDED_CALLBACK.findall(block))
        guard_total += guards
        if callbacks == 0 or guards != callbacks:
            errors.append(f"{path}: {guards} entry guards for {callbacks} callbacks")
    if guard_total == 0:
        errors.append("no protected route found")

    if errors:
        for error in errors:
            print(f"FAIL: {error}", file=sys.stderr)
        return 1
    print(f"OK: every non-public route callback is guarded ({guard_total})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
