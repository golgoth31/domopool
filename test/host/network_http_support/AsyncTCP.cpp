#include "AsyncTCP.h"

AsyncClient::AsyncClient() = default;
AsyncClient::~AsyncClient() = default;

void AsyncClient::onConnect(AcConnectHandler cb, void *arg) {
  (void)cb;
  (void)arg;
}

void AsyncClient::onDisconnect(AcConnectHandler cb, void *arg) {
  _disconnectCb = std::move(cb);
  _disconnectArg = arg;
}

void AsyncClient::onAck(AcAckHandler cb, void *arg) {
  (void)cb;
  (void)arg;
}

void AsyncClient::onError(AcErrorHandler cb, void *arg) {
  (void)cb;
  (void)arg;
}

void AsyncClient::onData(AcDataHandler cb, void *arg) {
  _dataCb = std::move(cb);
  _dataArg = arg;
}

void AsyncClient::onTimeout(AcTimeoutHandler cb, void *arg) {
  (void)cb;
  (void)arg;
}

void AsyncClient::onPoll(AcConnectHandler cb, void *arg) {
  _pollCb = std::move(cb);
  _pollArg = arg;
}

size_t AsyncClient::add(const char *data, size_t size, uint8_t apiflags) {
  (void)apiflags;
  if (!data || !size) {
    return 0;
  }
  _output.append(data, size);
  ++_writes;
  return size;
}

size_t AsyncClient::write(const char *data, size_t size, uint8_t apiflags) {
  (void)apiflags;
  if (!data || !size) {
    return 0;
  }
  _output.append(data, size);
  ++_writes;
  return size;
}

size_t AsyncClient::write(const char *data) {
  return data ? write(data, std::strlen(data)) : 0;
}

bool AsyncClient::send() { return true; }

void AsyncClient::notifyDisconnect() {
  if (_disconnectNotified) {
    return;
  }
  _disconnectNotified = true;
  AcConnectHandler callback = _disconnectCb;
  void *arg = _disconnectArg;
  if (callback) {
    callback(arg, this);
  }
}

void AsyncClient::close(bool now) {
  (void)now;
  _closed = true;
  notifyDisconnect();
}

void AsyncClient::stop() {
  _closed = true;
  notifyDisconnect();
}

void AsyncClient::abort() {
  _closed = true;
  notifyDisconnect();
}

bool AsyncClient::free() { return _closed; }
bool AsyncClient::canSend() const { return true; }
size_t AsyncClient::space() const { return 65536; }
void AsyncClient::setRxTimeout(uint32_t timeout) { _rxTimeout = timeout; }
void AsyncClient::setNoDelay(bool nodelay) { (void)nodelay; }
const char *AsyncClient::stateToString() const { return "ESTABLISHED"; }
IPAddress AsyncClient::remoteIP() const { return IPAddress(); }
uint16_t AsyncClient::remotePort() const { return 12345; }
IPAddress AsyncClient::localIP() const { return IPAddress(); }
uint16_t AsyncClient::localPort() const { return 80; }
uint8_t AsyncClient::state() const { return ESTABLISHED; }
bool AsyncClient::connected() const { return !_closed; }

void AsyncClient::feed(const char *data, size_t len) {
  if (_dataCb) {
    _dataCb(_dataArg, this, const_cast<char *>(data), len);
  }
}

AsyncServer::AsyncServer(uint16_t port) : _port(port) {}
AsyncServer::~AsyncServer() = default;

void AsyncServer::onClient(AcConnectHandler cb, void *arg) {
  _clientCb = std::move(cb);
  _clientArg = arg;
}

void AsyncServer::begin() {}
void AsyncServer::end() {}
void AsyncServer::setNoDelay(bool nodelay) { (void)nodelay; }
uint8_t AsyncServer::status() const { return CLOSED; }
