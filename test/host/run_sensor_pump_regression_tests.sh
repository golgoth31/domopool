#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="$ROOT/.cache/sensor_pump_regression"
NANOPB_DIR="$ROOT/.pio/libdeps/esp32dev/Nanopb"
PROTO_DIR="$ROOT/.pio/libdeps/esp32dev/domopool-proto/src"
ARDUINOJSON_DIR="$ROOT/.pio/libdeps/esp32dev/ArduinoJson/src"

if [[ ! -f "$NANOPB_DIR/pb.h" || ! -f "$PROTO_DIR/domopool.pb.h" || ! -f "$ARDUINOJSON_DIR/ArduinoJson.h" ]]; then
  echo "FAIL: Nanopb/ArduinoJson/domopool-proto sources not found; run pio run -e esp32dev first" >&2
  exit 1
fi

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"

CXXFLAGS=(-std=c++17 -Wall -Wextra -Werror)
COMMON_INCLUDES=(
  -I "$ROOT/test/host/sensor_pump_support"
  -I "$ROOT/lib/Atime/src"
  -I "$ROOT/lib/Aconfig/src"
  -I "$NANOPB_DIR"
  -I "$PROTO_DIR"
)

c++ "${CXXFLAGS[@]}" "${COMMON_INCLUDES[@]}" \
  -I "$ROOT/lib/Asensors/src" \
  "$ROOT/test/host/test_sensors.cpp" \
  "$ROOT/lib/Asensors/src/Asensors.cpp" \
  -o "$BUILD_DIR/test_sensors"
"$BUILD_DIR/test_sensors"

c++ "${CXXFLAGS[@]}" "${COMMON_INCLUDES[@]}" \
  -I "$ROOT/lib/Apump/src" \
  -I "$ROOT/lib/Aconfig/src" \
  -I "$ARDUINOJSON_DIR" \
  "$ROOT/test/host/test_pump.cpp" \
  "$ROOT/lib/Apump/src/Apump.cpp" \
  "$ROOT/lib/Aconfig/src/Aconfig.cpp" \
  -o "$BUILD_DIR/test_pump"
"$BUILD_DIR/test_pump"
