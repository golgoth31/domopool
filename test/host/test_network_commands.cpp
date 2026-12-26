#include <ESPAsyncWebServer.h>
#include <pb_encode.h>

#include <ArduinoOTA.h>
#include <SPIFFS.h>
#include <WiFi.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "Anetwork.h"
#include "Aconfig.h"
#include "Asensors.h"
#include "NetworkCommands.h"
#include <SafetyConfigValidation.h>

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
int8_t hostLastPumpTiming = -1;
std::string hostLastMqttServer;
uint32_t hostLastWPThreshold = 0;
int hostLastADCMode = -1;
uint32_t hostLastLimitsWpMin = 0;
bool hostProduceOnStartRelay = false;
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

bool configNeedsReload() { return false; }
void pref2config(domopool_Config &) {}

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
  if (hostProduceOnStartRelay)
  {
    enqueueNetworkCommand(NetworkCommandType::RelayStart, relay, duration + 1);
  }
  return true;
}

void setPumpTime(const int8_t timing)
{
  ++hostSetPumpTimeCalls;
  hostLastPumpTiming = timing;
  sideEffects.push_back("pumpTime:" + std::to_string(static_cast<int>(timing)));
}

void unsetRelayAuto()
{
  ++hostUnsetRelayAutoCalls;
  sideEffects.push_back("autoDisable");
}

void startMqtt()
{
  ++hostStartMqttCalls;
  sideEffects.push_back("mqttEnable");
}
void stopMqtt()
{
  ++hostStopMqttCalls;
  sideEffects.push_back("mqttDisable");
}
void setMqtt(String server)
{
  ++hostSetMqttCalls;
  hostLastMqttServer = server.c_str();
  sideEffects.push_back("mqttSet:" + hostLastMqttServer);
}

bool resetConfig()
{
  ++hostResetConfigCalls;
  sideEffects.push_back("resetConfig");
  return true;
}

void reboot()
{
  ++hostRebootCalls;
  sideEffects.push_back("reboot");
}

void setWP(domopool_AnalogSensor &sensor)
{
  ++hostSetWPCalls;
  hostLastWPThreshold = sensor.threshold;
  sideEffects.push_back("wpSet:" + std::to_string(sensor.threshold));
}
void enableWP()
{
  ++hostEnableWPCalls;
  sideEffects.push_back("wpEnable");
}
void disableWP()
{
  ++hostDisableWPCalls;
  sideEffects.push_back("wpDisable");
}
void setADC(domopool_Sensors &sensors)
{
  ++hostSetADCCalls;
  hostLastADCMode = sensors.adc_mode;
  sideEffects.push_back("adcSet:" + std::to_string(sensors.adc_mode));
}
void setLimits(domopool_Limits &limits)
{
  ++hostSetLimitsCalls;
  hostLastLimitsWpMin = limits.wp_min;
  sideEffects.push_back("limitsSet:" + std::to_string(limits.wp_min));
}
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

domopool_AnalogSensor validAnalog()
{
  domopool_AnalogSensor analog = domopool_AnalogSensor_init_default;
  analog.threshold = 123456;
  analog.threshold_accuracy = 8;
  analog.vmin = 500000;
  analog.vmax = 4500000;
  analog.v_accuracy = 1000000;
  return analog;
}

