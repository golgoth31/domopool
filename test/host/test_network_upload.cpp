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
int hostSpiiffsCloseCallsBeforeReset = 0;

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

std::string multipartFilePart(const std::string &filename,
                              const std::string &data) {
  std::string part = "--" + std::string(BOUNDARY) + "\r\n";
  part += "Content-Disposition: form-data; name=\"fw\"; filename=\"" +
          filename + "\"\r\n";
  part += "Content-Type: application/octet-stream\r\n\r\n";
  part += data;
  part += "\r\n";
  return part;
}

std::string multipartBody(const std::string &filename, const std::string &data) {
  return multipartFilePart(filename, data) + "--" + BOUNDARY + "--\r\n";
}

std::string twoFileMultipartBody() {
  return multipartFilePart("first.bin", "first-data") +
         multipartFilePart("second.bin", "second-data") + "--" + BOUNDARY +
         "--\r\n";
}

std::string exchange(const std::string &body) {
  AsyncClient *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, client);
  require(static_cast<bool>(request), "request factory returned null");
  std::string raw = buildRequest(body);
  client->feed(raw.data(), raw.size());
  std::string response = client->output();
  hostSpiiffsCloseCallsBeforeReset = hostSpiiffsCloseCalls;
  client->close();
  request.reset();
  return response;
}

