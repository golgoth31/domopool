#include <ESPAsyncWebServer.h>
#include <pb_encode.h>

#include <ArduinoOTA.h>
#include <SPIFFS.h>
#include <WiFi.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "Anetwork.h"
#include "Aconfig.h"
#include "Asensors.h"

WiFiClassStub WiFi;
ArduinoOTAStub ArduinoOTA;
SPIFFSClass SPIFFS;

int hostSpiiffsOpenCalls = 0;
int hostSpiiffsRenameCalls = 0;
int hostSpiiffsRemoveCalls = 0;
bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;
int hostSaveConfigurationCalls = 0;
int hostStartRelayCalls = 0;
int hostStopRelayCalls = 0;
int hostSetPumpTimeCalls = 0;
int hostUnsetRelayAutoCalls = 0;
int hostStartMqttCalls = 0;
int hostStopMqttCalls = 0;
int hostSetMqttCalls = 0;
int hostResetConfigCalls = 0;
int hostRebootCalls = 0;
int hostSetWPCalls = 0;
int hostEnableWPCalls = 0;
int hostDisableWPCalls = 0;
int hostSetADCCalls = 0;
int hostSetLimitsCalls = 0;
int hostResetSensorsTempAddrCalls = 0;
size_t hostSerializeJsonWritten = 2;
const char *hostSerializeJsonPayload = "{}";

namespace {

std::vector<std::string> sideEffects;

std::string alarmState(const domopool_Config &config)
{
  return std::to_string(config.alarms.mqtt.metrics) + ":" +
         std::to_string(config.alarms.has_ads1115) + ":" +
         std::to_string(config.alarms.has_mqtt);
}

std::string startEffect(int8_t relay, uint32_t duration)
{
  return "start:" + std::to_string(static_cast<int>(relay)) + ":" +
         std::to_string(duration);
}

std::string stopEffect(int8_t relay)
{
  return "stop:" + std::to_string(static_cast<int>(relay));
}

} // namespace

void saveConfiguration(domopool_Config &config)
{
  ++hostSaveConfigurationCalls;
  sideEffects.push_back("save:" + alarmState(config));
}

bool stopRelay(const int8_t relay)
{
  ++hostStopRelayCalls;
  sideEffects.push_back(stopEffect(relay));
  return true;
}

bool startRelay(const int8_t relay, uint32_t duration)
{
  ++hostStartRelayCalls;
  sideEffects.push_back(startEffect(relay, duration));
  return true;
}

void setPumpTime(const int8_t) { ++hostSetPumpTimeCalls; }

void unsetRelayAuto()
{
  ++hostUnsetRelayAutoCalls;
  sideEffects.push_back("autoDisable");
}

void startMqtt() { ++hostStartMqttCalls; }
void stopMqtt() { ++hostStopMqttCalls; }
void setMqtt(String) { ++hostSetMqttCalls; }

void resetConfig()
{
  ++hostResetConfigCalls;
  sideEffects.push_back("resetConfig");
}

void reboot()
{
  ++hostRebootCalls;
  sideEffects.push_back("reboot");
}

void setWP(domopool_AnalogSensor &) { ++hostSetWPCalls; }
void enableWP() { ++hostEnableWPCalls; }
void disableWP() { ++hostDisableWPCalls; }
void setADC(domopool_Sensors &) { ++hostSetADCCalls; }
void setLimits(domopool_Limits &) { ++hostSetLimitsCalls; }
void alarms2doc(domopool_Config &, JsonDocument &) {}
void metrics2doc(domopool_Config &, JsonDocument &) {}
void states2doc(domopool_Config &, JsonDocument &) {}
void temps2doc(domopool_Config &, JsonDocument &) {}

void resetSensorsTempAddr(domopool_Config &)
{
  ++hostResetSensorsTempAddrCalls;
  sideEffects.push_back("resetSensors");
}

size_t serializeJson(JsonDocument &, char *output, size_t capacity)
{
  if (capacity != 0)
  {
    std::snprintf(output, capacity, "%s", hostSerializeJsonPayload);
  }
  return hostSerializeJsonWritten;
}

void formatCurrentTime(char *, size_t) {}
void displayProgressBarText(String, uint32_t) {}
void displayProgressBar(int, uint32_t) {}

extern "C" const char *esp_get_idf_version() { return "host-test"; }

extern AsyncWebServer server;
void startServer(domopool_Config &config);

namespace {

const char *BASIC_VALID = "Basic ZG9tb3Bvb2w6c2VjcmV0"; // domopool:secret

void require(bool condition, const char *message)
{
  if (!condition)
  {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::abort();
  }
}

bool startsWith(const std::string &value, const std::string &prefix)
{
  return value.size() >= prefix.size() &&
         value.compare(0, prefix.size(), prefix) == 0;
}

std::string buildRequest(const std::string &path, const std::string &body)
{
  std::string request = "POST " + path + " HTTP/1.1\r\n";
  request += "Host: domopool.local\r\n";
  request += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  if (!body.empty())
  {
    request += "Content-Type: application/octet-stream\r\n";
  }
  request += std::string("Authorization: ") + BASIC_VALID + "\r\n";
  request += "Connection: close\r\n\r\n";
  request += body;
  return request;
}

std::string exchange(const std::string &raw)
{
  AsyncClient *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, client);
  require(static_cast<bool>(request), "request factory returned null");

  client->feed(raw.data(), raw.size());
  std::string response = client->output();
  client->close();
  request.reset();
  return response;
}

