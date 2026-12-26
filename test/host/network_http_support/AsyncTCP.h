#pragma once

// Minimal in-memory AsyncTCP transport for the host runtime test. The real
// ESPAsyncWebServer request/response/route code runs against this test client;
// no server or HTTP parsing behavior is stubbed.

#include <Arduino.h>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>

class AsyncClient;
class AsyncServer;

#define ASYNC_WRITE_FLAG_COPY 0x01
#define ASYNC_WRITE_FLAG_MORE 0x02
#define TCP_MSS 1460

typedef std::function<void(void *, AsyncClient *)> AcConnectHandler;
typedef std::function<void(void *, AsyncClient *, size_t len, uint32_t time)> AcAckHandler;
typedef std::function<void(void *, AsyncClient *, int8_t error)> AcErrorHandler;
typedef std::function<void(void *, AsyncClient *, void *data, size_t len)> AcDataHandler;
typedef std::function<void(void *, AsyncClient *, uint32_t time)> AcTimeoutHandler;

enum tcp_state {
  CLOSED = 0,
  LISTEN = 1,
  SYN_SENT = 2,
  SYN_RCVD = 3,
  ESTABLISHED = 4,
  FIN_WAIT_1 = 5,
  FIN_WAIT_2 = 6,
  CLOSE_WAIT = 7,
  CLOSING = 8,
  LAST_ACK = 9,
  TIME_WAIT = 10
};

class IPAddress {
public:
  IPAddress() = default;
  String toString() const { return String("127.0.0.1"); }
  bool fromString(const char *) { return true; }
};

class AsyncClient {
public:
  AsyncClient();
  ~AsyncClient();

  void onConnect(AcConnectHandler cb, void *arg = nullptr);
  void onDisconnect(AcConnectHandler cb, void *arg = nullptr);
  void onAck(AcAckHandler cb, void *arg = nullptr);
  void onError(AcErrorHandler cb, void *arg = nullptr);
  void onData(AcDataHandler cb, void *arg = nullptr);
  void onTimeout(AcTimeoutHandler cb, void *arg = nullptr);
  void onPoll(AcConnectHandler cb, void *arg = nullptr);

  size_t add(const char *data, size_t size, uint8_t apiflags = 0);
  size_t write(const char *data, size_t size, uint8_t apiflags = 0);
  size_t write(const char *data);
  bool send();
  void close(bool now = false);
  void stop();
  void abort();
  bool free();
  bool canSend() const;
  size_t space() const;
  void setRxTimeout(uint32_t timeout);
  void setNoDelay(bool nodelay);
  const char *stateToString() const;
  IPAddress remoteIP() const;
  uint16_t remotePort() const;
  IPAddress localIP() const;
  uint16_t localPort() const;
  uint8_t state() const;
  bool connected() const;

  void feed(const char *data, size_t len);
  const std::string &output() const { return _output; }

private:
  void notifyDisconnect();

  AcDataHandler _dataCb;
  void *_dataArg = nullptr;
  AcConnectHandler _disconnectCb;
  void *_disconnectArg = nullptr;
  AcConnectHandler _pollCb;
  void *_pollArg = nullptr;
  std::string _output;
  bool _closed = false;
  bool _disconnectNotified = false;
  int _writes = 0;
  uint32_t _rxTimeout = 0;
};

class AsyncServer {
public:
  explicit AsyncServer(uint16_t port);
  ~AsyncServer();
  void onClient(AcConnectHandler cb, void *arg = nullptr);
  void begin();
  void end();
  void setNoDelay(bool nodelay);
  uint8_t status() const;

private:
  uint16_t _port;
  AcConnectHandler _clientCb;
  void *_clientArg = nullptr;
};
