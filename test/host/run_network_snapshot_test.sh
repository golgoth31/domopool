#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${HOST_SNAPSHOT_BUILD_DIR:-$ROOT/.cache/network_snapshot}"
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
python3 - "$BUILD_DIR/support/semphr.h" <<'PY'
from pathlib import Path
import sys

header = Path(sys.argv[1])
text = header.read_text()
text = text.replace("#include <mutex>", "#include <cstdlib>\n#include <mutex>", 1)
old = """    if (semaphore == nullptr)
    {
        return pdFALSE;
    }
    semaphore->lock();"""
new = """    if (semaphore == nullptr)
    {
        std::abort();
    }
    semaphore->lock();"""
if old not in text:
    raise SystemExit("FAIL: could not instrument copied mutex stub")
header.write_text(text.replace(old, new, 1))
PY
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
CFLAGS=(-w -DHOST)
if [[ "${HOST_TEST_SANITIZE:-0}" == "1" ]]; then
  CXXFLAGS+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  CFLAGS+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi

cc "${CFLAGS[@]}" -I "$BUILD_DIR" -c "$BUILD_DIR/libb64/cencode.c" -o "$BUILD_DIR/obj/cencode.o"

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
  cc "${CFLAGS[@]}" -I "$NANOPB_DIR" -I "$PROTO_DIR" -c "$source" -o "$output"
}

PROTO_OBJECTS=(
  "$BUILD_DIR/obj/pb_common.o"
  "$BUILD_DIR/obj/pb_encode.o"
  "$BUILD_DIR/obj/pb_decode.o"
  "$BUILD_DIR/obj/domopool.pb.o"
  "$BUILD_DIR/obj/anetwork_stubs.o"
  "$BUILD_DIR/obj/Anetwork.o"
)
compile_proto_c "$NANOPB_DIR/pb_common.c" "$BUILD_DIR/obj/pb_common.o"
compile_proto_c "$NANOPB_DIR/pb_encode.c" "$BUILD_DIR/obj/pb_encode.o"
compile_proto_c "$NANOPB_DIR/pb_decode.c" "$BUILD_DIR/obj/pb_decode.o"
compile_proto_c "$PROTO_DIR/domopool.pb.c" "$BUILD_DIR/obj/domopool.pb.o"
compile_proto_cxx "$BUILD_DIR/support/anetwork_stubs.cpp" \
  "$BUILD_DIR/obj/anetwork_stubs.o" -w
compile_proto_cxx "$ROOT/lib/Anetwork/src/Anetwork.cpp" \
  "$BUILD_DIR/obj/Anetwork.o" -w

SNAPSHOT_TEST_OBJECT="$BUILD_DIR/obj/test_network_snapshot.o"
compile_proto_cxx "$ROOT/test/host/test_network_snapshot.cpp" \
  "$SNAPSHOT_TEST_OBJECT" -Wall -Wextra -Werror
c++ "${CXXFLAGS[@]}" "${COMMON_OBJECTS[@]}" "${PROTO_OBJECTS[@]}" \
  "$SNAPSHOT_TEST_OBJECT" -o "$BUILD_DIR/test_network_snapshot"
"$BUILD_DIR/test_network_snapshot"

python3 - "$ROOT/lib/Anetwork/src/Anetwork.cpp" <<'PY'
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
start = source.index("void startServer(domopool_Config &config)")
prologue = source[start:source.index("    // Serving pages", start)]
take = "xSemaphoreTake(configSnapshotMutex, portMAX_DELAY);"
write = "configSnapshot = config;"
give = "xSemaphoreGive(configSnapshotMutex);"

if prologue.count(write) != 1:
    raise SystemExit("FAIL: expected one startServer snapshot initialization write")
if take not in prologue or give not in prologue:
    raise SystemExit("FAIL: startServer snapshot initialization is not mutex-protected")
if not prologue.index(take) < prologue.index(write) < prologue.index(give):
    raise SystemExit("FAIL: startServer snapshot write must be between mutex take and give")
print("OK: startServer snapshot initialization is mutex-protected")
PY
