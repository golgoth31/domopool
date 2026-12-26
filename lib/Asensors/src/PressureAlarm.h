#pragma once
#include <cstdint>

inline int64_t pressureDelta(uint32_t voltage, uint32_t threshold) {
    return (static_cast<int64_t>(voltage) - static_cast<int64_t>(threshold)) * 4;
}

inline uint32_t pressureMetric(int64_t wp) {
    if (wp <= 0) {
        return 0;
    }
    return wp >= static_cast<int64_t>(UINT32_MAX) ? UINT32_MAX
                                                  : static_cast<uint32_t>(wp);
}

inline bool highPressure(int64_t wp, uint32_t maximum) {
    return wp >= static_cast<int64_t>(maximum);
}

// Low pressure is only meaningful while the filter pump runs. This restarts the
// debounce counter; it must never clear an alarm that has already tripped.
inline bool lowPressureNotSuspected(bool filterOn, int64_t wp, uint32_t minimum) {
    return !filterOn || wp > static_cast<int64_t>(minimum);
}
