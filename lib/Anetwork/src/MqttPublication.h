#pragma once
#include <cstddef>

inline bool jsonFitsBuffer(size_t written, size_t capacity) {
    return written > 0 && written < capacity;
}
