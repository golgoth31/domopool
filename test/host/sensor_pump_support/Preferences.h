#pragma once

#include <stdint.h>

#include <map>
#include <string>

class Preferences {
public:
    bool begin(const char *, bool = false) { return true; }
    void clear() { ucharValues.clear(); }
    uint8_t getUChar(const char *key, uint8_t defaultValue)
    {
        const auto found = ucharValues.find(key);
        return found == ucharValues.end() ? defaultValue : found->second;
    }
    void putUChar(const char *key, uint8_t value) { ucharValues[key] = value; }
    short getShort(const char *, short defaultValue) { return defaultValue; }
    void putShort(const char *, short) {}
    float getFloat(const char *, float defaultValue) { return defaultValue; }
    void putFloat(const char *, float) {}
    uint32_t getUInt(const char *, uint32_t defaultValue) { return defaultValue; }
    void putUInt(const char *, uint32_t) {}

private:
    std::map<std::string, uint8_t> ucharValues;
};
