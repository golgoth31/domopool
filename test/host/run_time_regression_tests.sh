#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="$ROOT/.cache/time_regression"
NANOPB_DIR="$ROOT/.pio/libdeps/esp32dev/Nanopb"
PROTO_DIR="$ROOT/.pio/libdeps/esp32dev/domopool-proto/src"

if [[ ! -f "$NANOPB_DIR/pb.h" || ! -f "$PROTO_DIR/domopool.pb.h" ]]; then
  echo "FAIL: Nanopb/domopool-proto sources not found; run pio run -e esp32dev first" >&2
  exit 1
fi

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"

c++ -std=c++17 -Wall -Wextra -Werror \
  -I "$ROOT/test/host/time_support" \
  -I "$ROOT/test/host/sensor_pump_support" \
  -I "$ROOT/lib/Atime/src" \
  -I "$NANOPB_DIR" \
  -I "$PROTO_DIR" \
  "$ROOT/test/host/test_time.cpp" \
  "$ROOT/lib/Atime/src/Atime.cpp" \
  -o "$BUILD_DIR/test_time"
"$BUILD_DIR/test_time"
