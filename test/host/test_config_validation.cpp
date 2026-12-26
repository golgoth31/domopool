#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include "ConfigValidation.h"

int main() {
    assert(nonzeroFactor(0, 10) == 10);
    assert(nonzeroFactor(100, 10) == 100);
    assert(nonzeroFactor(-1, 10) == 10);
    assert(nonzeroFactor(std::numeric_limits<int16_t>::min(), 10) == 10);
    assert(nonzeroFactor(255, 10) == 255);
    assert(nonzeroFactor(256, 10) == 10);
    assert(nonzeroFactor(257, 10) == 10);
    assert(nonzeroFactor(std::numeric_limits<int16_t>::max(), 10) == 10);
    assert(normalizeForceDuration(-1) == 0);
    assert(normalizeForceDuration(0) == 0);
    assert(normalizeForceDuration(INT16_MAX) == INT16_MAX);
    assert(normalizeForceDuration(static_cast<int32_t>(INT16_MAX) + 1) == INT16_MAX);
    assert(normalizeForceDuration(INT32_MAX) == INT16_MAX);
    assert(!validPressureLimits(200000, 200000));
    assert(validPressureLimits(200000, 2000000));

    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    assert(validTemperatureLimits(2, 30));
    assert(!validTemperatureLimits(30, 2));
    assert(!validTemperatureLimits(2, 2));
    assert(!validTemperatureLimits(nan, 30));
    assert(!validTemperatureLimits(2, nan));
    assert(!validTemperatureLimits(-infinity, 30));
    assert(!validTemperatureLimits(2, infinity));
    assert(!validTemperatureLimits(infinity, infinity));
}
