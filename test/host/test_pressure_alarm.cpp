#include <cassert>
#include <cstdint>
#include "PressureAlarm.h"

int main() {
    assert(highPressure(2000000, 2000000));
    assert(!highPressure(1999999, 2000000));
    // Suspicion only: the latch itself is covered by test_main_loop.cpp.
    assert(lowPressureNotSuspected(false, 0, 200000));
    assert(lowPressureNotSuspected(true, 200001, 200000));
    assert(!lowPressureNotSuspected(true, 200000, 200000));

    // Pressure limits are uint32 in domopool-proto and must not be narrowed to
    // signed 32-bit values during alarm comparisons.
    volatile int64_t belowWideLimit = INT64_C(2000000000);
    volatile int64_t atWideLimit = INT64_C(3000000000);
    volatile uint32_t wideMaximum = UINT32_C(3000000000);
    volatile uint32_t wideMinimum = UINT32_C(2500000000);
    assert(!highPressure(belowWideLimit, wideMaximum));
    assert(highPressure(atWideLimit, wideMaximum));
    assert(lowPressureNotSuspected(true, atWideLimit, wideMinimum));
    assert(!lowPressureNotSuspected(true, belowWideLimit, wideMinimum));
}
