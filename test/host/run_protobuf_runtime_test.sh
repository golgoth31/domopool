#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD="$ROOT/.cache/network_protobuf_runtime"
LIB_DIR="$ROOT/.pio/libdeps/esp32dev/ESPAsyncWebServer"
NANOPB_DIR="$ROOT/.pio/libdeps/esp32dev/Nanopb"
PROTO_DIR="$ROOT/.pio/libdeps/esp32dev/domopool-proto/src"
SANITIZE_FLAGS=(-fsanitize=address,undefined -fno-omit-frame-pointer)

# Build every HTTP, production, protobuf, and test object in a dedicated
# address/undefined-sanitizer build. LeakSanitizer is unavailable on this
# macOS host, so leak detection is disabled and is not claimed as coverage.
ASAN_OPTIONS=halt_on_error=1:detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 \
  HOST_HTTP_BUILD_DIR="$BUILD" HOST_TEST_SANITIZE=1 \
  "$ROOT/test/host/run_network_http_runtime_test.sh"

DEFINES=(-DHOST -DARDUINO=10813 '-DARDUINO_BOARD="esp32dev"' '-DTFT_ESPI_VERSION="test"' '-DDALLASTEMPLIBVERSION="test"' '-DNANOPB_VERSION="test"' -DPLATFORMIO=0)
INCLUDES=(-I "$ROOT/test/host/network_http_support/anetwork_stubs" -I "$ROOT/lib/Anetwork/src" -isystem "$BUILD/support" -isystem "$LIB_DIR/src" -isystem "$LIB_DIR/examples/arduino_emulator" -isystem "$NANOPB_DIR" -isystem "$PROTO_DIR" -isystem "$BUILD")

c++ -std=c++17 "${DEFINES[@]}" "${SANITIZE_FLAGS[@]}" -Wall -Wextra -Werror "${INCLUDES[@]}" \
  -c "$ROOT/test/host/test_protobuf_runtime.cpp" -o "$BUILD/obj/test_protobuf_runtime.o"

# Do not allow a future link-only sanitizer regression to pass silently.
for object in "$BUILD"/obj/*.o; do
  if ! nm -u "$object" | grep -E '__(asan|ubsan)' >/dev/null; then
    echo "FAIL: sanitizer instrumentation missing from $object" >&2
    exit 1
  fi
done

c++ -std=c++17 -DHOST -DARDUINO=10813 "${SANITIZE_FLAGS[@]}" \
  "$BUILD/obj/test_protobuf_runtime.o" \
  "$BUILD/obj/cencode.o" "$BUILD/obj/AsyncTCP.o" "$BUILD/obj/noniso.o" \
  "$BUILD/obj/WString.o" "$BUILD/obj/Print.o" "$BUILD/obj/Stream.o" \
  "$BUILD/obj/MD5Builder.o" "$BUILD/obj/cbuf.o" "$BUILD/obj/WebRequest.o" \
  "$BUILD/obj/WebResponses.o" "$BUILD/obj/WebHandlers.o" "$BUILD/obj/WebServer.o" \
  "$BUILD/obj/Middleware.o" "$BUILD/obj/AsyncWebHeader.o" \
  "$BUILD/obj/WebAuthentication.o" "$BUILD/obj/AsyncWebServerRequest.o" \
  "$BUILD/obj/FS.o" "$BUILD/obj/pb_common.o" "$BUILD/obj/pb_encode.o" \
  "$BUILD/obj/pb_decode.o" "$BUILD/obj/domopool.pb.o" \
  "$BUILD/obj/anetwork_stubs.o" "$BUILD/obj/Anetwork.o" \
  -o "$BUILD/test_protobuf_runtime"
ASAN_OPTIONS=halt_on_error=1:detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 \
  "$BUILD/test_protobuf_runtime"
