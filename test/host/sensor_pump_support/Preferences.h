#pragma once

#include <Arduino.h>

#include <map>
#include <string>

class Preferences {
public:
    bool begin(const char *, bool = false) { return true; }
    void clear()
    {
        boolValues.clear();
        shortValues.clear();
        ucharValues.clear();
        uintValues.clear();
    }
    size_t freeEntries() { return 0; }

    bool getBool(const char *key, bool defaultValue)
    {
        const auto found = boolValues.find(key);
        return found == boolValues.end() ? defaultValue : found->second;
    }
    void putBool(const char *key, bool value) { boolValues[key] = value; }

    short getShort(const char *key, short defaultValue)
    {
        const auto found = shortValues.find(key);
        return found == shortValues.end() ? defaultValue : found->second;
    }
    void putShort(const char *key, short value) { shortValues[key] = value; }

    uint8_t getUChar(const char *key, uint8_t defaultValue)
    {
        const auto found = ucharValues.find(key);
        return found == ucharValues.end() ? defaultValue : found->second;
    }
    void putUChar(const char *key, uint8_t value) { ucharValues[key] = value; }

    uint32_t getUInt(const char *key, uint32_t defaultValue)
    {
        const auto found = uintValues.find(key);
        return found == uintValues.end() ? defaultValue : found->second;
    }
    void putUInt(const char *key, uint32_t value) { uintValues[key] = value; }

    double getDouble(const char *, double defaultValue) { return defaultValue; }
    void putDouble(const char *, double) {}
    int32_t getInt(const char *, int32_t defaultValue) { return defaultValue; }
    void putInt(const char *, int32_t) {}
    float getFloat(const char *, float defaultValue) { return defaultValue; }
    void putFloat(const char *, float) {}
    String getString(const char *, String defaultValue) { return defaultValue; }
    void putString(const char *, String) {}

private:
    std::map<std::string, bool> boolValues;
    std::map<std::string, short> shortValues;
    std::map<std::string, uint8_t> ucharValues;
    std::map<std::string, uint32_t> uintValues;
};
