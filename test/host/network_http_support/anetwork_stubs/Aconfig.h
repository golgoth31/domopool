#pragma once
#include <Arduino.h>
#include <domopool.pb.h>

class JsonDocument {};

extern int hostSaveConfigurationCalls;
extern int hostStartRelayCalls;
extern int hostStopRelayCalls;
extern int hostSetPumpTimeCalls;
extern int hostUnsetRelayAutoCalls;
extern int hostStartMqttCalls;
extern int hostStopMqttCalls;
extern int hostSetMqttCalls;
extern int hostResetConfigCalls;
extern int hostRebootCalls;
extern int hostSetWPCalls;
extern int hostEnableWPCalls;
extern int hostDisableWPCalls;
extern int hostSetADCCalls;
extern int hostSetLimitsCalls;
extern int hostResetSensorsTempAddrCalls;

extern size_t hostSerializeJsonWritten;
extern const char *hostSerializeJsonPayload;

size_t serializeJson(JsonDocument &, char *, size_t);
void formatCurrentTime(char *buf, size_t len);

void saveConfiguration(domopool_Config &config);
bool configNeedsReload();
void pref2config(domopool_Config &config);
bool stopRelay(const int8_t p);
bool startRelay(const int8_t p, uint32_t duration);
void setPumpTime(const int8_t p);
void unsetRelayAuto();
void startMqtt();
void stopMqtt();
void setMqtt(String server);
extern bool hostResetConfigResult;
bool resetConfig();
void reboot();
void setWP(domopool_AnalogSensor &analog);
void enableWP();
void disableWP();
void setADC(domopool_Sensors &sens);
void setLimits(domopool_Limits &limits);
void alarms2doc(domopool_Config &config, JsonDocument &doc);
void metrics2doc(domopool_Config &config, JsonDocument &doc);
void states2doc(domopool_Config &config, JsonDocument &doc);
void temps2doc(domopool_Config &config, JsonDocument &doc);
