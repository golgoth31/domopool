#include <cassert>
#include <cstdint>
#include "MonotonicTime.h"

int main() {
    assert(elapsedMilliseconds(100, 90) == 10);
    assert(elapsedMilliseconds(5, UINT32_MAX - 4) == 10);
}
