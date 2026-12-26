#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

struct ProtobufBodyBuffer {
    size_t expected;
    size_t received;
    uint8_t data[512];

    bool append(size_t index, const uint8_t *chunk, size_t len) {
        if (expected == 0 || expected > sizeof(data) || index != received ||
            index > expected || len > expected - index) {
            return false;
        }
        if (len > 0) {
            std::memcpy(data + index, chunk, len);
        }
        received = index + len;
        return true;
    }

    bool complete() const {
        return expected > 0 && received == expected;
    }
};