std::string post(const std::string &path, const std::string &body = std::string())
{
  return exchange(buildRequest(path, body));
}

template <typename Message>
std::string encodeProto(const Message &message, const pb_msgdesc_t *fields)
{
  uint8_t buffer[256];
  pb_ostream_t stream = pb_ostream_from_buffer(buffer, sizeof(buffer));
  require(pb_encode(&stream, fields, &message), "pb_encode failed");
  return std::string(reinterpret_cast<const char *>(buffer),
                     stream.bytes_written);
}

std::string relayBody(domopool_Relay_states state,
                      domopool_Relay_names relay, uint32_t duration)
{
  domopool_Relay message = domopool_Relay_init_default;
  message.state = state;
  message.relay = relay;
  message.duration = duration;
  return encodeProto(message, domopool_Relay_fields);
}

void expectStatus(const std::string &response, int status, const char *message)
{
  const std::string prefix =
      "HTTP/1.1 " + std::to_string(status) + " ";
  require(startsWith(response, prefix), message);
}

void expectNoSideEffects(const char *message)
{
  require(sideEffects.empty(), message);
}

void expectEffects(const std::vector<std::string> &expected,
                   const char *message)
{
  if (sideEffects == expected)
  {
    return;
  }

  std::fprintf(stderr, "FAIL: %s\nExpected:\n", message);
  for (const std::string &effect : expected)
  {
    std::fprintf(stderr, "  %s\n", effect.c_str());
  }
  std::fprintf(stderr, "Actual:\n");
  for (const std::string &effect : sideEffects)
  {
    std::fprintf(stderr, "  %s\n", effect.c_str());
  }
  std::abort();
}

} // namespace

int main()
{
  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = true;
  config.network.mqtt.enabled = false;
  config.alarms.mqtt.metrics = true;
  config.alarms.has_ads1115 = false;
  config.alarms.has_mqtt = false;

  startServer(config);
  setOtaPassword("secret");

  const domopool_Relay_names relayName = domopool_Relay_names_filter;
  const int8_t relayId = static_cast<int8_t>(relayName);

  // Every authenticated critical route acknowledges only after enqueueing.
  // None of the relay, reset, configuration, save, or reboot effects may run
  // in the HTTP callback itself.
  expectStatus(post("/api/v1/relay",
                    relayBody(domopool_Relay_states_start, relayName, 30)),
               200, "relay start was not accepted");
  expectNoSideEffects("relay start ran before handleNetwork");

  expectStatus(post("/api/v1/auto/disable"), 200,
               "auto disable was not accepted");
  expectNoSideEffects("auto disable ran before handleNetwork");

  expectStatus(post("/api/v1/relay",
                    relayBody(domopool_Relay_states_stop, relayName, 0)),
               200, "relay stop was not accepted");
  expectNoSideEffects("relay stop ran before handleNetwork");

  expectStatus(post("/api/v1/sensors/reset"), 200,
               "sensor reset was not accepted");
  expectNoSideEffects("sensor reset or its save ran before handleNetwork");

  expectStatus(post("/api/v1/alarms/reset"), 200,
               "alarm reset was not accepted");
  expectNoSideEffects("alarm reset ran before handleNetwork");
  require(config.alarms.mqtt.metrics && !config.alarms.has_ads1115 &&
              !config.alarms.has_mqtt,
          "HTTP alarm reset mutated config before handleNetwork");

  expectStatus(post("/api/v1/reboot"), 200, "reboot was not accepted");
  expectNoSideEffects("reboot or its save ran before handleNetwork");

  // The mixed queue must drain in FIFO order. The two save records also prove
  // that sensor reset saves the old alarm state and that alarm reset is applied
  // before the reboot request saves the configuration.
  handleNetwork(config);
  expectEffects({startEffect(relayId, 30), "autoDisable", stopEffect(relayId),
                 "resetSensors", "save:1:0:0", "save:0:1:1", "reboot"},
                "mixed command queue did not drain in FIFO order");

  sideEffects.clear();
  handleNetwork(config);
  expectNoSideEffects("drained commands ran a second time");

  // Config reset has its own queued reset/reboot sequence and no HTTP effect.
  expectStatus(post("/api/v1/config/reset"), 200,
               "config reset was not accepted");
  expectNoSideEffects("config reset or reboot ran before handleNetwork");
  handleNetwork(config);
  expectEffects({"resetConfig", "reboot"},
                "config reset did not drain in reset/reboot order");

  // Capacity is exactly eight. The ninth request fails with 503 and is not
  // later applied; all eight accepted requests retain their FIFO order.
  sideEffects.clear();
  for (uint32_t duration = 1; duration <= 8; ++duration)
  {
    expectStatus(post("/api/v1/relay",
                      relayBody(domopool_Relay_states_start, relayName, duration)),
                 200, "one of the first eight commands was rejected");
    expectNoSideEffects("a queued command ran while filling the queue");
  }

  expectStatus(post("/api/v1/relay",
                    relayBody(domopool_Relay_states_start, relayName, 9)),
               503, "ninth command did not return HTTP 503");
  expectNoSideEffects("a full queue executed a command in its HTTP handler");

  handleNetwork(config);
  std::vector<std::string> expected;
  for (uint32_t duration = 1; duration <= 8; ++duration)
  {
    expected.push_back(startEffect(relayId, duration));
  }
  expectEffects(expected, "full queue did not drain exactly eight commands in order");

  std::printf("OK: production network command queue tests passed\n");
  return 0;
}
