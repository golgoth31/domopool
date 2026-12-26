#include <cassert>
#include "PressureAlarm.h"

int main() {
    assert(highPressure(2000000, 2000000));
    assert(!highPressure(1999999, 2000000));
    assert(clearLowPressure(false, 0, 200000));
    assert(clearLowPressure(true, 200001, 200000));
    assert(!clearLowPressure(true, 200000, 200000));
}
