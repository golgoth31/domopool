#include <Arduino.h>
#include <ArduinoOTA.h>
#include <SPIFFS.h>
#include <WiFi.h>

#include <cstdio>

#include "Anetwork.h"

bool hostSpiiffsNullOpen = false;
int hostSpiiffsWriteMode = 0;
int hostSpiiffsCloseCalls = 0;
size_t hostSpiiffsWritten = 0;

extern int hostDisplayProgressCalls;
extern int hostDisplayProgressPercent;
extern int8_t OTAdot;

void startOTA();

namespace {

int failures = 0;

void expect(bool condition, const char *message) {
  if (!condition) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    ++failures;
  }
}

void resetOta() { ArduinoOTA = ArduinoOTAStub(); }

void testOtaPasswordFailClosed() {
  resetOta();
  setOtaPassword(nullptr);
  startOTA();
  expect(ArduinoOTA.beginCalls == 0, "null password must not begin OTA");
  expect(ArduinoOTA.setHostnameCalls == 0,
         "null password must return before OTA setup");

  resetOta();
  setOtaPassword("");
  startOTA();
  expect(ArduinoOTA.beginCalls == 0, "empty password must not begin OTA");
  expect(ArduinoOTA.setHostnameCalls == 0,
         "empty password must return before OTA setup");
}

void testOtaCallbacks() {
  resetOta();
  hostDisplayProgressCalls = 0;
  hostDisplayProgressPercent = -1;
  setOtaPassword("secret");
  startOTA();

  expect(ArduinoOTA.beginCalls == 1, "configured password must begin OTA");
  expect(ArduinoOTA.setPasswordCalls == 1 && ArduinoOTA.password == "secret",
         "configured password must be applied");
  expect(ArduinoOTA.startCallback && ArduinoOTA.endCallback &&
             ArduinoOTA.progressCallback && ArduinoOTA.errorCallback,
         "configured OTA must register all callbacks");

  ArduinoOTA.progressCallback(49, 250);
  expect(hostDisplayProgressCalls == 1 && hostDisplayProgressPercent == 19,
         "OTA progress must use bounded otaPercent calculation");

  // The shared AsyncTCP transport has no begin/end counters. The runner checks
  // the real callbacks' server.begin() ordering; execute them here as smoke
  // coverage and retain the observable onEnd state reset.
  OTAdot = 5;
  ArduinoOTA.endCallback();
  expect(OTAdot == 0, "OTA success must reset the progress indicator");
  ArduinoOTA.errorCallback(OTA_AUTH_ERROR);
}

void resetNetworkFixture(bool mountResult) {
  SPIFFS.beginCalls = 0;
  SPIFFS.lastFormat = false;
  SPIFFS.beginResult = mountResult;
  WiFi.beginCalls = 0;
  resetOta();
  setOtaPassword(nullptr);
}

void testSpiffsMount() {
  domopool_Config config = {};

  resetNetworkFixture(false);
  setOtaPassword("secret");
  bool result = startNetwork("ssid", "password", config);
  expect(result, "SPIFFS mount failure must not fail startNetwork");
  expect(SPIFFS.beginCalls == 1, "startNetwork must attempt one SPIFFS mount");
  expect(!SPIFFS.lastFormat, "SPIFFS mount must not implicitly format");
  expect(WiFi.beginCalls == 1, "SPIFFS mount failure must keep WiFi available");
  expect(ArduinoOTA.beginCalls == 1, "SPIFFS mount failure must keep OTA available");

  resetNetworkFixture(true);
  SPIFFS.resetFiles();
  SPIFFS.seedFile("/index.html~", "old");
  SPIFFS.seedFile("/bundle.js", "new");
  SPIFFS.seedFile("/bundle.js~", "old");
  SPIFFS.seedFile("/.upload-1.tmp", "partial");
  result = startNetwork("ssid", "password", config);
  expect(result, "successful SPIFFS mount and WiFi connection must succeed");
  expect(SPIFFS.beginCalls == 1 && !SPIFFS.lastFormat,
         "successful mount must also disable implicit formatting");
  expect(WiFi.beginCalls == 1, "successful mount must continue to WiFi");
  expect(SPIFFS.fileContents("/index.html") == "old",
         "a destination lost between both renames must be restored");
  expect(SPIFFS.fileContents("/bundle.js") == "new",
         "a completed upload must win over its backup");
  expect(SPIFFS.fileCount() == 2, "interrupted uploads must leave nothing behind");
  expect(ArduinoOTA.beginCalls == 0,
         "network start without a password must not begin OTA");
}

void testCheckIP() {
  expect(checkIP("192.168.1.20"), "valid four-octet IP must be accepted");
  expect(checkIP("0.0.0.0"), "zero octets must be accepted");
  expect(!checkIP("1..2.3"), "an empty octet must not satisfy four assignments");
  expect(!checkIP("1.2.3"), "three octets must be rejected");
}

}  // namespace

int main() {
  testOtaPasswordFailClosed();
  testOtaCallbacks();
  testSpiffsMount();
  testCheckIP();

  if (failures != 0) {
    std::fprintf(stderr, "FAIL: %d production OTA/SPIFFS/IP assertions failed\n",
                 failures);
    return 1;
  }
  std::puts("OK: production OTA, SPIFFS, and IP tests passed");
  return 0;
}
