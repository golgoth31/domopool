#include <ESPAsyncWebServer.h>
#include <pb_encode.h>

#include <cstdio>
#include <cstdlib>

#include "Anetwork.h"

bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;

extern AsyncWebServer server;
extern int hostStartRelayCalls;
void handleBodyRelay(AsyncWebServerRequest *request, uint8_t *data, size_t len,
                     size_t index, size_t total);

namespace {

void require(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::abort();
  }
}

std::shared_ptr<AsyncWebServerRequest> directRequest(AsyncClient **client) {
  *client = new AsyncClient();
  std::shared_ptr<AsyncWebServerRequest> request =
      AsyncWebServerRequest::create(&server, *client);
  require(static_cast<bool>(request), "request factory returned null");
  return request;
}

void finishRequest(std::shared_ptr<AsyncWebServerRequest> &request,
                   AsyncClient *client) {
  client->close();
  request.reset();
}

int responseCode(const std::shared_ptr<AsyncWebServerRequest> &request) {
  return request->getResponse() == nullptr ? 0 : request->getResponse()->code();
}

} // namespace

int main() {
  domopool_Config config = domopool_Config_init_default;
  domopool_Relay relay = domopool_Relay_init_default;
  relay.state = domopool_Relay_states_start;
  relay.relay = domopool_Relay_names_filter;
  relay.duration = 10;
  uint8_t encoded[256];
  pb_ostream_t stream = pb_ostream_from_buffer(encoded, sizeof(encoded));
  require(pb_encode(&stream, domopool_Relay_fields, &relay), "pb_encode failed");
  const size_t total = stream.bytes_written;
  const size_t split = total / 2;
  require(total > 2 && split > 0 && split < total, "invalid test fixture size");

  AsyncClient *client = nullptr;
  std::shared_ptr<AsyncWebServerRequest> request = directRequest(&client);
  handleBodyRelay(request.get(), encoded, split, 0, total);
  require(responseCode(request) == 0, "incomplete contiguous body produced a response");
  require(request->_tempObject != nullptr, "incomplete contiguous body was not retained");
  require(hostStartRelayCalls == 0, "incomplete contiguous body caused a side effect");
  handleBodyRelay(request.get(), encoded + split, total - split, split, total);
  require(responseCode(request) == 200, "contiguous chunks did not decode successfully");
  require(request->_tempObject == nullptr, "completed body was not freed and cleared");
  require(hostStartRelayCalls == 0,
          "valid contiguous body executed before the command queue drained");
  handleNetwork(config);
  require(hostStartRelayCalls == 1, "valid contiguous body did not execute exactly once");
  finishRequest(request, client);

  request = directRequest(&client);
  handleBodyRelay(request.get(), encoded + split, total - split, split, total);
  require(responseCode(request) == 400, "out-of-order first chunk did not return 400");
  require(request->_tempObject == nullptr, "out-of-order first chunk allocated storage");
  handleBodyRelay(request.get(), encoded, split, 0, total);
  handleBodyRelay(request.get(), encoded + split, total - split, split, total);
  require(responseCode(request) == 400, "later chunks replaced the out-of-order error");
  require(request->_tempObject == nullptr, "rejected request retained storage");
  handleNetwork(config);
  require(hostStartRelayCalls == 1, "out-of-order chunks caused a side effect");
  finishRequest(request, client);

  request = directRequest(&client);
  handleBodyRelay(request.get(), encoded, 1, 0, total);
  require(responseCode(request) == 0, "first byte of gap fixture produced a response");
  handleBodyRelay(request.get(), encoded + total - 1, 1, total - 1, total);
  require(responseCode(request) == 400, "gapped chunks did not return 400");
  require(request->_tempObject == nullptr, "gapped chunks did not free storage");
  handleNetwork(config);
  require(hostStartRelayCalls == 1, "gapped chunks reached protobuf decode or a side effect");
  finishRequest(request, client);

  request = directRequest(&client);
  handleBodyRelay(request.get(), encoded, 1, 0, 513);
  require(responseCode(request) == 400, "oversized body did not return 400");
  require(request->_tempObject == nullptr, "oversized body retained storage");
  handleNetwork(config);
  require(hostStartRelayCalls == 1, "oversized body caused a side effect");
  finishRequest(request, client);

  request = directRequest(&client);
  handleBodyRelay(request.get(), encoded, 0, 0, 0);
  require(responseCode(request) == 400, "empty body did not return 400");
  require(request->_tempObject == nullptr, "empty body retained storage");
  handleNetwork(config);
  require(hostStartRelayCalls == 1, "empty body caused a side effect");
  finishRequest(request, client);

  request = directRequest(&client);
  handleBodyRelay(request.get(), encoded, split, 0, total);
  require(request->_tempObject != nullptr, "abort fixture did not retain partial storage");
  finishRequest(request, client);
  handleNetwork(config);
  require(hostStartRelayCalls == 1, "aborted partial body caused a side effect");

  std::printf("OK: production protobuf fragmentation runtime tests passed\n");
  return 0;
}
