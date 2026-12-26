#pragma once
#include <Arduino.h>
#include <functional>
#include <string>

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
  int beginCalls = 0;
  int setHostnameCalls = 0;
  int setPasswordCalls = 0;
  std::string password;
  std::function<void()> startCallback;
  std::function<void()> endCallback;
  std::function<void(unsigned int, unsigned int)> progressCallback;
  std::function<void(ota_error_t)> errorCallback;

  template <typename F> ArduinoOTAStub &onStart(F callback) {
    startCallback = callback;
    return *this;
  }
  template <typename F> ArduinoOTAStub &onEnd(F callback) {
    endCallback = callback;
    return *this;
  }
  template <typename F> ArduinoOTAStub &onProgress(F callback) {
    progressCallback = callback;
    return *this;
  }
  template <typename F> ArduinoOTAStub &onError(F callback) {
    errorCallback = callback;
    return *this;
  }
  void setHostname(const char *) { ++setHostnameCalls; }
  void setPassword(const char *value) {
    ++setPasswordCalls;
    password = value;
  }
  void setMdnsEnabled(bool) {}
  int getCommand() const { return U_FLASH; }
  void begin() { ++beginCalls; }
  void end() {}
  void handle() {}
};

extern ArduinoOTAStub ArduinoOTA;
