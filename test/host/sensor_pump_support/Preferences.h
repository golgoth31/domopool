#pragma once

#include <stdint.h>

class Preferences {
public:
    bool begin(const char *, bool = false) { return true; }
    void clear() {}
    uint8_t getUChar(const char *, uint8_t defaultValue) { return defaultValue; }
    void putUChar(const char *, uint8_t) {}
    short getShort(const char *, short defaultValue) { return defaultValue; }
    void putShort(const char *, short) {}
    float getFloat(const char *, float defaultValue) { return defaultValue; }
    void putFloat(const char *, float) {}
    uint32_t getUInt(const char *, uint32_t defaultValue) { return defaultValue; }
    void putUInt(const char *, uint32_t) {}
};
