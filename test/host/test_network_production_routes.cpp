#include <ESPAsyncWebServer.h>
#include <pb_encode.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "Anetwork.h"
#include "Aconfig.h"
#include "Asensors.h"

bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;
int hostSpiiffsCloseCallsBeforeReset = 0;

extern AsyncWebServer server;
void startServer(domopool_Config &config);

namespace {

const char *BASIC_VALID = "Basic ZG9tb3Bvb2w6c2VjcmV0";   // domopool:secret
const char *BEARER_CREDENTIALS = "Bearer ZG9tb3Bvb2w6c2VjcmV0";
const char *DIGEST_VALID =
    "Digest username=\"domopool\", realm=\"domopool-test\", nonce=\"nonce123\", "
    "uri=\"/api/v1/relay\", response=\"cd7fe6cbadc347f251a84bac1622b862\", "
    "qop=auth, nc=00000001, cnonce=\"abc123\"";

void require(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::abort();
  }
}

bool startsWith(const std::string &value, const std::string &prefix) {
  return value.size() >= prefix.size() &&
         value.compare(0, prefix.size(), prefix) == 0;
}

bool contains(const std::string &value, const std::string &needle) {
  return value.find(needle) != std::string::npos;
}

struct Route {
  const char *path;
  const char *method;
};

const Route SENSITIVE_ROUTES[] = {
    {"/ui/upload", "POST"},
    {"/api/v1/relay", "POST"},
    {"/api/v1/auto/disable", "POST"},
    {"/api/v1/pump/time", "POST"},
    {"/api/v1/mqtt/set", "POST"},
    {"/api/v1/mqtt/enable", "POST"},
    {"/api/v1/mqtt/disable", "POST"},
    {"/api/v1/sensors/reset", "POST"},
    {"/api/v1/alarms/reset", "POST"},
    {"/api/v1/wp/set", "POST"},
    {"/api/v1/wp/enable", "POST"},
    {"/api/v1/wp/disable", "POST"},
    {"/api/v1/adc/set", "POST"},
    {"/api/v1/limits/set", "POST"},
    {"/api/v1/reboot", "POST"},
    {"/api/v1/config", "GET"},
    {"/api/v1/config/reset", "POST"},
};

int totalSideEffects() {
  return hostSpiiffsOpenCalls + hostSaveConfigurationCalls +
         hostStartRelayCalls + hostStopRelayCalls + hostSetPumpTimeCalls +
         hostUnsetRelayAutoCalls + hostStartMqttCalls + hostStopMqttCalls +
         hostSetMqttCalls + hostResetConfigCalls + hostRebootCalls +
         hostSetWPCalls + hostEnableWPCalls + hostDisableWPCalls +
         hostSetADCCalls + hostSetLimitsCalls + hostResetSensorsTempAddrCalls;
}

std::string buildRequest(const std::string &method, const std::string &path,
                         const std::string &extraHeaders = std::string(),
                         const std::string &body = std::string(),
                         const std::string &contentType = std::string()) {
  std::string request = method + " " + path + " HTTP/1.1\r\n";
  request += "Host: domopool.local\r\n";
  request += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  if (!contentType.empty()) {
    request += "Content-Type: " + contentType + "\r\n";
  }
  request += extraHeaders;
  request += "Connection: close\r\n\r\n";
  request += body;
  return request;
}

std::string exchange(const std::string &raw) {
  AsyncClient *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, client);
  require(static_cast<bool>(request), "request factory returned null");

  client->feed(raw.data(), raw.size());
  std::string response = client->output();
  hostSpiiffsCloseCallsBeforeReset = hostSpiiffsCloseCalls;
  client->close();
  request.reset();
  return response;
}

void expectBasicChallenge(const std::string &response) {
  require(startsWith(response, "HTTP/1.1 401 Unauthorized\r\n"),
          "expected 401 Unauthorized response");
  require(contains(response, "WWW-Authenticate: Basic realm=\"Login Required\"\r\n"),
          "expected Basic authentication challenge");
  require(!contains(response, "WWW-Authenticate: Digest"),
          "Digest challenge must not be emitted");
}

void expectForbidden(const std::string &response) {
  require(startsWith(response, "HTTP/1.1 403 Forbidden\r\n"),
          "expected 403 Forbidden response");
  require(!contains(response, "WWW-Authenticate"),
          "forbidden response must not challenge for credentials");
}

template <typename Message>
std::string encodeProto(const Message &message, const pb_msgdesc_t *fields) {
  uint8_t buffer[256];
  pb_ostream_t stream = pb_ostream_from_buffer(buffer, sizeof(buffer));
  require(pb_encode(&stream, fields, &message), "pb_encode failed");
  return std::string(reinterpret_cast<const char *>(buffer),
                     stream.bytes_written);
}

std::string basicHeader() {
  return std::string("Authorization: ") + BASIC_VALID + "\r\n";
}

