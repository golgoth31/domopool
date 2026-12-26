#pragma once

#include <Arduino.h>

#include <vector>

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

    DallasTemperature() = default;
    template <typename Bus>
    explicit DallasTemperature(Bus *) {}

    // By default readings are consumed in call order. With readByAddress, they
    // belong to deviceAddresses[] and an unknown address reads as disconnected.
    bool readByAddress = false;
    // When set, a conversion requested right after a failed read repairs it.
    bool recoverOnRetry = false;
    float recoveredReading = 0;
    int requests = 0;
    std::vector<float> retried;
    int begins = 0;
    float readings[3] = {DEVICE_DISCONNECTED_C, DEVICE_DISCONNECTED_C, DEVICE_DISCONNECTED_C};
    int readIndex = 0;
    uint8_t deviceCount = 0;
    DeviceAddress deviceAddresses[3] = {};

    void begin(uint8_t * = nullptr, uint8_t = 0) { ++begins; }
    uint8_t getDeviceCount() { return deviceCount; }
    bool getAddress(uint8_t *address, uint8_t index)
    {
        if (index >= deviceCount)
        {
            return false;
        }
        memcpy(address, deviceAddresses[index], 8);
        return true;
    }
    void setWaitForConversion(bool) {}
    void setResolution(uint8_t) {}
    request_t requestTemperatures()
    {
        ++requests;
        // A second conversion only re-reads the failed probes, in the same order.
        retried.clear();
        for (int i = 0; !readByAddress && i < readIndex; ++i)
        {
            if (readings[i] == DEVICE_DISCONNECTED_C)
            {
                retried.push_back(recoverOnRetry ? recoveredReading : readings[i]);
            }
        }
        return {true, 0};
    }

    float getTempC(const uint8_t *address, byte = 0)
    {
        if (readByAddress)
        {
            for (uint8_t i = 0; i < deviceCount; ++i)
            {
                if (memcmp(address, deviceAddresses[i], 8) == 0)
                {
                    return readings[i];
                }
            }
            return DEVICE_DISCONNECTED_C;
        }
        if (!retried.empty())
        {
            const float again = retried.front();
            retried.erase(retried.begin());
            return again;
        }
        float reading = readings[readIndex];
        readIndex++;
        return reading;
    }
};
