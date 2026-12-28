#pragma once
#include <Arduino.h>

// Shadows the framework's ESPmDNS library. ArduinoOTA references MDNS even when
// mDNS is disabled at runtime, which links the whole mDNS stack (about 37 KB of
// flash). The device is reached by IP address, so these calls do nothing.
// Delete this library and call ArduinoOTA.setMdnsEnabled(true) to restore mDNS.
class MDNSResponder
{
public:
    bool begin(const String &) { return false; }
    void end() {}
    void enableArduino(uint16_t = 3232, bool = false) {}
    void disableArduino() {}
};

inline MDNSResponder MDNS;
