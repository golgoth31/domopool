#pragma once

#include <Arduino.h>

#include <map>
#include <string>

class Preferences {
public:
    // Simulates a full or failing NVS partition.
    bool failWrites = false;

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
    size_t putBool(const char *key, bool value)
    {
        if (failWrites) return 0;
        boolValues[key] = value;
        return sizeof(value);
    }

    short getShort(const char *key, short defaultValue)
    {
        const auto found = shortValues.find(key);
        return found == shortValues.end() ? defaultValue : found->second;
    }
    size_t putShort(const char *key, short value)
    {
        if (failWrites) return 0;
        shortValues[key] = value;
        return sizeof(value);
    }

    uint8_t getUChar(const char *key, uint8_t defaultValue)
    {
        const auto found = ucharValues.find(key);
        return found == ucharValues.end() ? defaultValue : found->second;
    }
    size_t putUChar(const char *key, uint8_t value)
    {
        if (failWrites) return 0;
        ucharValues[key] = value;
        return sizeof(value);
    }

    uint32_t getUInt(const char *key, uint32_t defaultValue)
    {
        const auto found = uintValues.find(key);
        return found == uintValues.end() ? defaultValue : found->second;
    }
    size_t putUInt(const char *key, uint32_t value)
    {
        if (failWrites) return 0;
        uintValues[key] = value;
        return sizeof(value);
    }

    double getDouble(const char *key, double defaultValue)
    {
        const auto found = doubleValues.find(key);
        return found == doubleValues.end() ? defaultValue : found->second;
    }
    size_t putDouble(const char *key, double value)
    {
        if (failWrites) return 0;
        doubleValues[key] = value;
        return sizeof(value);
    }

    int32_t getInt(const char *key, int32_t defaultValue)
    {
        const auto found = intValues.find(key);
        return found == intValues.end() ? defaultValue : found->second;
    }
    size_t putInt(const char *key, int32_t value)
    {
        if (failWrites) return 0;
        intValues[key] = value;
        return sizeof(value);
    }

    float getFloat(const char *key, float defaultValue)
    {
        const auto found = floatValues.find(key);
        return found == floatValues.end() ? defaultValue : found->second;
    }
    size_t putFloat(const char *key, float value)
    {
        if (failWrites) return 0;
        floatValues[key] = value;
        return sizeof(value);
    }

    String getString(const char *key, String defaultValue)
    {
        const auto found = stringValues.find(key);
        return found == stringValues.end() ? defaultValue : String(found->second.c_str());
    }
    size_t putString(const char *key, String value)
    {
        if (failWrites) return 0;
        stringValues[key] = value.c_str();
        return stringValues[key].size();
    }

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
