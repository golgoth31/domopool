#pragma once
#include <cmath>
#include <cstdint>

inline uint8_t nonzeroFactor(int32_t value, uint8_t fallback) {
    return value <= 0 || value > UINT8_MAX ? fallback : static_cast<uint8_t>(value);
}

inline int16_t normalizeForceDuration(int32_t value) {
    if (value <= 0) {
        return 0;
    }
    if (value > INT16_MAX) {
        return INT16_MAX;
    }
    return static_cast<int16_t>(value);
}

inline bool validPressureLimits(uint32_t minimum, uint32_t maximum) {
    return minimum < maximum;
}

inline bool validTemperatureLimits(float minimum, float maximum) {
    return std::isfinite(minimum) && std::isfinite(maximum) && minimum < maximum;
}
