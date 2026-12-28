#include <cassert>
#include <type_traits>
#include "ProtobufBodyBuffer.h"

static_assert(std::is_trivial<ProtobufBodyBuffer>::value,
              "ProtobufBodyBuffer must remain compatible with calloc/free");

int main() {
    ProtobufBodyBuffer body = {};
    body.expected = 4;
    const uint8_t first[] = {1, 2};
    const uint8_t second[] = {3, 4};
    assert(body.append(0, first, 2));
    assert(!body.complete());
    assert(!body.append(1, second, 2));
    assert(body.append(2, second, 2));
    assert(body.complete());
    assert(body.data[0] == 1 && body.data[1] == 2);
    assert(body.data[2] == 3 && body.data[3] == 4);
    assert(!body.append(4, second, 1));
    assert(body.received == 4);

    ProtobufBodyBuffer empty = {};
    assert(!empty.complete());
    assert(!empty.append(0, first, 2));
    assert(empty.received == 0);

    ProtobufBodyBuffer oversized = {};
    oversized.expected = 513;
    assert(!oversized.append(0, first, 2));
    assert(oversized.received == 0);

    ProtobufBodyBuffer bounded = {};
    bounded.expected = 4;
    assert(bounded.append(0, first, 2));
    assert(!bounded.append(2, second, 3));
    assert(bounded.received == 2);
    assert(!bounded.complete());
    assert(bounded.append(2, second, 2));
    assert(bounded.complete());

    ProtobufBodyBuffer invalidIndex = {};
    invalidIndex.expected = 4;
    invalidIndex.received = 5;
    assert(!invalidIndex.append(5, second, 1));
    assert(invalidIndex.received == 5);

    ProtobufBodyBuffer emptyChunk = {};
    emptyChunk.expected = 1;
    assert(emptyChunk.append(0, first, 0));
    assert(emptyChunk.received == 0);
    assert(!emptyChunk.complete());
    assert(emptyChunk.append(0, first, 1));
    assert(emptyChunk.complete());

    ProtobufBodyBuffer maximum = {};
    maximum.expected = sizeof(maximum.data);
    uint8_t maximumChunk[sizeof(maximum.data)] = {};
    assert(maximum.append(0, maximumChunk, sizeof(maximumChunk)));
    assert(maximum.complete());
}
