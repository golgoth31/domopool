#include <Arduino.h>
#include "stdlib_noniso.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
char *itoa(int val, char *s, int radix) {
  if (radix == 10) {
    std::snprintf(s, 32, "%d", val);
    return s;
  }
  return ltoa(val, s, radix);
}

char *ltoa(long val, char *s, int radix) {
  if (radix == 10) {
    std::snprintf(s, 32, "%ld", val);
    return s;
  }
  const char *digits = "0123456789abcdefghijklmnopqrstuvwxyz";
  char buf[65];
  int i = 0;
  unsigned long v = val < 0 ? static_cast<unsigned long>(-val)
                            : static_cast<unsigned long>(val);
  if (val < 0) {
    *s++ = '-';
  }
  do {
    buf[i++] = digits[v % radix];
    v /= radix;
  } while (v && i < 64);
  while (i) {
    *s++ = buf[--i];
  }
  *s = '\0';
  return s;
}

char *lltoa(long long val, char *s, int radix) {
  return ltoa(static_cast<long>(val), s, radix);
}

char *utoa(unsigned int val, char *s, int radix) {
  return ltoa(static_cast<long>(val), s, radix);
}

char *ultoa(unsigned long val, char *s, int radix) {
  return ltoa(static_cast<long>(val), s, radix);
}

char *ulltoa(unsigned long long val, char *s, int radix) {
  return ltoa(static_cast<long>(val), s, radix);
}

char *dtostrf(double val, signed int width, unsigned int prec, char *s) {
  std::snprintf(s, 64, "%*.*f", width, static_cast<int>(prec), val);
  return s;
}
}

SerialStub Serial;
