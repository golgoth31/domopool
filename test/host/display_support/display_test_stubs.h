#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

using boolean = bool;

class String
{
public:
    String() = default;
    String(const char *initial) : value(initial) {}
    String(float number, int decimals)
    {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "%.*f", decimals, static_cast<double>(number));
        value = buffer;
    }

    String &operator=(const char *newValue)
    {
        value = newValue;
        return *this;
    }

    String &operator+=(const char *suffix)
    {
        value += suffix;
        return *this;
    }

    String &operator+=(char suffix)
    {
        value += suffix;
        return *this;
    }

    String &operator+=(float number)
    {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "%.2f", static_cast<double>(number));
        value += buffer;
        return *this;
    }

    const char *c_str() const { return value.c_str(); }

private:
    std::string value;
};

struct DrawCall
{
    std::string text;
    int x;
    int y;
};

class TFT_eSPI
{
public:
    std::vector<DrawCall> draws;

    void init() {}
    void setRotation(int) {}
    void setTouch(uint16_t *) {}
    void fillScreen(uint32_t) {}
    void fillRect(int, int, int, int, uint32_t) {}
    void fillRoundRect(int, int, int, int, int, uint32_t) {}
    void drawRect(int, int, int, int, uint32_t) {}
    void drawLine(int, int, int, int, uint32_t) {}
    void setTextColor(uint32_t) {}
    void setTextColor(uint32_t, uint32_t) {}
    void setTextSize(int) {}
    void setTextDatum(int) {}
    void setCursor(int, int) {}
    bool getTouch(uint16_t *, uint16_t *) { return false; }

    void drawString(const String &text, int x, int y, int = 1)
    {
        draws.push_back({text.c_str(), x, y});
    }

    void drawString(const char *text, int x, int y, int = 1)
    {
        draws.push_back({text, x, y});
    }

    void drawCentreString(const String &, int, int, int = 1) {}
    void drawRightString(const String &, int, int, int = 1) {}

    template <typename T>
    void println(const T &) {}
};

class TFT_eSPI_Button
{
};

class SerialStub
{
public:
    template <typename T>
    void print(const T &) {}

    template <typename T>
    void println(const T &) {}
};

static SerialStub Serial;

struct domopool_Limits
{
    uint32_t wp_min;
    uint32_t wp_max;
    float tw_min;
    float tw_max;
};

struct domopool_Metrics
{
    float tamb;
    float twater;
    float saved_twater;
    float ph;
    uint32_t wp;
};

struct domopool_States
{
    bool startup;
    bool filter_on;
    bool ph_on;
    bool ch_on;
    bool automatic;
    bool net_active;
    bool ntp;
    bool rtc;
    bool mqtt_connected;
    bool dynamic;
    bool half_day;
    bool full_day;
};

struct domopool_Alarms
{
    bool filter;
    bool ph;
    bool ch;
};

struct domopool_Global
{
    uint32_t ack_duration;
    double ack_tone;
    bool serial_out;
    bool display_startup;
};

struct domopool_AnalogSensor
{
    bool enabled;
    uint32_t v_accuracy;
};

struct domopool_Sensors
{
    domopool_AnalogSensor wp;
};

struct domopool_Network
{
    char ip[15];
};

struct domopool_Config
{
    domopool_Network network;
    domopool_Sensors sensors;
    domopool_Global global;
    domopool_Metrics metrics;
    domopool_States states;
    domopool_Alarms alarms;
    domopool_Limits limits;
};

enum domopool_Relay_names
{
    domopool_Relay_names_filter = 0,
    domopool_Relay_names_ch = 1
};

enum domopool_Pump_timing
{
    domopool_Pump_timing_dynamic = 0,
    domopool_Pump_timing_half_day = 1,
    domopool_Pump_timing_full_day = 2
};

bool stopRelay(const int8_t relay);
bool startRelay(const int8_t relay, uint32_t duration);
void setPumpTime(const int8_t timing);
void disableWP();
void enableWP();

int minute();
int day();
void formatDate(char *buffer, size_t size);
void formatTime(char *buffer, size_t size, bool seconds);

inline void ledcWriteTone(int, double) {}
inline void ledcAttach(int, double, int) {}
inline void delay(uint32_t) {}

#define TFT_BLACK 0x0000
#define TFT_WHITE 0xFFFF
#define TFT_RED 0xF800
#define TFT_GREEN 0x07E0
#define TFT_ORANGE 0xFDA0
#define TFT_CYAN 0x07FF
#define TFT_DARKCYAN 0x03EF
#define TFT_LIGHTGREY 0xD69A
#define TFT_GOLD 0xFEA0
#define MC_DATUM 0
#define CL_DATUM 1
