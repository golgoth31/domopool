#include <cstdio>
#include <cstring>
#include <string>

#include "Anetwork.h"
#include "Aconfig.h"

extern PubSubClient mqttClient;

bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;

namespace {

int failures = 0;

void expect(bool condition, const std::string &message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message.c_str());
    ++failures;
  }
}

using Sender = void (*)(domopool_Config &);
using Alarm = bool domopool_MqttAlarms::*;

struct SenderCase {
  const char *label;
  Sender sender;
  Alarm alarm;
};

const SenderCase SENDERS[] = {
    {"metrics", sendMetricsMqtt, &domopool_MqttAlarms::metrics},
    {"states", sendStatesMqtt, &domopool_MqttAlarms::states},
    {"alarms", sendAlarmsMqtt, &domopool_MqttAlarms::alarms},
    {"temps", sendTempsMqtt, &domopool_MqttAlarms::temps},
};

bool alarmValue(const domopool_Config &config, Alarm alarm) {
  return config.alarms.mqtt.*alarm;
}

void resetFixture() {
  mqttClient.reset();
  hostSerializeJsonWritten = 2;
  hostSerializeJsonPayload = "{}";
  hostMillis += 60000;
}

domopool_Config enabledConfig() {
  domopool_Config config{};
  config.network.mqtt.enabled = true;
  return config;
}

void testDisabledSendersDoNotPublish(const SenderCase &testCase) {
  resetFixture();
  domopool_Config config = enabledConfig();
  config.network.mqtt.enabled = false;
  mqttClient.isConnected = true;

  testCase.sender(config);

  expect(mqttClient.publishCalls == 0,
         std::string(testCase.label) + ": disabled MQTT does not publish");
  expect(!alarmValue(config, testCase.alarm),
         std::string(testCase.label) + ": disabled MQTT returns without setting an alarm");
}

void testDisconnectedEntryThenRecovery(const SenderCase &testCase) {
  resetFixture();
  domopool_Config config = enabledConfig();
  mqttClient.isConnected = false;

  testCase.sender(config);

  expect(alarmValue(config, testCase.alarm),
         std::string(testCase.label) + ": disconnected entry sets the sender alarm");
  expect(mqttClient.publishCalls == 0,
         std::string(testCase.label) + ": disconnected entry does not publish");

  mqttClient.isConnected = true;
  hostMillis += 60000;
  testCase.sender(config);

  expect(!alarmValue(config, testCase.alarm),
         std::string(testCase.label) + ": successful recovery clears the disconnected alarm");
  expect(mqttClient.publishCalls == 1,
         std::string(testCase.label) + ": disconnected recovery publishes once");
}

void testPublishFailureThenRecovery(const SenderCase &testCase) {
  resetFixture();
  domopool_Config config = enabledConfig();
  mqttClient.isConnected = true;
  mqttClient.publishResult = false;

  testCase.sender(config);

  expect(alarmValue(config, testCase.alarm),
         std::string(testCase.label) + ": publish failure sets the sender alarm");
  expect(mqttClient.publishCalls == 1,
         std::string(testCase.label) + ": publish failure reaches the fake client once");

  mqttClient.publishResult = true;
  hostMillis += 60000;
  testCase.sender(config);

  expect(!alarmValue(config, testCase.alarm),
         std::string(testCase.label) + ": successful retry clears the publish-failure alarm");
  expect(mqttClient.publishCalls == 2,
         std::string(testCase.label) + ": successful retry publishes");
}

void testTruncationThenRecovery(const SenderCase &testCase) {
  resetFixture();
  domopool_Config config = enabledConfig();
  mqttClient.isConnected = true;
  hostSerializeJsonWritten = 4096;

  testCase.sender(config);

  expect(alarmValue(config, testCase.alarm),
         std::string(testCase.label) + ": truncation sets the sender alarm");
  expect(mqttClient.publishCalls == 0,
         std::string(testCase.label) + ": truncation is not published");

  hostSerializeJsonWritten = 2;
  hostMillis += 60000;
  testCase.sender(config);

  expect(!alarmValue(config, testCase.alarm),
         std::string(testCase.label) + ": valid serialization clears the truncation alarm");
  expect(mqttClient.publishCalls == 1,
         std::string(testCase.label) + ": valid recovery serialization publishes once");
}

void testServerChangeRuntime() {
  resetFixture();
  domopool_Config config = enabledConfig();
  std::strcpy(config.network.mqtt.server, "mqtt-one");
  mqttClient.isConnected = true;
  mqttClient.connectResult = false;

  handleNetwork(config);

  expect(mqttClient.setServerCalls == 1 && mqttClient.server == "mqtt-one" &&
             mqttClient.serverPort == 1883,
         "server change applies the new host and port");
  expect(mqttClient.disconnectCalls == 1,
         "server change disconnects the old connection");
  expect(mqttClient.connectCalls == 1 && !mqttClient.isConnected &&
             !config.states.mqtt_connected,
         "failed reconnect after a server change leaves MQTT disconnected");

  hostMillis += 1000;
  handleNetwork(config);
  expect(mqttClient.setServerCalls == 1 && mqttClient.connectCalls == 1,
         "unchanged server respects the reconnect interval");

  std::strcpy(config.network.mqtt.server, "mqtt-two");
  mqttClient.isConnected = true;
  mqttClient.connectResult = true;
  hostMillis += 5000;
  handleNetwork(config);

  expect(mqttClient.setServerCalls == 2 && mqttClient.server == "mqtt-two",
         "a second server change is applied at runtime");
  expect(mqttClient.disconnectCalls == 2 && mqttClient.connectCalls == 2 &&
             mqttClient.isConnected && config.states.mqtt_connected,
         "successful reconnect after a server change updates connection state");

  hostMillis += 1000;
  handleNetwork(config);
  expect(mqttClient.loopCalls == 1 && mqttClient.setServerCalls == 2 &&
             mqttClient.connectCalls == 2,
         "an unchanged connected server services the MQTT loop without reconnecting");

  config.network.mqtt.enabled = false;
  hostMillis += 1000;
  handleNetwork(config);
  expect(mqttClient.disconnectCalls == 3 && !mqttClient.isConnected &&
             !config.states.mqtt_connected,
         "disabling MQTT disconnects the runtime client");
}

} // namespace

int main() {
  for (const SenderCase &testCase : SENDERS) {
    testDisabledSendersDoNotPublish(testCase);
    testDisconnectedEntryThenRecovery(testCase);
    testPublishFailureThenRecovery(testCase);
    testTruncationThenRecovery(testCase);
  }
  testServerChangeRuntime();

  if (failures != 0) {
    std::fprintf(stderr, "MQTT runtime tests: %d failure(s)\n", failures);
    return 1;
  }

  std::puts("MQTT runtime tests passed");
  return 0;
}
