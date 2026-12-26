#include <cassert>
#include "ConfigValidation.h"

int main() {
    assert(nonzeroFactor(0, 10) == 10);
    assert(nonzeroFactor(100, 10) == 100);
    assert(!validPressureLimits(200000, 200000));
    assert(validPressureLimits(200000, 2000000));
}
