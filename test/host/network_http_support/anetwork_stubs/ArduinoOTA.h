#pragma once
#include <Arduino.h>

enum { U_FLASH = 0 };
enum ota_error_t {
  OTA_AUTH_ERROR = 0,
  OTA_BEGIN_ERROR = 1,
  OTA_CONNECT_ERROR = 2,
  OTA_RECEIVE_ERROR = 3,
  OTA_END_ERROR = 4
};

class ArduinoOTAStub {
public:
  template <typename F> ArduinoOTAStub &onStart(F) { return *this; }
  template <typename F> ArduinoOTAStub &onEnd(F) { return *this; }
  template <typename F> ArduinoOTAStub &onProgress(F) { return *this; }
  template <typename F> ArduinoOTAStub &onError(F) { return *this; }
  void setHostname(const char *) {}
  void setPassword(const char *) {}
  void setMdnsEnabled(bool) {}
  int getCommand() const { return U_FLASH; }
  void begin() {}
  void end() {}
  void handle() {}
};

extern ArduinoOTAStub ArduinoOTA;
