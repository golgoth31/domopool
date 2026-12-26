#pragma once

#include <Arduino.h>

#define DEVICE_DISCONNECTED_C -127
#define DEVICE_FAULT_OPEN_C -254
#define DEVICE_FAULT_SHORTGND_C -253
#define DEVICE_FAULT_SHORTVDD_C -252
#define DEVICE_POWER_ON_RESET_C -251
#define DEVICE_INSUFFICIENT_POWER_C -250

using DeviceAddress = uint8_t[8];

class DallasTemperature {
public:
    struct request_t {
        bool result;
        unsigned long timestamp;
        operator bool() { return result; }
    };

    float readings[3] = {DEVICE_DISCONNECTED_C, DEVICE_DISCONNECTED_C, DEVICE_DISCONNECTED_C};
    int readIndex = 0;

    void begin(uint8_t * = nullptr, uint8_t = 0) {}
    uint8_t getDeviceCount() { return 0; }
    bool getAddress(uint8_t *, uint8_t) { return false; }
    void setWaitForConversion(bool) {}
    void setResolution(uint8_t) {}
    request_t requestTemperatures() { return {true, 0}; }

    float getTempC(const uint8_t *, byte = 0)
    {
        float reading = readings[readIndex];
        readIndex++;
        return reading;
    }
};
