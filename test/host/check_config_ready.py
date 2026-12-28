#!/usr/bin/env python3
import re
import sys
from pathlib import Path


LOOP_WORK_INVENTORY = {
    "display": (
        "displayPressed",
        "displaySensors",
        "displayDate",
        "displayWifi",
        "displayServices",
        "displayProgressBar",
        "displayRelay",
        "displayPageMain",
    ),
    "network": (
        "handleNetwork",
        "restartNetwork",
        "sendTempsMqtt",
        "sendMetricsMqtt",
        "sendAlarmsMqtt",
        "sendStatesMqtt",
    ),
    "sensor": ("getWP", "getDS18B20"),
    "preferences-configuration": (
        "configNeedsReload",
        "pref2config",
        "config2pref",
        "loadDefaultConfig",
        "initConfigData",
        "saveConfiguration",
    ),
    "relay": ("setLightState", "setFilterState", "setPhState"),
    "time": ("setSytemTime",),
}

# Kept independent of LOOP_WORK_INVENTORY so the mutation checks can detect an
# accidental omission from the validator's inventory.
EXPECTED_LOOP_WORK_CALLS = frozenset(
    {
        "displayPressed",
        "displaySensors",
        "displayDate",
        "displayWifi",
        "displayServices",
        "displayProgressBar",
        "displayRelay",
        "displayPageMain",
        "handleNetwork",
        "restartNetwork",
        "sendTempsMqtt",
        "sendMetricsMqtt",
        "sendAlarmsMqtt",
        "sendStatesMqtt",
        "getWP",
        "getDS18B20",
        "configNeedsReload",
        "pref2config",
        "config2pref",
        "loadDefaultConfig",
        "initConfigData",
        "saveConfiguration",
        "setLightState",
        "setFilterState",
        "setPhState",
        "setSytemTime",
    }
)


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


def final_statement(source):
    statements = []
    depth = 0
    start = 0
    for index, char in enumerate(source):
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
        elif char == ";" and depth == 0:
            statement = source[start : index + 1]
            if statement.strip():
                offset = start + len(statement) - len(statement.lstrip())
                statements.append((statement.strip(), offset))
            start = index + 1

    trailing = source[start:]
    if trailing.strip():
        offset = start + len(trailing) - len(trailing.lstrip())
        statements.append((trailing.strip(), offset))
    return statements[-1] if statements else None


def call_pattern(names):
    alternatives = "|".join(re.escape(name) for name in names)
    return rf"\b(?:{alternatives})\s*\("


