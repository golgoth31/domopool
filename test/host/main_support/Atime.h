#pragma once

#include <Arduino.h>
#include <domopool.pb.h>

void initSystemTime(domopool_Config &config, int sda, int scl);
void setSytemTime(domopool_Config &config);
String printTime(bool seconds);
