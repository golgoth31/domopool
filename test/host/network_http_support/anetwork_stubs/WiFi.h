#pragma once
#include <Arduino.h>
#include <AsyncTCP.h>

#define WL_CONNECTED 3

class WiFiClassStub {
public:
  void begin(const char *, const char *) {}
  int waitForConnectResult() { return WL_CONNECTED; }
  bool isConnected() const { return true; }
  void disconnect() {}
  IPAddress localIP() const { return IPAddress(); }
  IPAddress gatewayIP() const { return IPAddress(); }
  IPAddress dnsIP() const { return IPAddress(); }
  IPAddress subnetMask() const { return IPAddress(); }
};

extern WiFiClassStub WiFi;
