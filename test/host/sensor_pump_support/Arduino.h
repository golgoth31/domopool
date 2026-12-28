#pragma once

#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <string>

using boolean = bool;
using byte = uint8_t;
using uint = unsigned int;

#define F(value) value
#define HEX 16
#define OUTPUT 1
#define HIGH 1
#define LOW 0

class String {
public:
    String() = default;
    String(const char *initial) : value(initial) {}

    String &operator=(const char *newValue)
    {
        value = newValue;
        return *this;
    }

    String &operator=(int newValue)
    {
        value = std::to_string(newValue);
        return *this;
    }

    void concat(const char *suffix) { value += suffix; }
    void concat(int suffix) { value += std::to_string(suffix); }
    const char *c_str() const { return value.c_str(); }

private:
    std::string value;
};

class SerialStub {
public:
    void begin(unsigned long) {}
    explicit operator bool() const { return true; }

    template <typename T>
    void print(const T &) {}

    template <typename T>
    void print(const T &, int) {}

    template <typename T>
    void println(const T &) {}

    void println() {}
};

extern SerialStub Serial;

void pinMode(int pin, int mode);
void digitalWrite(int pin, int value);
void delay(unsigned long milliseconds);
