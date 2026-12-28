#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="$ROOT/.cache/infos_runtime"
LIB_DIR="$ROOT/.pio/libdeps/esp32dev/ESPAsyncWebServer"
NANOPB_DIR="$ROOT/.pio/libdeps/esp32dev/Nanopb"
PROTO_DIR="$ROOT/.pio/libdeps/esp32dev/domopool-proto/src"

if [[ ! -d "$LIB_DIR/src" ]]; then
  echo "FAIL: ESPAsyncWebServer sources not found; run pio run -e esp32dev first" >&2
  exit 1
fi
if [[ ! -f "$NANOPB_DIR/pb.h" || ! -f "$PROTO_DIR/domopool.pb.h" ]]; then
  echo "FAIL: Nanopb/domopool-proto sources not found" >&2
  exit 1
fi

CORE_DIR="${ARDUINO_ESP32_CORE:-$HOME/.platformio/packages/framework-arduinoespressif32/cores/esp32}"
if [[ ! -f "$CORE_DIR/WString.cpp" ]]; then
  CORE_DIR="$(find -L "$HOME/.platformio/packages" -path '*/cores/esp32/WString.cpp' -print 2>/dev/null | head -n 1 | sed 's#/WString.cpp$##')"
fi
if [[ -z "$CORE_DIR" || ! -f "$CORE_DIR/WString.cpp" || ! -f "$CORE_DIR/libb64/cencode.c" ]]; then
  echo "FAIL: ESP32 Arduino core sources not found" >&2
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
mkdir -p "$BUILD_DIR/support/nanopb"
cp "$NANOPB_DIR"/*.h "$BUILD_DIR/support/nanopb/"
cp "$ROOT/test/host/infos_runtime_sources.h" "$BUILD_DIR/support/infos_runtime_sources.h"

python3 - "$BUILD_DIR/support" <<'PY'
from pathlib import Path
import sys

support = Path(sys.argv[1])
stubs = support / "anetwork_stubs.cpp"
text = stubs.read_text()
old = 'extern "C" const char *esp_get_idf_version() { return "host-test"; }'
new = 'extern "C" const char *esp_get_idf_version() { return hostEspIdfVersion; }'
if old not in text:
    raise SystemExit("FAIL: could not instrument copied esp_get_idf_version stub")
stubs.write_text(text.replace(old, new))

(support / "anetwork_stubs/ArduinoJson/version.hpp").write_text(
    '#pragma once\n#ifndef ARDUINOJSON_VERSION\n#define ARDUINOJSON_VERSION "test"\n#endif\n'
)

pb = support / "nanopb/pb.h"
text = pb.read_text()
old = '#define NANOPB_VERSION "nanopb-0.4.9.3"'
new = '#ifndef NANOPB_VERSION\n#define NANOPB_VERSION "nanopb-0.4.9.3"\n#endif'
if old not in text:
    raise SystemExit("FAIL: could not guard copied NANOPB_VERSION")
pb.write_text(text.replace(old, new, 1))
PY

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

RUNTIME_TEST_OBJECT="$BUILD_DIR/obj/test_network_http_runtime.o"
compile_object "$ROOT/test/host/test_network_http_runtime.cpp" "$RUNTIME_TEST_OBJECT" \
  -Wall -Wextra -Werror
c++ "${CXXFLAGS[@]}" "${COMMON_OBJECTS[@]}" "$RUNTIME_TEST_OBJECT" \
  -o "$BUILD_DIR/test_network_http_runtime"
"$BUILD_DIR/test_network_http_runtime"

BASE_DEFINES=(
  -DARDUINO_BOARD=hostBoardName
  -DTFT_ESPI_VERSION=hostTftEspiVersion
  -DDALLASTEMPLIBVERSION=hostDallastempVersion
  -DNANOPB_VERSION=hostNanopbVersion
  -DARDUINOJSON_VERSION=hostArduinojsonVersion
  -D__VERSION__=hostXtensaVersion
  -DPLATFORMIO=0
)
PROTO_INCLUDES=(
  -I "$BUILD_DIR/support/anetwork_stubs"
  -I "$ROOT/lib/Anetwork/src"
  -I "$ROOT/lib/Aconfig/src"
  -isystem "$BUILD_DIR/support"
  -isystem "$LIB_DIR/src"
  -isystem "$LIB_DIR/examples/arduino_emulator"
  -isystem "$BUILD_DIR/support/nanopb"
  -isystem "$NANOPB_DIR"
  -isystem "$PROTO_DIR"
  -isystem "$BUILD_DIR"
)

compile_proto_cxx() {
  local source="$1"
  local output="$2"
  shift 2
  c++ "${CXXFLAGS[@]}" "${BASE_DEFINES[@]}" "$@" \
    -include "$BUILD_DIR/support/infos_runtime_sources.h" "${PROTO_INCLUDES[@]}" \
    -c "$source" -o "$output"
}

compile_proto_c() {
  local source="$1"
  local output="$2"
  cc -w -DHOST -I "$NANOPB_DIR" -I "$PROTO_DIR" -c "$source" -o "$output"
}

PROTO_COMMON_OBJECTS=(
  "$BUILD_DIR/obj/pb_common.o"
  "$BUILD_DIR/obj/pb_encode.o"
  "$BUILD_DIR/obj/pb_decode.o"
  "$BUILD_DIR/obj/domopool.pb.o"
  "$BUILD_DIR/obj/anetwork_stubs.o"
)
compile_proto_c "$NANOPB_DIR/pb_common.c" "$BUILD_DIR/obj/pb_common.o"
compile_proto_c "$NANOPB_DIR/pb_encode.c" "$BUILD_DIR/obj/pb_encode.o"
compile_proto_c "$NANOPB_DIR/pb_decode.c" "$BUILD_DIR/obj/pb_decode.o"
compile_proto_c "$PROTO_DIR/domopool.pb.c" "$BUILD_DIR/obj/domopool.pb.o"
compile_proto_cxx "$BUILD_DIR/support/anetwork_stubs.cpp" \
  "$BUILD_DIR/obj/anetwork_stubs.o" -w

INFOS_TEST_OBJECT="$BUILD_DIR/obj/test_infos_runtime.o"
compile_proto_cxx "$ROOT/test/host/test_infos_runtime.cpp" "$INFOS_TEST_OBJECT" \
  -w '-D__DATE__="date"' '-D__TIME__="time"'

compile_and_link_infos() {
  local variant="$1"
  shift
  local anetwork_object="$BUILD_DIR/obj/Anetwork_${variant}.o"
  local binary="$BUILD_DIR/test_infos_${variant}"
  compile_proto_cxx "$ROOT/lib/Anetwork/src/Anetwork.cpp" "$anetwork_object" -w "$@"
  c++ "${CXXFLAGS[@]}" "${COMMON_OBJECTS[@]}" "${PROTO_COMMON_OBJECTS[@]}" \
    "$anetwork_object" "$INFOS_TEST_OBJECT" -o "$binary"
}

failures=0
run_case() {
  local variant="$1"
  local test_case="$2"
  if ! "$BUILD_DIR/test_infos_${variant}" "$test_case"; then
    failures=$((failures + 1))
  fi
}

compile_and_link_infos runtime '-D__DATE__="date"' '-D__TIME__="time"'
for test_case in normal board esp_idf xtensa tft_espi dallastemp nanopb arduinojson; do
  run_case runtime "$test_case"
done

compile_and_link_infos domopool \
  '-D__DATE__="date"' '-D__TIME__="time"' \
  -DDOMOPOOL_VERSION=DDDDDDDDDDDDDDDDDDDD
run_case domopool domopool

DATE_ACCEPT="$(python3 -c 'print("C" * 118)')"
DATE_REJECT="$(python3 -c 'print("C" * 119)')"
compile_and_link_infos compile_accept \
  "-D__DATE__=\"${DATE_ACCEPT}\"" '-D__TIME__="12345678"'
run_case compile_accept compile_accept
compile_and_link_infos compile_reject \
  "-D__DATE__=\"${DATE_REJECT}\"" '-D__TIME__="12345678"'
run_case compile_reject compile_reject

if ((failures != 0)); then
  echo "FAIL: $failures focused infos runtime cases failed" >&2
  exit 1
fi

python3 - "$ROOT/lib/Anetwork/src/Anetwork.cpp" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
root = source.split('server.on(\n        "/",', 1)[1].split("// favicon", 1)[0]


def require(condition, message):
    if not condition:
        raise SystemExit(f"FAIL: {message}")


require("strcpy(" not in root and "strncpy(" not in root,
        "infos handler must not contain strcpy or strncpy")
guard = "if (compile.length() >= sizeof(infos.compile))"
require(guard in root, "compile length guard is missing")
require(root.index(guard) < root.index("strlcpy("),
        "compile length guard must precede every infos copy")
require("request->send(400);" in root[root.index(guard):root.index("strlcpy(")],
        "overlong compile string must send HTTP 400 before copying")

calls = [
    "strlcpy(infos.board_name, ARDUINO_BOARD, sizeof(infos.board_name));",
    "strlcpy(infos.compile, compile.c_str(), sizeof(infos.compile));",
    "strlcpy(infos.versions.domopool, DOMOPOOL_STR(DOMOPOOL_VERSION), sizeof(infos.versions.domopool));",
    "strlcpy(infos.versions.esp_idf, esp_get_idf_version(), sizeof(infos.versions.esp_idf));",
    "strlcpy(infos.versions.tft_espi, TFT_ESPI_VERSION, sizeof(infos.versions.tft_espi));",
    "strlcpy(infos.versions.xtensa, __VERSION__, sizeof(infos.versions.xtensa));",
    "strlcpy(infos.versions.dallastemp, DALLASTEMPLIBVERSION, sizeof(infos.versions.dallastemp));",
    'strlcpy(infos.versions.ads1115, "0.6.2", sizeof(infos.versions.ads1115));',
    "strlcpy(infos.versions.nanopb, NANOPB_VERSION, sizeof(infos.versions.nanopb));",
    'strlcpy(infos.versions.mqtt, "3.1.1", sizeof(infos.versions.mqtt));',
    "strlcpy(infos.versions.arduinojson, ARDUINOJSON_VERSION, sizeof(infos.versions.arduinojson));",
]
for call in calls:
    require(call in root, f"missing bounded copy: {call}")
require(root.count("strlcpy(") == len(calls),
        "infos handler must contain exactly the eleven approved bounded copies")
require("infos.versions.ads1115[sizeof(infos.versions.ads1115) - 1] = '\\0';" in root,
        "ads1115 explicit termination must be retained")
print("OK: production infos bounded-copy source invariants passed")
PY
