#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="$ROOT/.cache/display_cache"

rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"

c++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-parameter \
  -I "$ROOT/test/host/display_support" \
  "$ROOT/test/host/test_display_cache.cpp" \
  -o "$BUILD_DIR/test_display_cache"
"$BUILD_DIR/test_display_cache"
