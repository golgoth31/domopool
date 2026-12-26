#include <Arduino.h>
#include <FS.h>
#include <SPIFFS.h>

#include <Aconfig.h>
#include <Adisplay.h>
#include <Asensors.h>
#include <ArduinoOTA.h>
#include <WiFi.h>

WiFiClassStub WiFi;
ArduinoOTAStub ArduinoOTA;
SPIFFSClass SPIFFS;

int hostSpiiffsOpenCalls = 0;
int hostSpiiffsRenameCalls = 0;
int hostSpiiffsRemoveCalls = 0;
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

size_t hostSerializeJsonWritten = 2;
const char *hostSerializeJsonPayload = "{}";

size_t serializeJson(JsonDocument &, char *output, size_t capacity) {
  if (capacity != 0) {
    std::snprintf(output, capacity, "%s", hostSerializeJsonPayload);
  }
  return hostSerializeJsonWritten;
}
void formatCurrentTime(char *, size_t) {}

void saveConfiguration(domopool_Config &) { ++hostSaveConfigurationCalls; }
bool configNeedsReload() { return false; }
void pref2config(domopool_Config &) {}
bool stopRelay(const int8_t) {
  ++hostStopRelayCalls;
  return true;
}
bool startRelay(const int8_t, uint32_t) {
  ++hostStartRelayCalls;
  return true;
}
void setPumpTime(const int8_t) { ++hostSetPumpTimeCalls; }
void unsetRelayAuto() { ++hostUnsetRelayAutoCalls; }
void startMqtt() { ++hostStartMqttCalls; }
void stopMqtt() { ++hostStopMqttCalls; }
void setMqtt(String) { ++hostSetMqttCalls; }
bool hostResetConfigResult = true;
bool resetConfig() {
  ++hostResetConfigCalls;
  return hostResetConfigResult;
}
void reboot() { ++hostRebootCalls; }
void setWP(domopool_AnalogSensor &) { ++hostSetWPCalls; }
void enableWP() { ++hostEnableWPCalls; }
void disableWP() { ++hostDisableWPCalls; }
void setADC(domopool_Sensors &) { ++hostSetADCCalls; }
void setLimits(domopool_Limits &) { ++hostSetLimitsCalls; }
void alarms2doc(domopool_Config &, JsonDocument &) {}
void metrics2doc(domopool_Config &, JsonDocument &) {}
void states2doc(domopool_Config &, JsonDocument &) {}
void temps2doc(domopool_Config &, JsonDocument &) {}

void resetSensorsTempAddr(domopool_Config &) { ++hostResetSensorsTempAddrCalls; }
int hostDisplayProgressCalls = 0;
int hostDisplayProgressPercent = -1;

void displayProgressBarText(String, uint32_t) {}
void displayProgressBar(int percent, uint32_t) {
  ++hostDisplayProgressCalls;
  hostDisplayProgressPercent = percent;
}

extern "C" const char *esp_get_idf_version() { return "host-test"; }