def validate_source(source):
    errors = []

    def require(condition, message):
        if not condition:
            errors.append(message)

    require(
        re.search(r"\bbool\s+configReady\s*=\s*false\s*;", source) is not None,
        "configReady must be a global initialized to false",
    )

    setup_bounds = function_bounds(source, "setup")
    loop_bounds = function_bounds(source, "loop")
    require(setup_bounds is not None, "setup() must exist")
    require(loop_bounds is not None, "loop() must exist")
    if setup_bounds is None or loop_bounds is None:
        return errors

    setup = source[slice(*setup_bounds)]
    assignment = re.search(r"\bconfigReady\s*=\s*initConfig\s*\(\s*\)\s*;", setup)
    init_calls = list(re.finditer(r"\binitConfig\s*\(\s*\)", setup))
    pump_init = re.search(
        r"\bpumpInit\s*\(\s*config\s*,\s*filterPin\s*,\s*chPin\s*,\s*phPin\s*\)\s*;",
        setup,
    )
    light_init = re.search(r"\blightInit\s*\(\s*lightPin\s*\)\s*;", setup)
    setup_guard = re.search(r"if\s*\(\s*!\s*configReady\s*\)", setup)

    require(
        assignment is not None and len(init_calls) == 1,
        "setup() must capture the initConfig() result in configReady",
    )
    require(pump_init is not None, "setup() must initialize the pump outputs")
    require(light_init is not None, "setup() must initialize the light output")
    require(setup_guard is not None, "setup() must guard failed configuration initialization")

    if all((assignment, pump_init, light_init, setup_guard)):
        require(
            assignment.start() < pump_init.start() < light_init.start() < setup_guard.start(),
            "initConfig(), pumpInit() and lightInit() must precede the setup failure guard",
        )

    if setup_guard:
        guard_bounds = block_bounds(setup, setup_guard.end())
        require(guard_bounds is not None, "the setup configReady guard must be a block")
        if guard_bounds:
            guard_start, guard_end = guard_bounds
            guard = setup[guard_start:guard_end]
            fatal_message = "[Conf] fatal: preferences unavailable"
            fatal_position = guard.find(fatal_message)
            require(
                fatal_position >= 0,
                "setup() must report fatal preferences unavailability",
            )
            setup_return = final_statement(guard)
            require(
                setup_return is not None and setup_return[0] == "return;",
                "setup configReady guard final statement must be an unconditional return;",
            )
            if fatal_position >= 0 and setup_return is not None:
                require(
                    fatal_position < setup_return[1],
                    "setup configReady fatal message must precede the final return",
                )

            setup_work = {
                "display": r"\b(?:initDisplay|display2boot)\s*\(",
                "network": r"\b(?:setOtaPassword|restartNetwork|initSystemTime|sendTempsMqtt)\s*\(",
                "sensor": r"\b(?:initializeADS115|initializeDS18B20|getDS18B20)\s*\(",
                "preferences-configuration": r"\b(?:loadDefaultConfig|initConfigData|saveConfiguration|pref2config|config2pref)\s*\(",
            }
            for category, pattern in setup_work.items():
                for call in re.finditer(pattern, setup):
                    require(
                        call.start() >= guard_end,
                        f"setup() {category} work must follow the configReady failure guard",
                    )

    loop = source[slice(*loop_bounds)]
    loop_guard = re.search(r"if\s*\(\s*!\s*configReady\s*\)", loop)
    require(loop_guard is not None, "loop() must guard work while configReady is false")
    if loop_guard:
        require(
            not loop[: loop_guard.start()].strip(),
            "the configReady guard must be the first statement in loop()",
        )
        guard_bounds = block_bounds(loop, loop_guard.end())
        require(guard_bounds is not None, "the loop configReady guard must be a block")
        if guard_bounds:
            guard_start, guard_end = guard_bounds
            guard = loop[guard_start:guard_end]
            delay = re.search(r"\bdelay\s*\(\s*1000\s*\)\s*;", guard)
            loop_return = final_statement(guard)
            require(delay is not None, "the loop configReady guard must delay for 1000 ms")
            require(
                loop_return is not None and loop_return[0] == "return;",
                "loop configReady guard final statement must be an unconditional return;",
            )
            if delay and loop_return is not None:
                require(
                    delay.start() < loop_return[1],
                    "the loop configReady guard must delay before the final return",
                )

            for category, names in LOOP_WORK_INVENTORY.items():
                for call in re.finditer(call_pattern(names), loop):
                    require(
                        call.start() >= guard_end,
                        f"loop() {category} work must follow the configReady guard",
                    )

    return errors


def mutation_errors(source):
    errors = []

    def require(condition, message):
        if not condition:
            errors.append(message)

    def require_rejected(mutated, description, expected_error):
        require(mutated != source, f"{description} mutation could not be constructed")
        if mutated != source:
            require(
                any(expected_error in error for error in validate_source(mutated)),
                f"{description} mutation was not rejected with: {expected_error}",
            )

    conditional_setup = source.replace(
        '        Serial.println(F("[Conf] fatal: preferences unavailable"));\n'
        "        return;",
        '        Serial.println(F("[Conf] fatal: preferences unavailable"));\n'
        "        if (configReady) return;",
        1,
    )
    require_rejected(
        conditional_setup,
        "conditional setup return",
        "setup configReady guard final statement",
    )

    conditional_loop = source.replace(
        "        delay(1000);\n        return;",
        "        delay(1000);\n"
        "        if (configReady)\n"
        "        {\n"
        "            return;\n"
        "        }",
        1,
    )
    require_rejected(
        conditional_loop,
        "conditional loop return",
        "loop configReady guard final statement",
    )

    inventory_calls = {
        name for names in LOOP_WORK_INVENTORY.values() for name in names
    }
    require(
        inventory_calls == EXPECTED_LOOP_WORK_CALLS,
        "loop work inventory does not match the complete expected call set",
    )
    for call in sorted(EXPECTED_LOOP_WORK_CALLS):
        mutated = source.replace(
            "        delay(1000);\n        return;",
            f"        delay(1000);\n        {call}();\n        return;",
            1,
        )
        require_rejected(
            mutated,
            f"loop {call} work",
            "work must follow the configReady guard",
        )

    return errors


def main():
    root = Path(__file__).resolve().parents[2]
    source = (root / "src/main.cpp").read_text()
    errors = validate_source(source) + mutation_errors(source)
    if errors:
        for error in errors:
            print(f"FAIL: {error}", file=sys.stderr)
        return 1

    print("OK: config-ready guards, final returns, and work-inventory mutations passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
