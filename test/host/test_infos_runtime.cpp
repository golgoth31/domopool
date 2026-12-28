#include <ESPAsyncWebServer.h>
#include <pb_decode.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "Anetwork.h"
#include "Aconfig.h"

extern const char *hostBoardName = "esp32dev";
extern const char *hostEspIdfVersion = "host-test";
extern const char *hostXtensaVersion = "xtensa";
extern const char *hostTftEspiVersion = "tft";
extern const char *hostDallastempVersion = "dallas";
extern const char *hostNanopbVersion = "nanopb";
extern const char *hostArduinojsonVersion = "json";

bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;

extern AsyncWebServer server;
void startServer(domopool_Config &config);

namespace {

int failures = 0;

void expect(bool condition, const std::string &message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message.c_str());
    ++failures;
  }
}

bool startsWith(const std::string &value, const std::string &prefix) {
  return value.size() >= prefix.size() &&
         value.compare(0, prefix.size(), prefix) == 0;
}

std::string exchangeInfos() {
  const std::string raw =
      "GET / HTTP/1.1\r\n"
      "Host: domopool.local\r\n"
      "Content-Length: 0\r\n"
      "Connection: close\r\n\r\n";
  AsyncClient *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, client);
  if (!request) {
    std::fprintf(stderr, "FAIL: request factory returned null\n");
    std::exit(2);
  }
  client->feed(raw.data(), raw.size());
  std::string response = client->output();
  client->close();
  request.reset();
  return response;
}

std::string responseBody(const std::string &response) {
  const size_t headerEnd = response.find("\r\n\r\n");
  expect(headerEnd != std::string::npos, "HTTP response has a header terminator");
  return headerEnd == std::string::npos ? std::string()
                                        : response.substr(headerEnd + 4);
}

void expectField(const char *actual, size_t capacity,
                 const std::string &expected, const std::string &name) {
  size_t length = 0;
  while (length < capacity && actual[length] != '\0') {
    ++length;
  }
  expect(length < capacity, name + " must be null-terminated within its field");
  if (length < capacity) {
    expect(std::string(actual, length) == expected,
           name + " value mismatch: expected [" + expected + "] but got [" +
               std::string(actual, length) + "]");
  }
}

void configureLongSource(const std::string &testCase, std::string &storage) {
  if (testCase == "board") {
    storage.assign(128, 'B');
    hostBoardName = storage.c_str();
  } else if (testCase == "esp_idf") {
    storage.assign(128, 'E');
    hostEspIdfVersion = storage.c_str();
  } else if (testCase == "xtensa") {
    storage.assign(10, 'X');
    hostXtensaVersion = storage.c_str();
  } else if (testCase == "tft_espi") {
    storage.assign(10, 'T');
    hostTftEspiVersion = storage.c_str();
  } else if (testCase == "dallastemp") {
    storage.assign(10, 'D');
    hostDallastempVersion = storage.c_str();
  } else if (testCase == "nanopb") {
    storage.assign(20, 'N');
    hostNanopbVersion = storage.c_str();
  } else if (testCase == "arduinojson") {
    storage.assign(10, 'J');
    hostArduinojsonVersion = storage.c_str();
  }
}

} // namespace

int main(int argc, char **argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: %s TEST_CASE\n", argv[0]);
    return 2;
  }
  const std::string testCase = argv[1];
  std::string longSource;
  configureLongSource(testCase, longSource);

  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = true;
  startServer(config);

  const std::string response = exchangeInfos();
  const std::string body = responseBody(response);
  if (testCase == "compile_reject") {
    expect(startsWith(response, "HTTP/1.1 400 "),
           "a 128-byte compile string must return HTTP 400");
    expect(body.empty(), "HTTP 400 compile rejection must have an empty body");
  } else {
    expect(startsWith(response, "HTTP/1.1 200 "),
           "infos request must return HTTP 200 for case " + testCase);
  }

  if (failures != 0 || testCase == "compile_reject") {
    if (failures == 0) {
      std::printf("OK: infos %s passed\n", testCase.c_str());
      return 0;
    }
    return 1;
  }

  domopool_Infos infos = domopool_Infos_init_default;
  pb_istream_t stream = pb_istream_from_buffer(
      reinterpret_cast<const pb_byte_t *>(body.data()), body.size());
  if (!pb_decode(&stream, domopool_Infos_fields, &infos)) {
    std::fprintf(stderr, "FAIL: infos protobuf decode failed: %s\n",
                 PB_GET_ERROR(&stream));
    return 1;
  }

  const std::string expectedCompile =
      testCase == "compile_accept"
          ? std::string(118, 'C') + " 12345678"
          : "date time";
  const std::string expectedBoard =
      testCase == "board" ? std::string(127, 'B') : "esp32dev";
  const std::string expectedDomopool =
      testCase == "domopool" ? std::string(19, 'D') : "dev";
  const std::string expectedEspIdf =
      testCase == "esp_idf" ? std::string(127, 'E') : "host-test";
  const std::string expectedXtensa =
      testCase == "xtensa" ? std::string(9, 'X') : "xtensa";
  const std::string expectedTft =
      testCase == "tft_espi" ? std::string(9, 'T') : "tft";
  const std::string expectedDallas =
      testCase == "dallastemp" ? std::string(9, 'D') : "dallas";
  const std::string expectedNanopb =
      testCase == "nanopb" ? std::string(19, 'N') : "nanopb";
  const std::string expectedArduinojson =
      testCase == "arduinojson" ? std::string(9, 'J') : "json";

  expectField(infos.compile, sizeof(infos.compile), expectedCompile, "compile");
  expectField(infos.board_name, sizeof(infos.board_name), expectedBoard,
              "board_name");
  expect(infos.has_versions, "infos must include versions");
  expectField(infos.versions.domopool, sizeof(infos.versions.domopool),
              expectedDomopool, "versions.domopool");
  expect(infos.versions.platformio == 0, "versions.platformio must remain zero");
  expectField(infos.versions.esp_idf, sizeof(infos.versions.esp_idf),
              expectedEspIdf, "versions.esp_idf");
  expectField(infos.versions.xtensa, sizeof(infos.versions.xtensa),
              expectedXtensa, "versions.xtensa");
  expectField(infos.versions.tft_espi, sizeof(infos.versions.tft_espi),
              expectedTft, "versions.tft_espi");
  expectField(infos.versions.dallastemp, sizeof(infos.versions.dallastemp),
              expectedDallas, "versions.dallastemp");
  expectField(infos.versions.ads1115, sizeof(infos.versions.ads1115), "0.6.2",
              "versions.ads1115");
  expectField(infos.versions.nanopb, sizeof(infos.versions.nanopb),
              expectedNanopb, "versions.nanopb");
  expectField(infos.versions.mqtt, sizeof(infos.versions.mqtt), "3.1.1",
              "versions.mqtt");
  expectField(infos.versions.arduinojson, sizeof(infos.versions.arduinojson),
              expectedArduinojson, "versions.arduinojson");

  if (failures != 0) {
    return 1;
  }
  std::printf("OK: infos %s passed\n", testCase.c_str());
  return 0;
}
