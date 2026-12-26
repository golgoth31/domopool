#pragma once
#include <cstdint>

inline bool highPressure(int32_t wp, uint32_t maximum) {
    return wp >= static_cast<int32_t>(maximum);
}

inline bool clearLowPressure(bool filterOn, int32_t wp, uint32_t minimum) {
    return !filterOn || wp > static_cast<int32_t>(minimum);
}
