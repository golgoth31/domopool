#pragma once
#include <Arduino.h>

class WiFiClient {};

class PubSubClient {
public:
  explicit PubSubClient(WiFiClient &) {}
  void setServer(const char *, uint16_t) {}
  void setCallback(void (*)(char *, uint8_t *, unsigned int)) {}
  bool publish(const char *, const char *) { return true; }
  bool connect(const char *) { return true; }
  void loop() {}
  bool connected() const { return false; }
  void disconnect() {}
  int state() const { return 0; }
};
