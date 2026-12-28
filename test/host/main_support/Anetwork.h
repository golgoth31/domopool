#pragma once

#include <domopool.pb.h>

void setOtaPassword(const char *password);
void restartNetwork(const char *ssid, const char *password, domopool_Config &config);
void handleNetwork(domopool_Config &config);
void sendMetricsMqtt(domopool_Config &config);
void sendStatesMqtt(domopool_Config &config);
void sendAlarmsMqtt(domopool_Config &config);
void sendTempsMqtt(domopool_Config &config);
