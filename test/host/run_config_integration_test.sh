#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${HOST_CONFIG_INTEGRATION_BUILD_DIR:-$ROOT/.cache/config_integration}"
NANOPB_DIR="$ROOT/.pio/libdeps/esp32dev/Nanopb"
PROTO_DIR="$ROOT/.pio/libdeps/esp32dev/domopool-proto/src"
ARDUINOJSON_DIR="$ROOT/.pio/libdeps/esp32dev/ArduinoJson/src"

if [[ ! -f "$NANOPB_DIR/pb.h" || ! -f "$PROTO_DIR/domopool.pb.h" || ! -f "$ARDUINOJSON_DIR/ArduinoJson.h" ]]; then
  echo "FAIL: Nanopb/ArduinoJson/domopool-proto sources not found; run pio run -e esp32dev first" >&2
  exit 1
fi

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"

c++ -std=c++17 -Wall -Wextra -Werror -DHOST \
  -I "$ROOT/test/host/config_integration_support" \
  -I "$ROOT/lib/Aconfig/src" \
  -I "$ROOT/lib/Anetwork/src" \
  -I "$ROOT/test/host/sensor_pump_support" \
  -I "$ROOT/test/host/network_http_support" \
  -I "$NANOPB_DIR" \
  -I "$PROTO_DIR" \
  -I "$ARDUINOJSON_DIR" \
  "$ROOT/test/host/test_config_integration.cpp" \
  "$ROOT/lib/Aconfig/src/Aconfig.cpp" \
  -o "$BUILD_DIR/test_config_integration"

"$BUILD_DIR/test_config_integration" --validation
"$BUILD_DIR/test_config_integration" --reset-sensors
"$BUILD_DIR/test_config_integration" --reboot
"$BUILD_DIR/test_config_integration" --dirty-reset-sensors
"$BUILD_DIR/test_config_integration" --dirty-reboot
"$BUILD_DIR/test_config_integration" --failing-storage
