#pragma once

#include <cstdint>

using BaseType_t = int;
using UBaseType_t = unsigned int;
using TickType_t = uint32_t;

constexpr BaseType_t pdFALSE = 0;
constexpr BaseType_t pdTRUE = 1;
constexpr BaseType_t pdFAIL = pdFALSE;
constexpr BaseType_t pdPASS = pdTRUE;
constexpr BaseType_t errQUEUE_FULL = pdFALSE;
constexpr BaseType_t errQUEUE_EMPTY = pdFALSE;
constexpr TickType_t portMAX_DELAY = UINT32_MAX;
