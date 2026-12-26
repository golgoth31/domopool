#pragma once
#include <Arduino.h>

#include <string>

class WiFiClient {};

class PubSubClient {
public:
  explicit PubSubClient(WiFiClient &) {}

  bool isConnected = false;
  bool publishResult = true;
  bool connectResult = true;
  int setServerCalls = 0;
  int publishCalls = 0;
  int connectCalls = 0;
  int loopCalls = 0;
  int disconnectCalls = 0;
  uint16_t serverPort = 0;
  std::string server;
  std::string lastTopic;
  std::string lastPayload;

  void reset() {
    isConnected = false;
    publishResult = true;
    connectResult = true;
    setServerCalls = 0;
    publishCalls = 0;
    connectCalls = 0;
    loopCalls = 0;
    disconnectCalls = 0;
    serverPort = 0;
    server.clear();
    lastTopic.clear();
    lastPayload.clear();
  }

  void setServer(const char *value, uint16_t port) {
    ++setServerCalls;
    server = value;
    serverPort = port;
  }
  void setCallback(void (*)(char *, uint8_t *, unsigned int)) {}
  bool publish(const char *topic, const char *payload) {
    ++publishCalls;
    lastTopic = topic;
    lastPayload = payload;
    return publishResult;
  }
  bool connect(const char *) {
    ++connectCalls;
    isConnected = connectResult;
    return connectResult;
  }
  void loop() { ++loopCalls; }
  bool connected() const { return isConnected; }
  void disconnect() {
    ++disconnectCalls;
    isConnected = false;
  }
  int state() const { return 0; }
};
