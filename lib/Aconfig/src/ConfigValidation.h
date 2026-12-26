#pragma once
#include <cstdint>

inline uint8_t nonzeroFactor(uint8_t value, uint8_t fallback) {
    return value == 0 ? fallback : value;
}

inline bool validPressureLimits(uint32_t minimum, uint32_t maximum) {
    return minimum < maximum;
}
