#include <cassert>
#include "MqttPublication.h"

int main() {
    assert(jsonFitsBuffer(10, 32));
    assert(!jsonFitsBuffer(0, 32));
    assert(!jsonFitsBuffer(32, 32));
}
