#pragma once

// Minimal host-side Arduino compatibility layer used only to compile the real
// ESPAsyncWebServer sources for the network runtime integration test. The
// String/Print/Stream implementation comes from the installed ESP32 Arduino
// core and is copied by the test runner before compilation.

#include <cmath>
#include <cstddef>
#include <stdarg.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#ifndef ARDUINO
#define ARDUINO 10813
#endif
#ifndef HOST
#define HOST 1
#endif
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef PGM_P
#define PGM_P const char *
#endif
#ifndef PSTR
#define PSTR(s) (s)
#endif
#ifndef sprintf_P
#define sprintf_P sprintf
#endif
#ifndef snprintf_P
#define snprintf_P snprintf
#endif
#ifndef strlen_P
#define strlen_P strlen
#endif
#ifndef strcpy_P
#define strcpy_P strcpy
#endif

#include <WString.h>
#include <Print.h>
#include <Stream.h>

using String = ::String;

using byte = uint8_t;
using boolean = bool;
using pin_size_t = uint8_t;
using PinMode = uint8_t;
using PinStatus = uint8_t;

#define INPUT 0
#define OUTPUT 1
#define HIGH 1
#define LOW 0
#define DEC 10
#define HEX 16

inline unsigned long hostMillis = 0;
inline unsigned long millis() { return hostMillis; }
inline unsigned long micros() { return 0; }
inline void delay(unsigned long) {}
inline long random(long max) { return max > 0 ? 0 : 0; }

struct SerialStub {
  template <typename T> size_t print(const T &) { return 0; }
  template <typename T> size_t println(const T &) { return 0; }
  size_t println() { return 0; }
  size_t printf(const char *, ...) { return 0; }
};
extern SerialStub Serial;
