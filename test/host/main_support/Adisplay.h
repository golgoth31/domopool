#pragma once

#include <Arduino.h>
#include <domopool.pb.h>

#define TFT_CYAN 0

inline void initDisplay() {}
inline void displayPageMain(domopool_Config &) {}
inline void displayProgressBar(int, uint32_t) {}
inline void display2boot(String, domopool_Config &) {}
inline void displayRelay(domopool_Config &) {}
inline void displaySensors(domopool_Config &) {}
inline void displayDate(domopool_Config &) {}
inline void displayWifi(domopool_Config &, bool) {}
inline void displayServices(domopool_Config &) {}
inline void displayPressed(domopool_Config &) {}
