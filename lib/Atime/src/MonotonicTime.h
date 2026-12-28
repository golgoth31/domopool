#pragma once
#include <cstdint>

inline uint32_t elapsedMilliseconds(uint32_t now, uint32_t start) {
    return now - start;
}
