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


def main():
    root = Path(__file__).resolve().parents[2]
    source = (root / "src/main.cpp").read_text()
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
        for error in errors:
            print(f"FAIL: {error}", file=sys.stderr)
        return 1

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
            require(
                "[Conf] fatal: preferences unavailable" in guard,
                "setup() must report fatal preferences unavailability",
            )
            require(
                re.search(r"\breturn\s*;", guard) is not None,
                "the setup configReady guard must return on failure",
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
            return_statement = re.search(r"\breturn\s*;", guard)
            require(delay is not None, "the loop configReady guard must delay for 1000 ms")
            require(return_statement is not None, "the loop configReady guard must return")
            if delay and return_statement:
                require(
                    delay.start() < return_statement.start(),
                    "the loop configReady guard must delay before returning",
                )

            loop_work = {
                "network": r"\b(?:handleNetwork|restartNetwork|sendTempsMqtt|sendMetricsMqtt|sendAlarmsMqtt|sendStatesMqtt)\s*\(",
                "sensor": r"\b(?:getWP|getDS18B20)\s*\(",
                "preferences-configuration": r"\b(?:configNeedsReload|pref2config|config2pref|loadDefaultConfig|initConfigData|saveConfiguration)\s*\(",
                "relay": r"\b(?:setLightState|setFilterState|setPhState)\s*\(",
            }
            for category, pattern in loop_work.items():
                for call in re.finditer(pattern, loop):
                    require(
                        call.start() >= guard_end,
                        f"loop() {category} work must follow the configReady guard",
                    )

    if errors:
        for error in errors:
            print(f"FAIL: {error}", file=sys.stderr)
        return 1

    print("OK: config-ready setup and loop guards passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
