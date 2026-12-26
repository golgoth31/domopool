#include <ESPAsyncWebServer.h>
#include <pb_decode.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "Anetwork.h"
#include "Aconfig.h"

bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;

extern AsyncWebServer server;
void startServer(domopool_Config &config);

namespace {

const char *BASIC_VALID = "Basic ZG9tb3Bvb2w6c2VjcmV0"; // domopool:secret

void require(bool condition, const std::string &message)
{
  if (!condition)
  {
    std::fprintf(stderr, "FAIL: %s\n", message.c_str());
    std::abort();
  }
}

bool startsWith(const std::string &value, const std::string &prefix)
{
  return value.size() >= prefix.size() &&
         value.compare(0, prefix.size(), prefix) == 0;
}

std::string exchangeConfigRequest()
{
  const std::string raw =
      "GET /api/v1/config HTTP/1.1\r\n"
      "Host: domopool.local\r\n"
      "Content-Length: 0\r\n"
      "Authorization: " +
      std::string(BASIC_VALID) +
      "\r\n"
      "Connection: close\r\n\r\n";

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

domopool_Config requestConfig()
{
  const std::string response = exchangeConfigRequest();
  require(startsWith(response, "HTTP/1.1 200 OK\r\n"),
          "authenticated config request did not return HTTP 200");

  const size_t headerEnd = response.find("\r\n\r\n");
  require(headerEnd != std::string::npos,
          "config response has no HTTP header terminator");
  const std::string body = response.substr(headerEnd + 4);

  domopool_Config decoded = domopool_Config_init_default;
  pb_istream_t stream = pb_istream_from_buffer(
      reinterpret_cast<const pb_byte_t *>(body.data()), body.size());
  require(pb_decode(&stream, domopool_Config_fields, &decoded),
          std::string("config protobuf decode failed: ") + PB_GET_ERROR(&stream));
  require(stream.bytes_left == 0, "config response contains trailing protobuf bytes");
  return decoded;
}

void setValues(domopool_Config &config, const char *mqttServer,
               uint32_t forceDuration, uint32_t backlightDuration,
               uint32_t pressureMinimum)
{
  config.has_network = true;
  config.network.has_mqtt = true;
  config.has_global = true;
  config.has_pump = true;
  config.has_limits = true;
  std::snprintf(config.network.mqtt.server,
                sizeof(config.network.mqtt.server), "%s", mqttServer);
  config.pump.force_duration = forceDuration;
  config.global.lcd_backlight_duration = backlightDuration;
  config.limits.wp_min = pressureMinimum;
}

void expectValues(const domopool_Config &actual, const char *mqttServer,
                  uint32_t forceDuration, uint32_t backlightDuration,
                  uint32_t pressureMinimum, const char *phase)
{
  require(actual.has_network && actual.network.has_mqtt && actual.has_global &&
              actual.has_pump && actual.has_limits,
          std::string(phase) + ": encoded config omitted populated submessages");
  require(std::strcmp(actual.network.mqtt.server, mqttServer) == 0,
          std::string(phase) + ": expected MQTT server [" + mqttServer +
              "] but got [" + actual.network.mqtt.server + "]");
  require(actual.pump.force_duration == forceDuration,
          std::string(phase) + ": pump force duration came from the wrong config state");
  require(actual.global.lcd_backlight_duration == backlightDuration,
          std::string(phase) + ": backlight duration came from the wrong config state");
  require(actual.limits.wp_min == pressureMinimum,
          std::string(phase) + ": pressure minimum came from the wrong config state");
}

} // namespace

int main()
{
  // Network handling still runs when Wi-Fi setup failed before startServer.
  // The host runner makes a null mutex take fatal to protect that path.
  domopool_Config earlyConfig = domopool_Config_init_default;
  earlyConfig.network.mqtt.enabled = false;
  handleNetwork(earlyConfig);

  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = true;
  config.network.mqtt.enabled = false;
  setValues(config, "initial-mqtt", 101, 11, 1001);

  startServer(config);
  setOtaPassword("secret");

  // The route must be ready with the startup snapshot before the first network
  // loop, rather than reading mutable live state or uninitialized storage.
  expectValues(requestConfig(), "initial-mqtt", 101, 11, 1001,
               "startup snapshot");

  // Capture a distinct configuration at the end of handleNetwork, then mutate
  // every asserted field in the live object without another network loop.
  setValues(config, "captured-mqtt", 202, 22, 2002);
  handleNetwork(config);
  setValues(config, "later-mqtt", 303, 33, 3003);

  expectValues(requestConfig(), "captured-mqtt", 202, 22, 2002,
               "captured snapshot");

  // Re-enter startServer through the public restartNetwork path with changed
  // values, then mutate live config again before reading the reinitialized
  // snapshot through the production GET route.
  setValues(config, "restart-mqtt", 404, 44, 4004);
  restartNetwork("ssid", "password", config);
  setValues(config, "post-restart-live", 505, 55, 5005);
  expectValues(requestConfig(), "restart-mqtt", 404, 44, 4004,
               "restart re-entry snapshot");

  std::printf("OK: production config snapshot route tests passed\n");
  return 0;
}
