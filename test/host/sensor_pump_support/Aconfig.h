#pragma once

#include <Arduino.h>
#include <domopool.pb.h>

void disableWP();
void unsetForceCheck();
bool stopRelay(const int8_t relay);
