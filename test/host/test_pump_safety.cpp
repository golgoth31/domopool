#include <cassert>
#include "PumpSafety.h"

int main() {
    assert(!pressureSafetyAllows(true, true, false, false));
    assert(!pressureSafetyAllows(true, false, true, false));
    assert(!pressureSafetyAllows(true, false, false, true));
    assert(pressureSafetyAllows(true, false, false, false));
    assert(pressureSafetyAllows(false, true, true, true));
}
