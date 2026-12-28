#pragma once

#include <cmath>

#include "ConfigValidation.h"

// DS18B20's plausible measurement interval is [-55, 125) C. The existing 85 C
// power-on reset value and every library error sentinel remain invalid.
inline bool isInvalidTemp(float temp) {
    return !std::isfinite(temp) || temp < MIN_CONFIG_TEMPERATURE_C ||
           temp >= MAX_CONFIG_TEMPERATURE_C || temp == 85.0f;
}
