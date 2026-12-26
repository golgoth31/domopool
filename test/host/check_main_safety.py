#!/usr/bin/env python3
import re
import sys
from pathlib import Path


def block_bounds(source, opening):
    start = source.find("{", opening)
    if start < 0:
        return None
    depth = 1
    for index in range(start + 1, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return start + 1, index
    return None


def function_bounds(source, name):
    match = re.search(rf"\bvoid\s+{name}\s*\(\s*(?:void\s*)?\)", source)
    if match is None:
        return None
    return block_bounds(source, match.end())


def validate_source(source):
    errors = []

    def require(condition, message):
        if not condition:
            errors.append(message)

    require(
        re.search(r"\bbool\s+watchdogReady\s*=\s*false\s*;", source) is not None,
        "watchdogReady must be a global initialized to false",
    )

    setup_bounds = function_bounds(source, "setup")
    require(setup_bounds is not None, "setup() must exist")
    if setup_bounds is None:
        return errors
    setup = source[slice(*setup_bounds)]

    reconfigure = re.search(
        r"if\s*\(\s*esp_task_wdt_reconfigure\(&wdt_config\)\s*!=\s*ESP_OK\s*\)",
        setup,
    )
    init_check = re.search(
        r"if\s*\(\s*esp_task_wdt_init\(&wdt_config\)\s*!=\s*ESP_OK\s*\)",
        setup,
    )
    add_check = re.search(
        r"if\s*\(\s*esp_task_wdt_add\(NULL\)\s*!=\s*ESP_OK\s*\)",
        setup,
    )
    require(init_check is not None, "esp_task_wdt_init() result must be checked")
    require(add_check is not None, "esp_task_wdt_add(NULL) result must be checked")
    if reconfigure and init_check and add_check:
        fallback_bounds = block_bounds(setup, reconfigure.end())
        require(fallback_bounds is not None, "watchdog reconfigure fallback must be a block")
        if fallback_bounds:
            body_start, body_end = fallback_bounds
            require(
                body_start < init_check.start() < body_end,
                "the init check must be inside the reconfigure fallback",
            )
            require(
                add_check.start() > body_end,
                "the add check must follow the reconfigure fallback",
            )
    else:
        errors.append("watchdog reconfigure/init/add checks must appear in that order")

    ready_assignments = list(re.finditer(r"\bwatchdogReady\s*=\s*true\s*;", setup))
    require(
        len(ready_assignments) == 1,
        "setup() must contain exactly one watchdogReady = true assignment",
    )
    add_bounds = block_bounds(setup, add_check.end()) if add_check else None
    require(add_bounds is not None, "watchdog add failure must be a block")
    if add_bounds:
        body_start, body_end = add_bounds
        for assignment in ready_assignments:
            require(
                not body_start <= assignment.start() < body_end,
                "watchdogReady must not be set inside the watchdog add failure branch",
            )
        require(
            len(ready_assignments) == 1 and ready_assignments[0].start() > body_end,
            "watchdogReady must be set only after the complete watchdog add block",
        )

    watchdog_errors = re.findall(r"\[Watchdog\]([^\"]*)", source)
    require(
        any("init" in error.lower() for error in watchdog_errors),
        "watchdog init failure must print a distinct [Watchdog] error",
    )
    require(
        any("add" in error.lower() for error in watchdog_errors),
        "watchdog add failure must print a distinct [Watchdog] error",
    )
    require(
        len(set(watchdog_errors)) >= 2,
        "watchdog init and add failures must have distinct error messages",
    )

    guarded_reset = re.search(
        r"if\s*\(\s*watchdogReady\s*\)\s*\{\s*"
        r"esp_task_wdt_reset\s*\(\s*\)\s*;\s*\}",
        source,
        re.DOTALL,
    )
    reset_calls = list(re.finditer(r"esp_task_wdt_reset\s*\(\s*\)", source))
    require(
        guarded_reset is not None and len(reset_calls) == 1,
        "the only esp_task_wdt_reset() call must be guarded by watchdogReady",
    )

    timer_comments = {
        "lastReadingTime": (
            r"unsigned\s+long\s+lastReadingTime\s*=\s*0\s*;\s*//[^\n]*"
            r"\b2 seconds per reading\b"
        ),
        "count_time_10s": (
            r"int\s+count_time_10s\s*=\s*0\s*;\s*//[^\n]*\b10 seconds\b"
        ),
        "count_time_30s": (
            r"int\s+count_time_30s\s*=\s*0\s*;\s*//[^\n]*\b30 seconds\b"
        ),
        "count_time_10min": (
            r"int\s+count_time_10min\s*=\s*0\s*;\s*//[^\n]*\b10 minutes\b"
        ),
        "count_time_30min": (
            r"int\s+count_time_30min\s*=\s*0\s*;\s*//[^\n]*\b30 minutes\b"
        ),
    }
    for name, pattern in timer_comments.items():
        require(
            re.search(pattern, source) is not None,
            f"{name} comment must state its actual period",
        )
    require("count_time_24h" not in source, "unused count_time_24h must be removed")

    thresholds = {
        "2-second reading threshold": r"\(millis\(\)\s*-\s*lastReadingTime\)\s*>=\s*2000",
        "10-second counter threshold": r"if\s*\(\s*count_time_10s\s*==\s*5\s*\)",
        "30-second counter threshold": r"if\s*\(\s*count_time_30s\s*==\s*3\s*\)",
        "10-minute counter threshold": r"if\s*\(\s*count_time_10min\s*>=\s*60\s*\)",
        "30-minute counter threshold": r"if\s*\(\s*count_time_30min\s*>=\s*180\s*\)",
    }
    for name, pattern in thresholds.items():
        require(re.search(pattern, source) is not None, f"{name} must remain unchanged")

    return errors


def mutation_errors(source):
    errors = []

    original = """    if (esp_task_wdt_add(NULL) != ESP_OK)
    {
        Serial.println(F(\"[Watchdog] add failed\"));
        return;
    }
    watchdogReady = true;
"""
    mutated = """    if (esp_task_wdt_add(NULL) != ESP_OK)
    {
        Serial.println(F(\"[Watchdog] add failed\"));
        watchdogReady = true;
        return;
    }
"""
    branch_assignment = source.replace(original, mutated, 1)
    if branch_assignment == source:
        errors.append("add-failure branch assignment mutation could not be constructed")
    elif not any(
        "watchdogReady must be set only after" in error
        for error in validate_source(branch_assignment)
    ):
        errors.append("add-failure branch assignment mutation was not rejected")

    return errors


def main():
    root = Path(__file__).resolve().parents[2]
    source = (root / "src/main.cpp").read_text()
    errors = validate_source(source) + mutation_errors(source)
    if errors:
        for error in errors:
            print(f"FAIL: {error}", file=sys.stderr)
        return 1

    print("OK: watchdog guards and 2s/10s/30s/10min/30min timer invariants passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
