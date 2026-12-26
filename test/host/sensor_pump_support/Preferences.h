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
        doubleValues.clear();
        intValues.clear();
        floatValues.clear();
        stringValues.clear();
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

    double getDouble(const char *key, double defaultValue)
    {
        const auto found = doubleValues.find(key);
        return found == doubleValues.end() ? defaultValue : found->second;
    }
    void putDouble(const char *key, double value) { doubleValues[key] = value; }

    int32_t getInt(const char *key, int32_t defaultValue)
    {
        const auto found = intValues.find(key);
        return found == intValues.end() ? defaultValue : found->second;
    }
    void putInt(const char *key, int32_t value) { intValues[key] = value; }

    float getFloat(const char *key, float defaultValue)
    {
        const auto found = floatValues.find(key);
        return found == floatValues.end() ? defaultValue : found->second;
    }
    void putFloat(const char *key, float value) { floatValues[key] = value; }

    String getString(const char *key, String defaultValue)
    {
        const auto found = stringValues.find(key);
        return found == stringValues.end() ? defaultValue : String(found->second.c_str());
    }
    void putString(const char *key, String value) { stringValues[key] = value.c_str(); }

private:
    std::map<std::string, bool> boolValues;
    std::map<std::string, short> shortValues;
    std::map<std::string, uint8_t> ucharValues;
    std::map<std::string, uint32_t> uintValues;
    std::map<std::string, double> doubleValues;
    std::map<std::string, int32_t> intValues;
    std::map<std::string, float> floatValues;
    std::map<std::string, std::string> stringValues;
};
