#pragma once

#include <cmath>

// DS18B20's plausible measurement interval is [-55, 125) C. The existing 85 C
// power-on reset value and every library error sentinel remain invalid.
inline bool isInvalidTemp(float temp) {
    return !std::isfinite(temp) || temp < -55.0f || temp >= 125.0f || temp == 85.0f;
}
