#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="$ROOT/.cache/network_ota_fs_ip_runtime"
LIB_DIR="$ROOT/.pio/libdeps/esp32dev/ESPAsyncWebServer"
NANOPB_DIR="$ROOT/.pio/libdeps/esp32dev/Nanopb"
PROTO_DIR="$ROOT/.pio/libdeps/esp32dev/domopool-proto/src"

if [[ ! -d "$LIB_DIR/src" ]]; then
  echo "FAIL: ESPAsyncWebServer sources not found at $LIB_DIR/src; run 'pio run -e esp32dev' first" >&2
  exit 1
fi
if [[ ! -f "$NANOPB_DIR/pb.h" || ! -f "$PROTO_DIR/domopool.pb.h" ]]; then
  echo "FAIL: Nanopb/domopool-proto sources not found under .pio/libdeps/esp32dev" >&2
  exit 1
fi

CORE_DIR="${ARDUINO_ESP32_CORE:-$HOME/.platformio/packages/framework-arduinoespressif32/cores/esp32}"
if [[ ! -f "$CORE_DIR/WString.cpp" ]]; then
  CORE_DIR="$(find -L "$HOME/.platformio/packages" -path '*/cores/esp32/WString.cpp' -print 2>/dev/null | head -n 1 | sed 's#/WString.cpp$##')"
fi
if [[ -z "$CORE_DIR" || ! -f "$CORE_DIR/WString.cpp" || ! -f "$CORE_DIR/libb64/cencode.c" ]]; then
  echo "FAIL: ESP32 Arduino core sources not found; set ARDUINO_ESP32_CORE to the core directory" >&2
  exit 1
fi

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR/support" "$BUILD_DIR/libb64" "$BUILD_DIR/include" "$BUILD_DIR/obj"

cp -R "$ROOT/test/host/network_http_support/." "$BUILD_DIR/support/"
for file in WString.h WString.cpp Print.h Print.cpp Stream.h Stream.cpp Printable.h; do
  cp "$CORE_DIR/$file" "$BUILD_DIR/support/$file"
done
cp -R "$CORE_DIR/libb64/." "$BUILD_DIR/libb64/"
cp "$ROOT/test/host/include/time.h" "$BUILD_DIR/include/time.h"

INCLUDES=(
  -I "$ROOT/lib/Anetwork/src"
  -isystem "$BUILD_DIR/support"
  -isystem "$LIB_DIR/src"
  -isystem "$LIB_DIR/examples/arduino_emulator"
  -isystem "$BUILD_DIR"
)
CXXFLAGS=(-std=c++17 -DHOST -DARDUINO=10813)

cc -w -DHOST -I "$BUILD_DIR" -c "$BUILD_DIR/libb64/cencode.c" -o "$BUILD_DIR/obj/cencode.o"

SUPPORT_SRCS=(
  "$BUILD_DIR/support/AsyncTCP.cpp"
  "$BUILD_DIR/support/noniso.cpp"
  "$BUILD_DIR/support/WString.cpp"
  "$BUILD_DIR/support/Print.cpp"
  "$BUILD_DIR/support/Stream.cpp"
  "$BUILD_DIR/support/MD5Builder.cpp"
  "$BUILD_DIR/support/cbuf.cpp"
)
LIB_SRCS=(
  "$LIB_DIR/src/WebRequest.cpp"
  "$LIB_DIR/src/WebResponses.cpp"
  "$LIB_DIR/src/WebHandlers.cpp"
  "$LIB_DIR/src/WebServer.cpp"
  "$LIB_DIR/src/Middleware.cpp"
  "$LIB_DIR/src/AsyncWebHeader.cpp"
  "$LIB_DIR/src/WebAuthentication.cpp"
  "$LIB_DIR/src/AsyncWebServerRequest.cpp"
  "$LIB_DIR/examples/arduino_emulator/FS.cpp"
)
COMMON_OBJECTS=("$BUILD_DIR/obj/cencode.o")

compile_object() {
  local source="$1"
  local output="$2"
  shift 2
  c++ "${CXXFLAGS[@]}" "$@" "${INCLUDES[@]}" -c "$source" -o "$output"
}

for source in "${SUPPORT_SRCS[@]}" "${LIB_SRCS[@]}"; do
  name="$(basename "$source")"
  output="$BUILD_DIR/obj/${name%.*}.o"
  compile_object "$source" "$output" -w
  COMMON_OBJECTS+=("$output")
done

# Test 1: production adapter against the real request parser, route dispatch,
# and response emission using the minimal in-memory AsyncClient test client.
RUNTIME_TEST_OBJECT="$BUILD_DIR/obj/test_network_http_runtime.o"
compile_object "$ROOT/test/host/test_network_http_runtime.cpp" "$RUNTIME_TEST_OBJECT" \
  -Wall -Wextra -Werror
c++ "${CXXFLAGS[@]}" "${COMMON_OBJECTS[@]}" "$RUNTIME_TEST_OBJECT" \
  -o "$BUILD_DIR/test_network_http_runtime"
"$BUILD_DIR/test_network_http_runtime"

# Test 2: real production route registrations and callback guards from
# Anetwork.cpp, with only hardware/API dependencies stubbed on the host.
PROTO_DEFINES=(
  '-DARDUINO_BOARD="esp32dev"'
  '-DTFT_ESPI_VERSION="test"'
  '-DDALLASTEMPLIBVERSION="test"'
  '-DNANOPB_VERSION="test"'
  -DPLATFORMIO=0
)
PROTO_INCLUDES=(
  -I "$ROOT/test/host/network_http_support/anetwork_stubs"
  -I "$ROOT/lib/Anetwork/src"
  -I "$ROOT/lib/Aconfig/src"
  -isystem "$BUILD_DIR/support"
  -isystem "$LIB_DIR/src"
  -isystem "$LIB_DIR/examples/arduino_emulator"
  -isystem "$NANOPB_DIR"
  -isystem "$PROTO_DIR"
  -isystem "$BUILD_DIR"
)

