#pragma once

#include <Arduino.h>

class ADS1115 {
public:
    ADS1115() = default;
    explicit ADS1115(uint8_t) {}

    bool connected = true;
    bool ready = true;
    bool started = true;
    float voltage = 0;

    bool isConnected() { return connected; }
    void setGain(uint32_t) {}
    void setDataRate(uint32_t) {}
    void setMode(uint32_t) {}
    bool begin() { return started; }
    void requestADC(uint32_t) {}
    bool isReady() { return ready; }
    int16_t getValue() { return 0; }
    float toVoltage(int16_t) { return voltage; }
};
