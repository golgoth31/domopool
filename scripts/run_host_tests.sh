#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
mkdir -p .cache

run_pure_test() {
  local name="$1"
  shift
  local binary=".cache/$name"
  c++ -std=c++17 -Wall -Wextra -Werror "$@" -o "$binary"
  "$binary"
}

run_pure_test test_pump_safety \
  -Ilib/Apump/src test/host/test_pump_safety.cpp
run_pure_test test_pressure_alarm \
  -Ilib/Asensors/src test/host/test_pressure_alarm.cpp
run_pure_test test_device_address -Ilib/Asensors/src test/host/test_device_address.cpp
run_pure_test test_config_validation -Ilib/Aconfig/src test/host/test_config_validation.cpp
run_pure_test test_monotonic_time -Ilib/Atime/src test/host/test_monotonic_time.cpp
run_pure_test test_network_security \
  -Ilib/Anetwork/src test/host/test_network_security.cpp
run_pure_test test_mqtt_publication -Ilib/Anetwork/src test/host/test_mqtt_publication.cpp
run_pure_test test_protobuf_body \
  -Ilib/Anetwork/src test/host/test_protobuf_body.cpp

python3 test/host/check_network_route_guards.py
python3 test/host/check_config_ready.py
python3 test/host/check_post_enabled.py

# Every runtime runner uses a dedicated build directory, so they can run
# concurrently. Output is kept per suite and printed in order.
LOG_DIR=.cache/host_test_logs
rm -rf "$LOG_DIR"
mkdir -p "$LOG_DIR"
SUITES=(
  run_protobuf_runtime_test
  run_sensor_pump_regression_tests
  run_config_integration_test
  run_time_regression_tests
  run_display_cache_test
  run_network_http_runtime_test
  run_network_commands_test
  run_network_snapshot_test
  run_network_upload_test
  run_network_ota_fs_ip_test
  run_infos_runtime_test
)
status=0
printf '%s\n' "${SUITES[@]}" | xargs -P "${HOST_TEST_JOBS:-4}" -I '{}' \
  sh -c 'if "test/host/$1.sh" >"$2/$1.log" 2>&1; then :; else echo "$1" >>"$2/failed"; exit 1; fi' \
  _ '{}' "$LOG_DIR" || status=1
for suite in "${SUITES[@]}"; do
  cat "$LOG_DIR/$suite.log" || status=1
done
if [[ -f "$LOG_DIR/failed" ]]; then
  sed 's/^/FAIL: suite /' "$LOG_DIR/failed" >&2
  status=1
fi
exit "$status"