compile_proto_cxx() {
  local source="$1"
  local output="$2"
  shift 2
  c++ "${CXXFLAGS[@]}" "${PROTO_DEFINES[@]}" "$@" "${PROTO_INCLUDES[@]}" \
    -c "$source" -o "$output"
}

compile_proto_c() {
  local source="$1"
  local output="$2"
  cc -w -DHOST -I "$NANOPB_DIR" -I "$PROTO_DIR" -c "$source" -o "$output"
}

PROTO_OBJECTS=("$BUILD_DIR/obj/pb_common.o" "$BUILD_DIR/obj/pb_encode.o" \
  "$BUILD_DIR/obj/pb_decode.o" "$BUILD_DIR/obj/domopool.pb.o" \
  "$BUILD_DIR/obj/anetwork_stubs.o" "$BUILD_DIR/obj/Anetwork.o")
compile_proto_c "$NANOPB_DIR/pb_common.c" "$BUILD_DIR/obj/pb_common.o"
compile_proto_c "$NANOPB_DIR/pb_encode.c" "$BUILD_DIR/obj/pb_encode.o"
compile_proto_c "$NANOPB_DIR/pb_decode.c" "$BUILD_DIR/obj/pb_decode.o"
compile_proto_c "$PROTO_DIR/domopool.pb.c" "$BUILD_DIR/obj/domopool.pb.o"
compile_proto_cxx "$BUILD_DIR/support/anetwork_stubs.cpp" \
  "$BUILD_DIR/obj/anetwork_stubs.o" -w
compile_proto_cxx "$ROOT/lib/Anetwork/src/Anetwork.cpp" \
  "$BUILD_DIR/obj/Anetwork.o" -w

ROUTES_TEST_OBJECT="$BUILD_DIR/obj/test_network_production_routes.o"
compile_proto_cxx "$ROOT/test/host/test_network_production_routes.cpp" \
  "$ROUTES_TEST_OBJECT" -Wall -Wextra -Werror

c++ "${CXXFLAGS[@]}" "${COMMON_OBJECTS[@]}" "${PROTO_OBJECTS[@]}" \
  "$ROUTES_TEST_OBJECT" -o "$BUILD_DIR/test_network_production_routes"
"$BUILD_DIR/test_network_production_routes"

# Test 3: real production OTA setup/callbacks, SPIFFS mount handling, and
# checkIP. The shared serial/AsyncTCP stubs cannot observe log text or HTTP
# begin/end calls, so the source invariants below cover those specific edges.
OTA_FS_IP_TEST_OBJECT="$BUILD_DIR/obj/test_network_ota_fs_ip.o"
compile_proto_cxx "$ROOT/test/host/test_network_ota_fs_ip.cpp" \
  "$OTA_FS_IP_TEST_OBJECT" -Wall -Wextra -Werror
c++ "${CXXFLAGS[@]}" "${COMMON_OBJECTS[@]}" "${PROTO_OBJECTS[@]}" \
  "$OTA_FS_IP_TEST_OBJECT" -o "$BUILD_DIR/test_network_ota_fs_ip"
"$BUILD_DIR/test_network_ota_fs_ip"

python3 - "$ROOT/lib/Anetwork/src/Anetwork.cpp" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()


def require(condition, message):
    if not condition:
        raise SystemExit(f"FAIL: {message}")


ota = source.split("void startOTA()", 1)[1].split("void startServer", 1)[0]
check_ip = source.split("bool checkIP(const char *ip)", 1)[1].split(
    "void startOTA()", 1
)[0]
network = source.split("bool startNetwork(", 1)[1]

log = 'Serial.println("[OTA] no password configured");'
require(log in ota, "missing exact no-password OTA log")
require(
    ota.index(log) < ota.index("ArduinoOTA.setHostname"),
    "no-password log/return must precede OTA setup",
)
require(
    "unsigned int percent = otaPercent(progress, total);" in ota,
    "OTA progress must use otaPercent",
)

on_end = ota.split(".onEnd", 1)[1].split(".onProgress", 1)[0]
require(on_end.count("server.begin();") == 1, "OTA end must restart HTTP once")
require(
    on_end.index('Serial.println("\\nEnd");') < on_end.index("server.begin();"),
    "OTA end must log before restarting HTTP",
)

on_error = ota.split(".onError", 1)[1].split("ArduinoOTA.begin();", 1)[0]
require(on_error.count("server.begin();") == 1, "OTA error must restart HTTP once")
require(
    on_error.rindex("Serial.println") < on_error.index("server.begin();"),
    "OTA error must log before restarting HTTP",
)

require(
    "unsigned int ip1, ip2, ip3, ip4;" in check_ip,
    "checkIP must use unsigned-int octets",
)
require("checkIp.fromString(ip)" in check_ip, "checkIP must retain IPAddress validation")
require(
    'sscanf(ip, "%u.%u.%u.%u", &ip1, &ip2, &ip3, &ip4) == 4' in check_ip,
    "checkIP must require four unsigned assignments",
)

mount = network.split("if (!SPIFFS.begin(false))", 1)[1].split(
    'Serial.print(F("[WiFi] Connecting "))', 1
)[0]
require("return false;" in mount, "SPIFFS mount failure must return false")

print("OK: production OTA/SPIFFS/IP source invariants passed")
PY