void resetFile() {
  hostSpiiffsOpenCalls = 0;
  hostSpiiffsNullOpen = false;
  hostSpiiffsWriteMode = 0;
  hostSpiiffsCloseCalls = 0;
  hostSpiiffsCloseCallsBeforeReset = 0;
  hostSpiiffsWritten = 0;
  hostSpiiffsRenameCalls = 0;
  hostSpiiffsRemoveCalls = 0;
  SPIFFS.resetFiles();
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
  require(hostSpiiffsCloseCallsBeforeReset == 1, "valid upload should close before success");
  require(SPIFFS.lastOpenPath != "/fw.bin",
          "valid upload must not truncate the destination before finalization");
  require(SPIFFS.lastOpenMode == "w", "temporary upload should be opened for writing");
  require(hostSpiiffsRenameCalls == 1, "valid upload should rename once");
  require(SPIFFS.fileContents("/fw.bin") == payload,
          "valid upload should atomically replace the destination");
  require(SPIFFS.fileCount() == 1, "successful rename should leave no temporary file");

  resetFile();
  response = exchange(twoFileMultipartBody());
  require(statusCode(response) == 400, "a second file part should return 400");
  require(hostSpiiffsOpenCalls == 1,
          "a second file part must be rejected before another SPIFFS open");
  require(hostSpiiffsRenameCalls == 1, "only the first file part may finalize");
  require(SPIFFS.fileContents("/first.bin") == "first-data",
          "the first file part should retain its completed contents");
  require(!SPIFFS.hasFile("/second.bin"),
          "the rejected second file part must not create a destination");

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
  require(hostSpiiffsRemoveCalls == 1, "null open should clean up its temporary path");
  require(SPIFFS.fileCount() == 0, "null open should leave no file behind");

  const std::string previous = "previous-good-file";
  const std::string replacement = "replacement-firmware-data";
  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  response = exchange(multipartBody("fw.bin", replacement));
  require(statusCode(response) == 200, "replacement upload should return 200");
  require(SPIFFS.fileContents("/fw.bin") == replacement,
          "replacement upload should install the new destination");
  require(hostSpiiffsRenameCalls == 2,
          "replacement upload should back up the old destination and rename the new one");
  require(hostSpiiffsRemoveCalls == 1,
          "replacement upload should remove its backup on success");
  require(SPIFFS.fileCount() == 1,
          "replacement upload should leave only the new destination");

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  SPIFFS.renameFilter = [](const std::string &from, const std::string &) {
    return from.find(".tmp") == std::string::npos;
  };
  response = exchange(multipartBody("fw.bin", replacement));
  require(statusCode(response) == 500,
          "failed destination rename should return 500");
  require(hostSpiiffsRenameCalls == 3,
          "failed destination rename should back up, fail, and restore");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "failed destination rename should restore the original destination");
  require(hostSpiiffsRemoveCalls == 1,
          "failed destination rename should remove the temporary upload");
  require(SPIFFS.fileCount() == 1,
          "failed destination rename should leave only the restored destination");

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  int failedRenameAttempts = 0;
  SPIFFS.renameFilter = [&failedRenameAttempts](const std::string &,
                                               const std::string &) {
    ++failedRenameAttempts;
    return failedRenameAttempts != 2 && failedRenameAttempts != 3;
  };
  AsyncClient *abortClient = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> aborted =
      AsyncWebServerRequest::create(&server, abortClient);
  require(static_cast<bool>(aborted), "abort request factory returned null");
  std::string abortRaw = buildRequest(multipartBody("fw.bin", replacement));
  abortClient->feed(abortRaw.data(), abortRaw.size());
  std::string abortResponse = abortClient->output();
  require(statusCode(abortResponse) == 500,
          "failed rollback should return 500 before disconnect");
  require(!SPIFFS.hasFile("/fw.bin") && SPIFFS.fileCount() == 1,
          "failed rollback should leave the original in its backup path");
  require(hostSpiiffsRemoveCalls == 1,
          "failed rollback should clean the temporary upload");
  SPIFFS.renameFilter = nullptr;
  abortClient->close();
  hostSpiiffsCloseCallsBeforeReset = hostSpiiffsCloseCalls;
  aborted.reset();
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "disconnect after backup creation should restore the original destination");
  require(SPIFFS.fileCount() == 1,
          "disconnect after backup creation should remove backup and temporary artifacts");
  require(hostSpiiffsRemoveCalls == 1,
          "disconnect rollback should not leave temporary artifacts to remove");

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  response = exchange(multipartBody("fw.bin", ""));
  require(statusCode(response) == 400, "empty upload should return 400");
  require(hostSpiiffsCloseCallsBeforeReset == 1, "empty upload should close its file");
  require(hostSpiiffsWritten == 0, "empty upload should not write");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "empty upload must preserve the previous destination");
  require(hostSpiiffsRenameCalls == 0, "empty upload must not rename");
  require(hostSpiiffsRemoveCalls == 1, "empty upload should remove its temporary file");
  require(SPIFFS.fileCount() == 1, "empty upload should leave only the destination");

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  hostSpiiffsWriteMode = 1;
  response = exchange(multipartBody("fw.bin", payload));
  require(statusCode(response) == 500, "zero-byte write should return 500");
  require(hostSpiiffsCloseCallsBeforeReset == 1, "failed write should close its file");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "zero-byte write must preserve the previous destination");
  require(hostSpiiffsRenameCalls == 0, "zero-byte write must not rename");
  require(hostSpiiffsRemoveCalls == 1, "zero-byte write should remove its temporary file");
  require(SPIFFS.fileCount() == 1, "zero-byte write should leave only the destination");

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  hostSpiiffsWriteMode = 2;
  response = exchange(multipartBody("fw.bin", payload));
  require(statusCode(response) == 500, "partial write should return 500");
  require(hostSpiiffsWritten == payload.size() - 1,
          "partial-write fixture should accept a strict prefix");
  require(hostSpiiffsCloseCallsBeforeReset == 1, "partial write should close its file");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "partial write must preserve the previous destination");
  require(hostSpiiffsRenameCalls == 0, "partial write must not rename");
  require(hostSpiiffsRemoveCalls == 1, "partial write should remove its temporary file");
  require(SPIFFS.fileCount() == 1, "partial write should leave only the destination");

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  SPIFFS.renameResult = false;
  response = exchange(multipartBody("fw.bin", payload));
  require(statusCode(response) == 500, "failed rename should return 500");
  require(hostSpiiffsRenameCalls == 1, "failed rename fixture should be attempted once");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "failed rename must preserve the previous destination");
  require(hostSpiiffsRemoveCalls == 1, "failed rename should remove its temporary file");
  require(SPIFFS.fileCount() == 1, "failed rename should leave only the destination");

  resetFile();
  hostSpiiffsWriteMode = 1;
  response = exchange(multipartBody("fw.bin", std::string(4096, 'x')));
  require(statusCode(response) == 500,
          "later chunks must not replace an earlier write failure");

  const std::string maximum(1024 * 1024, 'm');
  response = upload("fw.bin", maximum);
  require(statusCode(response) == 200, "exactly 1 MiB should return 200");
  require(hostSpiiffsWritten == maximum.size(), "exactly 1 MiB should be written");

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  response = exchange(multipartBody("fw.bin", maximum + "x"));
  require(statusCode(response) == 413, "1 MiB plus one byte should return 413");
  require(hostSpiiffsWritten <= maximum.size(),
          "oversize upload must not write beyond 1 MiB");
  require(hostSpiiffsCloseCallsBeforeReset == 1, "oversize upload should close its file");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "oversize upload must preserve the previous destination");
  require(hostSpiiffsRenameCalls == 0, "oversize upload must not rename");
  require(hostSpiiffsRemoveCalls == 1, "oversize upload should remove its temporary file");
  require(SPIFFS.fileCount() == 1, "oversize upload should leave only the destination");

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
  SPIFFS.seedFile("/fw.bin", previous);
  AsyncClient *directClient = nullptr;
  std::shared_ptr<AsyncWebServerRequest> direct = directRequest(&directClient);
  uint8_t bytes[] = {1, 2, 3};
  handleUploadUi(direct.get(), "fw.bin", 0, bytes, 1, false);
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "an in-progress upload must not truncate the previous destination");
  directClient->close();
  hostSpiiffsCloseCallsBeforeReset = hostSpiiffsCloseCalls;
  require(hostSpiiffsCloseCallsBeforeReset == 1,
          "disconnect should close the temporary file before request reset");
  require(hostSpiiffsRemoveCalls == 1,
          "disconnect should remove the temporary file before request reset");
  require(hostSpiiffsRenameCalls == 0, "aborted upload must not rename");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "aborted upload must preserve the previous destination");
  require(SPIFFS.fileCount() == 1, "aborted upload should leave only the destination");
  direct.reset();

  resetFile();
  SPIFFS.seedFile("/fw.bin", previous);
  directClient = nullptr;
  direct = directRequest(&directClient);
  handleUploadUi(direct.get(), "fw.bin", 0, bytes, 1, false);
  handleUploadUi(direct.get(), "fw.bin", std::numeric_limits<size_t>::max() - 1,
                 bytes, 3, false);
  require(direct->getResponse() != nullptr && direct->getResponse()->code() == 413,
          "overflowed cumulative size should return 413");
  require(hostSpiiffsWritten == 1, "overflowed chunk must not be written");
  require(SPIFFS.fileContents("/fw.bin") == previous,
          "overflowed upload must preserve the previous destination");
  require(hostSpiiffsRemoveCalls == 1, "overflow should remove its temporary file");
  hostSpiiffsCloseCallsBeforeReset = hostSpiiffsCloseCalls;
  directClient->close();
  direct.reset();
  require(hostSpiiffsCloseCallsBeforeReset == 1,
          "overflow should close its temporary file before request reset");

  resetFile();
  SPIFFS.seedFile("/from.bin", "from");
  SPIFFS.seedFile("/to.bin", "to");
  require(!SPIFFS.rename("/from.bin", "/to.bin"),
          "host SPIFFS must report a rename conflict for an existing destination");
  require(SPIFFS.fileContents("/from.bin") == "from" &&
              SPIFFS.fileContents("/to.bin") == "to",
          "conflicting rename must leave both files unchanged");

  if (failures == 0) {
    std::printf("OK: production upload validation runtime tests passed\n");
  }
  return failures == 0 ? 0 : 1;
}