std::string multipartBody(const std::string &boundary,
                          const std::string &filename,
                          const std::string &data) {
  std::string body = "--" + boundary + "\r\n";
  body += "Content-Disposition: form-data; name=\"fw\"; filename=\"" +
          filename + "\"\r\n";
  body += "Content-Type: application/octet-stream\r\n\r\n";
  body += data;
  body += "\r\n--" + boundary + "--\r\n";
  return body;
}

} // namespace

int main() {
  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = false;

  startServer(config);
  setOtaPassword("secret");

  // POST policy must be active as soon as startServer returns, before the first
  // handleNetwork call can copy the configuration into the authorization state.
  expectForbidden(exchange(
      buildRequest("POST", "/api/v1/auto/disable", basicHeader())));
  require(totalSideEffects() == 0,
          "startup POST policy allowed a protected side effect");

  config.network.allow_post = true;
  handleNetwork(config);

  // Every sensitive production route callback challenges an unauthenticated
  // request and performs no side effect.
  for (const Route &route : SENSITIVE_ROUTES) {
    std::string response = exchange(buildRequest(route.method, route.path));
    expectBasicChallenge(response);
    require(totalSideEffects() == 0,
            "unauthenticated production route performed a side effect");
  }

  // Missing password must still challenge every production route.
  setOtaPassword(nullptr);
  for (const Route &route : SENSITIVE_ROUTES) {
    std::string response =
        exchange(buildRequest(route.method, route.path, basicHeader()));
    expectBasicChallenge(response);
    require(totalSideEffects() == 0,
            "null-password production route performed a side effect");
  }
  setOtaPassword("");
  expectBasicChallenge(
      exchange(buildRequest("POST", "/api/v1/relay", basicHeader())));
  require(totalSideEffects() == 0,
          "empty-password production route performed a side effect");
  setOtaPassword("secret");

  // Non-Basic schemes that the real library would accept are rejected by the
  // production adapter on the actual relay route.
  expectBasicChallenge(
      exchange(buildRequest("POST", "/api/v1/relay",
                            std::string("Authorization: ") + DIGEST_VALID + "\r\n")));
  expectBasicChallenge(
      exchange(buildRequest("POST", "/api/v1/relay",
                            std::string("Authorization: ") + BEARER_CREDENTIALS + "\r\n")));
  require(totalSideEffects() == 0, "non-Basic scheme performed a side effect");

  // Upload callback guard on the production /ui/upload route.
  const std::string boundary = "hosttestboundary";
  const std::string uploadData = "firmware-data";
  std::string uploadBody = multipartBody(boundary, "fw.bin", uploadData);
  std::string uploadResponse = exchange(buildRequest(
      "POST", "/ui/upload", std::string(),
      uploadBody, "multipart/form-data; boundary=" + boundary));
  expectBasicChallenge(uploadResponse);
  require(hostSpiiffsOpenCalls == 0,
          "unauthenticated upload callback opened SPIFFS");

  // The library routes every path below /ui/upload/ to the same handler.
  for (const char *path : {"/ui/upload/", "/ui/upload/x", "/ui/upload/x/y"}) {
    expectBasicChallenge(exchange(buildRequest(
        "POST", path, std::string(),
        uploadBody, "multipart/form-data; boundary=" + boundary)));
    require(hostSpiiffsOpenCalls == 0,
            "unauthenticated upload below /ui/upload/ opened SPIFFS");
  }

  // Body callback guards on all six production protobuf body routes. Valid
  // protobuf bodies would trigger side effects if their guards were absent.
  domopool_Relay relay = domopool_Relay_init_default;
  relay.state = domopool_Relay_states_start;
  relay.relay = domopool_Relay_names_filter;
  relay.duration = 10;
  expectBasicChallenge(exchange(buildRequest(
      "POST", "/api/v1/relay", std::string(),
      encodeProto(relay, domopool_Relay_fields),
      "application/octet-stream")));

  domopool_Pump pump = domopool_Pump_init_default;
  pump.timing = domopool_Pump_timing_half_day;
  expectBasicChallenge(exchange(buildRequest(
      "POST", "/api/v1/pump/time", std::string(),
      encodeProto(pump, domopool_Pump_fields),
      "application/octet-stream")));

  domopool_Mqtt mqtt = domopool_Mqtt_init_default;
  std::strncpy(mqtt.server, "mqtt.local", sizeof(mqtt.server) - 1);
  expectBasicChallenge(exchange(buildRequest(
      "POST", "/api/v1/mqtt/set", std::string(),
      encodeProto(mqtt, domopool_Mqtt_fields),
      "application/octet-stream")));

  domopool_AnalogSensor sensor = domopool_AnalogSensor_init_default;
  sensor.enabled = true;
  sensor.threshold = 123;
  sensor.v_accuracy = 1000000;
  expectBasicChallenge(exchange(buildRequest(
      "POST", "/api/v1/wp/set", std::string(),
      encodeProto(sensor, domopool_AnalogSensor_fields),
      "application/octet-stream")));

  domopool_Sensors sensors = domopool_Sensors_init_default;
  sensors.temp_resolution = 12;
  expectBasicChallenge(exchange(buildRequest(
      "POST", "/api/v1/adc/set", std::string(),
      encodeProto(sensors, domopool_Sensors_fields),
      "application/octet-stream")));

  domopool_Limits limits = domopool_Limits_init_default;
  limits.wp_min = 100;
  limits.wp_max = 900;
  limits.ch_temp_threshold_high = 15;
  limits.ch_temp_threshold_low = 14;
  limits.tw_min = 2;
  limits.tw_max = 30;
  expectBasicChallenge(exchange(buildRequest(
      "POST", "/api/v1/limits/set", std::string(),
      encodeProto(limits, domopool_Limits_fields),
      "application/octet-stream")));

  require(totalSideEffects() == 0,
          "unauthenticated body callback performed a side effect");

  // POST policy denial through real requests for every sensitive POST route.
  config.network.allow_post = false;
  handleNetwork(config);
  for (const Route &route : SENSITIVE_ROUTES) {
    if (std::strcmp(route.method, "POST") != 0) {
      continue;
    }
    std::string response =
        exchange(buildRequest(route.method, route.path, basicHeader()));
    expectForbidden(response);
    require(totalSideEffects() == 0,
            "denied POST production route performed a side effect");
  }
  expectForbidden(exchange(buildRequest(
      "POST", "/ui/upload", basicHeader(),
      uploadBody, "multipart/form-data; boundary=" + boundary)));
  expectForbidden(exchange(buildRequest(
      "POST", "/api/v1/relay", basicHeader(),
      encodeProto(relay, domopool_Relay_fields),
      "application/octet-stream")));
  require(totalSideEffects() == 0,
          "denied POST body/upload callback performed a side effect");

  // Policy disables POST only; authenticated GET remains allowed.
  std::string getResponse =
      exchange(buildRequest("GET", "/api/v1/config", basicHeader()));
  require(startsWith(getResponse, "HTTP/1.1 200 OK\r\n"),
          "authenticated GET should succeed while POST is disabled");
  expectBasicChallenge(
      exchange(buildRequest("GET", "/api/v1/config")));

  // Re-enable POST and verify authenticated callbacks still run.
  config.network.allow_post = true;
  handleNetwork(config);

  std::string disableResponse = exchange(
      buildRequest("POST", "/api/v1/auto/disable", basicHeader()));
  require(startsWith(disableResponse, "HTTP/1.1 200 OK\r\n"),
          "authenticated disable route should succeed");
  require(hostUnsetRelayAutoCalls == 0,
          "authenticated disable route ran before the command queue drained");
  handleNetwork(config);
  require(hostUnsetRelayAutoCalls == 1,
          "drained disable command did not run exactly once");

  std::string relayResponse = exchange(buildRequest(
      "POST", "/api/v1/relay", basicHeader(),
      encodeProto(relay, domopool_Relay_fields),
      "application/octet-stream"));
  require(startsWith(relayResponse, "HTTP/1.1 200 OK\r\n"),
          "authenticated relay body callback should succeed");
  require(hostStartRelayCalls == 0,
          "authenticated relay body callback ran before the command queue drained");
  handleNetwork(config);
  require(hostStartRelayCalls == 1,
          "drained relay command did not run exactly once");

  std::string uploadOk = exchange(buildRequest(
      "POST", "/ui/upload", basicHeader(),
      uploadBody, "multipart/form-data; boundary=" + boundary));
  require(startsWith(uploadOk, "HTTP/1.1 200 OK\r\n"),
          "authenticated upload should succeed");
  require(hostSpiiffsOpenCalls == 1,
          "authenticated upload callback should open SPIFFS once");
  require(hostSpiiffsWritten == uploadData.size(),
          "authenticated upload should write all bytes to the in-memory file");
  require(hostSpiiffsCloseCallsBeforeReset == 1,
          "authenticated upload should close the in-memory file once before request reset");

  // Keep a distinct open-failure case: null handles must never produce the
  // authenticated success response above.
  hostSpiiffsOpenCalls = 0;
  hostSpiiffsCloseCalls = 0;
  hostSpiiffsWritten = 0;
  hostSpiiffsNullOpen = true;
  std::string uploadOpenFailure = exchange(buildRequest(
      "POST", "/ui/upload", basicHeader(),
      uploadBody, "multipart/form-data; boundary=" + boundary));
  require(startsWith(uploadOpenFailure, "HTTP/1.1 500 Internal Server Error\r\n"),
          "null SPIFFS handle should return 500");
  require(hostSpiiffsOpenCalls == 1,
          "null-open upload should attempt one SPIFFS open");
  require(hostSpiiffsWritten == 0,
          "null SPIFFS handle must not write upload data");
  hostSpiiffsNullOpen = false;

  std::printf("OK: production route callback authorization tests passed\n");
  return 0;
}