domopool_Limits validLimits()
{
  domopool_Limits limits = domopool_Limits_init_default;
  limits.wp_min = 200000;
  limits.wp_max = 2000000;
  limits.ph_min = 6.5f;
  limits.ph_max = 8.0f;
  limits.ch_min = 1.0f;
  limits.ch_max = 4.0f;
  limits.ch_temp_threshold_high = 15.0f;
  limits.ch_temp_threshold_low = 14.0f;
  limits.wp_0_derive = 10000;
  limits.tw_min = 2.0f;
  limits.tw_max = 30.0f;
  limits.tamb_min = 0.0f;
  return limits;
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

int runValidationTest()
{
  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = true;
  config.network.mqtt.enabled = false;
  startServer(config);
  setOtaPassword("secret");

  domopool_AnalogSensor analog = validAnalog();
  analog.v_accuracy = 0;
  expectStatus(post("/api/v1/wp/set", encodeProto(analog, domopool_AnalogSensor_fields)),
               400, "zero protobuf v_accuracy was not rejected");
  analog = validAnalog();
  analog.v_accuracy = (1UL << 24) + 1;
  expectStatus(post("/api/v1/wp/set", encodeProto(analog, domopool_AnalogSensor_fields)),
               400, "out-of-range protobuf v_accuracy was not rejected");
  analog = validAnalog();
  analog.threshold_accuracy = 101;
  expectStatus(post("/api/v1/wp/set", encodeProto(analog, domopool_AnalogSensor_fields)),
               400, "out-of-range protobuf threshold accuracy was not rejected");
  analog = validAnalog();
  analog.vmin = 10;
  analog.vmax = 9;
  expectStatus(post("/api/v1/wp/set", encodeProto(analog, domopool_AnalogSensor_fields)),
               400, "reversed protobuf pressure sensor range was not rejected");

  domopool_Limits limits = validLimits();
  limits.tamb_min = std::numeric_limits<float>::quiet_NaN();
  expectStatus(post("/api/v1/limits/set", encodeProto(limits, domopool_Limits_fields)),
               400, "NaN protobuf tamb_min was not rejected");
  limits = validLimits();
  limits.ch_temp_threshold_high = std::numeric_limits<float>::infinity();
  expectStatus(post("/api/v1/limits/set", encodeProto(limits, domopool_Limits_fields)),
               400, "infinite protobuf CH threshold was not rejected");
  limits = validLimits();
  limits.ph_min = 9;
  limits.ph_max = 7;
  expectStatus(post("/api/v1/limits/set", encodeProto(limits, domopool_Limits_fields)),
               400, "reversed protobuf pH limits were not rejected");
  limits = validLimits();
  limits.tw_min = 30;
  limits.tw_max = 2;
  expectStatus(post("/api/v1/limits/set", encodeProto(limits, domopool_Limits_fields)),
               400, "reversed protobuf water-temperature limits were not rejected");

  analog = validAnalog();
  analog.adc_pin = 4;
  expectStatus(post("/api/v1/wp/set", encodeProto(analog, domopool_AnalogSensor_fields)),
               400, "nonexistent ADC channel was not rejected");
  limits = validLimits();
  limits.wp_0_derive = 0;
  expectStatus(post("/api/v1/limits/set", encodeProto(limits, domopool_Limits_fields)),
               400, "zero wp_0_derive without a current value was not rejected");

  for (int relay : {4, 5, 256, -1})
  {
    expectStatus(post("/api/v1/relay",
                      relayBody(domopool_Relay_states_start,
                                static_cast<domopool_Relay_names>(relay), 1)),
                 400, "unsupported relay was not rejected");
  }
  for (int timing : {0, 4, 257})
  {
    domopool_Pump pump = domopool_Pump_init_default;
    pump.timing = static_cast<domopool_Pump_timing>(timing);
    expectStatus(post("/api/v1/pump/time", encodeProto(pump, domopool_Pump_fields)),
                 400, "unsupported pump timing was not rejected");
  }

  // Fields omitted by the client keep their current value.
  config.sensors.wp = validAnalog();
  config.sensors.wp.adc_pin = 3;
  config.limits = validLimits();
  handleNetwork(config);
  domopool_AnalogSensor omitted = domopool_AnalogSensor_init_default;
  omitted.auto_cal = true;
  keepOmittedWpFields(omitted, config.sensors.wp);
  require(omitted.adc_pin == 3 && omitted.v_accuracy == 1000000 && omitted.vmin == 500000 &&
              omitted.vmax == 4500000 && omitted.threshold == 123456 &&
              omitted.threshold_accuracy == 8,
          "omitted pressure sensor fields did not keep their current values");

  analog = validAnalog();
  analog.v_accuracy = 0;
  analog.adc_pin = 0;
  analog.threshold = 2000000000UL;
  expectStatus(post("/api/v1/wp/set", encodeProto(analog, domopool_AnalogSensor_fields)),
               200, "supported 2,000,000,000 protobuf threshold was rejected");
  limits = validLimits();
  limits.wp_min = 2500000000UL;
  limits.wp_max = 3000000000UL;
  limits.wp_0_derive = 0;
  expectStatus(post("/api/v1/limits/set", encodeProto(limits, domopool_Limits_fields)),
               200, "ordered protobuf limits above INT32_MAX were rejected");
  handleNetwork(config);
  require(hostLastWPThreshold == 2000000000UL && hostLastLimitsWpMin == 2500000000UL,
          "valid wide protobuf values did not reach command application intact");
  require(hostSetWPCalls == 1 && hostSetLimitsCalls == 1,
          "invalid protobuf commands reached command application");
  std::puts("OK: protobuf safety-boundary validation tests passed");
  return 0;
}

int runPostPolicyTest()
{
  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = false;
  config.network.mqtt.enabled = false;
  startServer(config);
  setOtaPassword("secret");

  expectStatus(post("/api/v1/alarms/reset"), 403,
               "startup did not apply the disabled POST policy");
  config.network.allow_post = true;
  handleNetwork(config);
  expectStatus(post("/api/v1/alarms/reset"), 200,
               "policy change did not enable POST");
  handleNetwork(config);
  config.network.allow_post = false;
  handleNetwork(config);
  expectStatus(post("/api/v1/alarms/reset"), 403,
               "policy change did not disable POST");
  config.network.allow_post = true;
  handleNetwork(config);
  expectStatus(post("/api/v1/alarms/reset"), 200,
               "second policy change did not re-enable POST");
  handleNetwork(config);
  std::puts("OK: startup and runtime POST policy tests passed");
  return 0;
}

int runContinuousProducerTest()
{
  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = true;
  config.network.mqtt.enabled = false;
  startServer(config);
  setOtaPassword("secret");
  sideEffects.clear();
  hostProduceOnStartRelay = true;

  expectStatus(post("/api/v1/relay",
                    relayBody(domopool_Relay_states_start,
                              domopool_Relay_names_filter, 1)),
               200, "continuous-producer initial command was not accepted");
  handleNetwork(config);
  hostProduceOnStartRelay = false;

  require(hostStartRelayCalls == 8,
          "one handleNetwork pass did not bound work to the queue capacity");
  std::vector<std::string> expected;
  for (uint32_t duration = 1; duration <= 8; ++duration)
  {
    expected.push_back(startEffect(domopool_Relay_names_filter, duration));
  }
  expectEffects(expected, "continuous producer changed the bounded FIFO order");

  sideEffects.clear();
  handleNetwork(config);
  require(hostStartRelayCalls == 9,
          "the command left by the bounded pass did not run on the next pass");
  expectEffects({startEffect(domopool_Relay_names_filter, 9)},
                "bounded pass did not leave exactly one continuous-producer command");
  std::puts("OK: continuous-producer queue bound tests passed");
  return 0;
}

int runTerminalCommandTest(bool resetConfig)
{
  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = true;
  config.network.mqtt.enabled = false;
  config.alarms.mqtt.metrics = true;
  config.alarms.has_ads1115 = false;
  config.alarms.has_mqtt = false;
  startServer(config);
  setOtaPassword("secret");
  sideEffects.clear();

  expectStatus(post("/api/v1/relay",
                    relayBody(domopool_Relay_states_start,
                              domopool_Relay_names_filter, 77)),
               200, "command before terminal request was not accepted");
  expectStatus(post(resetConfig ? "/api/v1/config/reset" : "/api/v1/reboot"),
               200, "terminal request was not accepted");
  expectNoSideEffects("terminal request ran in its HTTP callback");
  expectStatus(post("/api/v1/auto/disable"), 503,
               "new command was accepted while reboot was pending");
  expectStatus(post("/api/v1/relay",
                    relayBody(domopool_Relay_states_start,
                              domopool_Relay_names_filter, 78)),
               503, "new relay command was accepted while reboot was pending");

  // Simulate a producer that won the race just before terminal pending became
  // visible. Neither the first drain nor any later drain may execute it.
  NetworkCommandMessage behind{};
  behind.type = resetConfig ? NetworkCommandType::AutoDisable
                            : NetworkCommandType::RelayStart;
  behind.relay = domopool_Relay_names_filter;
  behind.duration = 78;
  require(xQueueSend(NetworkCommandsDetail::queue(), &behind, 0) == pdPASS,
          "could not arrange the terminal-order fixture");

  std::vector<std::string> expected;
  if (resetConfig)
  {
    expected = {startEffect(domopool_Relay_names_filter, 77),
                "resetConfig", "reboot"};
  }
  else
  {
    expected = {startEffect(domopool_Relay_names_filter, 77),
                "save:1:0:0", "reboot"};
  }

  handleNetwork(config);
  expectEffects(expected, "terminal command did not stop the first drain");
  handleNetwork(config);
  expectEffects(expected, "a successor executed on the second drain after a terminal command");
  expectStatus(post("/api/v1/auto/disable"), 503,
               "new command was accepted after terminal consumption");
  expectEffects(expected, "post-terminal rejection caused a side effect");
  std::puts(resetConfig ? "OK: ResetConfig terminal queue tests passed"
                        : "OK: Reboot terminal queue tests passed");
  return 0;
}

int main(int argc, char **argv)
{
  if (argc == 2)
  {
    const std::string mode = argv[1];
    if (mode == "--continuous")
    {
      return runContinuousProducerTest();
    }
    if (mode == "--validation")
    {
      return runValidationTest();
    }
    if (mode == "--post-policy")
    {
      return runPostPolicyTest();
    }
    if (mode == "--reboot-terminal")
    {
      return runTerminalCommandTest(false);
    }
    if (mode == "--reset-terminal")
    {
      return runTerminalCommandTest(true);
    }
  }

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

  // The mixed queue must drain in FIFO order, and sensor reset must save the
  // old alarm state before the alarm reset is applied.
  handleNetwork(config);
  expectEffects({startEffect(relayId, 30), "autoDisable", stopEffect(relayId),
                 "resetSensors", "save:1:0:0"},
                "mixed command queue did not drain in FIFO order");
  sideEffects.clear();
  handleNetwork(config);
  expectNoSideEffects("drained commands ran a second time");

  domopool_Pump pump = domopool_Pump_init_default;
  pump.timing = domopool_Pump_timing_full_day;
  expectStatus(post("/api/v1/pump/time", encodeProto(pump, domopool_Pump_fields)),
               200, "pump time was not accepted");
  expectNoSideEffects("pump time ran before handleNetwork");
  handleNetwork(config);
  require(hostSetPumpTimeCalls == 1 &&
              hostLastPumpTiming == domopool_Pump_timing_full_day,
          "queued pump time did not retain its typed payload");
  sideEffects.clear();

  domopool_Mqtt mqtt = domopool_Mqtt_init_default;
  std::snprintf(mqtt.server, sizeof(mqtt.server), "%s", "mqtt.deferred");
  expectStatus(post("/api/v1/mqtt/set", encodeProto(mqtt, domopool_Mqtt_fields)),
               200, "MQTT set was not accepted");
  expectNoSideEffects("MQTT set ran before handleNetwork");
  handleNetwork(config);
  require(hostSetMqttCalls == 1 && hostLastMqttServer == "mqtt.deferred",
          "queued MQTT set did not retain its typed payload");
  sideEffects.clear();

  expectStatus(post("/api/v1/mqtt/enable"), 200, "MQTT enable was not accepted");
  expectNoSideEffects("MQTT enable ran before handleNetwork");
  handleNetwork(config);
  require(hostStartMqttCalls == 1, "queued MQTT enable did not run exactly once");
  sideEffects.clear();

  expectStatus(post("/api/v1/mqtt/disable"), 200, "MQTT disable was not accepted");
  expectNoSideEffects("MQTT disable ran before handleNetwork");
  handleNetwork(config);
  require(hostStopMqttCalls == 1, "queued MQTT disable did not run exactly once");
  sideEffects.clear();

  domopool_AnalogSensor analog = validAnalog();
  analog.threshold = 123456;
  expectStatus(post("/api/v1/wp/set", encodeProto(analog, domopool_AnalogSensor_fields)),
               200, "WP set was not accepted");
  expectNoSideEffects("WP set ran before handleNetwork");
  handleNetwork(config);
  require(hostSetWPCalls == 1 && hostLastWPThreshold == 123456,
          "queued WP set did not retain its typed payload");
  sideEffects.clear();

  expectStatus(post("/api/v1/wp/enable"), 200, "WP enable was not accepted");
  expectNoSideEffects("WP enable ran before handleNetwork");
  handleNetwork(config);
  require(hostEnableWPCalls == 1, "queued WP enable did not run exactly once");
  sideEffects.clear();

  expectStatus(post("/api/v1/wp/disable"), 200, "WP disable was not accepted");
  expectNoSideEffects("WP disable ran before handleNetwork");
  handleNetwork(config);
  require(hostDisableWPCalls == 1, "queued WP disable did not run exactly once");
  sideEffects.clear();

  domopool_Sensors sensors = domopool_Sensors_init_default;
  sensors.adc_mode = 2;
  expectStatus(post("/api/v1/adc/set", encodeProto(sensors, domopool_Sensors_fields)),
               200, "ADC set was not accepted");
  expectNoSideEffects("ADC set ran before handleNetwork");
  handleNetwork(config);
  require(hostSetADCCalls == 1 && hostLastADCMode == 2,
          "queued ADC set did not retain its typed payload");
  sideEffects.clear();

  domopool_Limits limits = validLimits();
  limits.wp_min = 123456;
  expectStatus(post("/api/v1/limits/set", encodeProto(limits, domopool_Limits_fields)),
               200, "limits set was not accepted");
  expectNoSideEffects("limits set ran before handleNetwork");
  handleNetwork(config);
  require(hostSetLimitsCalls == 1 && hostLastLimitsWpMin == 123456,
          "queued limits set did not retain its typed payload");
  sideEffects.clear();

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
