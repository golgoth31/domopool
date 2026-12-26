#include <ESPAsyncWebServer.h>
#include <SPIFFS.h>

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

#include "Anetwork.h"
#include "Aconfig.h"

bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;

extern AsyncWebServer server;
void startServer(domopool_Config &config);
void handleUploadUi(AsyncWebServerRequest *request, String filename,
                    size_t index, uint8_t *data, size_t len, bool final);

namespace {

const char *BASIC_VALID = "Basic ZG9tb3Bvb2w6c2VjcmV0";
const char *BOUNDARY = "hostuploadboundary";

int failures = 0;

void require(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
  }
}

int statusCode(const std::string &response) {
  require(response.size() >= 12 && response.compare(0, 5, "HTTP/") == 0,
          "missing HTTP response");
  return std::atoi(response.substr(9, 3).c_str());
}

bool endsWith(const std::string &value, const std::string &suffix) {
  return value.size() >= suffix.size() &&
         value.compare(value.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string buildRequest(const std::string &body) {
  std::string request = "POST /ui/upload HTTP/1.1\r\n";
  request += "Host: domopool.local\r\n";
  request += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  request += "Authorization: " + std::string(BASIC_VALID) + "\r\n";
  request += "Content-Type: multipart/form-data; boundary=" +
             std::string(BOUNDARY) + "\r\n";
  request += "Connection: close\r\n\r\n";
  request += body;
  return request;
}

std::string multipartBody(const std::string &filename, const std::string &data) {
  std::string body = "--" + std::string(BOUNDARY) + "\r\n";
  body += "Content-Disposition: form-data; name=\"fw\"; filename=\"" +
          filename + "\"\r\n";
  body += "Content-Type: application/octet-stream\r\n\r\n";
  body += data;
  body += "\r\n--" + std::string(BOUNDARY) + "--\r\n";
  return body;
}

std::string exchange(const std::string &body) {
  AsyncClient *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, client);
  require(static_cast<bool>(request), "request factory returned null");
  std::string raw = buildRequest(body);
  client->feed(raw.data(), raw.size());
  std::string response = client->output();
  client->close();
  request.reset();
  return response;
}

void resetFile() {
  hostSpiiffsOpenCalls = 0;
  hostSpiiffsNullOpen = false;
  hostSpiiffsWriteMode = 0;
  hostSpiiffsCloseCalls = 0;
  hostSpiiffsWritten = 0;
}

std::string upload(const std::string &filename, const std::string &data) {
  resetFile();
  return exchange(multipartBody(filename, data));
}

std::shared_ptr<AsyncWebServerRequest> directRequest(AsyncClient **client) {
  *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, *client);
  require(static_cast<bool>(request), "direct request factory returned null");
  return request;
}

} // namespace

int main() {
  domopool_Config config = domopool_Config_init_default;
  config.network.allow_post = true;
  startServer(config);
  setOtaPassword("secret");
  handleNetwork(config);

  const std::string payload = "firmware-data";
  std::string response = upload("fw.bin", payload);
  require(statusCode(response) == 200, "valid upload should return 200");
  require(endsWith(response, "\r\n\r\nOK"), "valid upload should preserve OK body");
  require(hostSpiiffsOpenCalls == 1, "valid upload should open once");
  require(hostSpiiffsWritten == payload.size(), "valid upload should write all bytes");
  require(hostSpiiffsCloseCalls == 1, "valid upload should close before success");

  response = upload("../fw.bin", payload);
  require(statusCode(response) == 400, "parent traversal should return 400");
  require(hostSpiiffsOpenCalls == 0, "invalid name must not open SPIFFS");
  require(hostSpiiffsWritten == 0, "invalid name must not write");

  resetFile();
  hostSpiiffsNullOpen = true;
  response = exchange(multipartBody("fw.bin", payload));
  require(statusCode(response) == 500, "null open handle should return 500");
  require(hostSpiiffsOpenCalls == 1, "null-open fixture should attempt one open");
  require(hostSpiiffsWritten == 0, "null open handle must not write");

  response = upload("fw.bin", "");
  require(statusCode(response) == 400, "empty upload should return 400");
  require(hostSpiiffsCloseCalls == 1, "empty upload should close its file");
  require(hostSpiiffsWritten == 0, "empty upload should not write");

  resetFile();
  hostSpiiffsWriteMode = 1;
  response = exchange(multipartBody("fw.bin", payload));
  require(statusCode(response) == 500, "zero-byte write should return 500");
  require(hostSpiiffsCloseCalls == 1, "failed write should close its file");

  resetFile();
  hostSpiiffsWriteMode = 2;
  response = exchange(multipartBody("fw.bin", payload));
  require(statusCode(response) == 500, "partial write should return 500");
  require(hostSpiiffsWritten == payload.size() - 1,
          "partial-write fixture should accept a strict prefix");
  require(hostSpiiffsCloseCalls == 1, "partial write should close its file");

  resetFile();
  hostSpiiffsWriteMode = 1;
  response = exchange(multipartBody("fw.bin", std::string(4096, 'x')));
  require(statusCode(response) == 500,
          "later chunks must not replace an earlier write failure");

  const std::string maximum(1024 * 1024, 'm');
  response = upload("fw.bin", maximum);
  require(statusCode(response) == 200, "exactly 1 MiB should return 200");
  require(hostSpiiffsWritten == maximum.size(), "exactly 1 MiB should be written");

  response = upload("fw.bin", maximum + "x");
  require(statusCode(response) == 413, "1 MiB plus one byte should return 413");
  require(hostSpiiffsWritten <= maximum.size(),
          "oversize upload must not write beyond 1 MiB");
  require(hostSpiiffsCloseCalls == 1, "oversize upload should close its file");

  resetFile();
  const std::string fieldBody =
      "--hostuploadboundary\r\n"
      "Content-Disposition: form-data; name=\"note\"\r\n\r\n"
      "value\r\n"
      "--hostuploadboundary--\r\n";
  response = exchange(fieldBody);
  require(statusCode(response) == 400, "request without a file should return 400");
  require(hostSpiiffsOpenCalls == 0, "request without a file should not open SPIFFS");

  resetFile();
  AsyncClient *directClient = nullptr;
  std::shared_ptr<AsyncWebServerRequest> direct = directRequest(&directClient);
  uint8_t bytes[] = {1, 2, 3};
  handleUploadUi(direct.get(), "fw.bin", 0, bytes, 1, false);
  handleUploadUi(direct.get(), "fw.bin", std::numeric_limits<size_t>::max() - 1,
                 bytes, 3, false);
  require(direct->getResponse() != nullptr && direct->getResponse()->code() == 413,
          "overflowed cumulative size should return 413");
  require(hostSpiiffsWritten == 1, "overflowed chunk must not be written");
  directClient->close();
  direct.reset();

  if (failures == 0) {
    std::printf("OK: production upload validation runtime tests passed\n");
  }
  return failures == 0 ? 0 : 1;
}
