#pragma once

#include <stdint.h>
#include <time.h>

struct tmElements_t
{
    uint8_t Second;
    uint8_t Minute;
    uint8_t Hour;
    uint8_t Wday;
    uint8_t Day;
    uint8_t Month;
    uint8_t Year;
};

extern time_t hostNow;
extern time_t hostMakeTimeResult;
extern int hostMakeTimeCalls;
extern int hostSetTimeCalls;
extern tmElements_t hostLastMakeTime;
extern time_t (*hostSyncProvider)();

inline time_t now()
{
    return hostNow;
}

inline void setTime(time_t value)
{
    hostNow = value;
    ++hostSetTimeCalls;
}

inline time_t makeTime(const tmElements_t &value)
{
    hostLastMakeTime = value;
    ++hostMakeTimeCalls;
    return hostMakeTimeResult;
}

inline int hour() { return 4; }
inline int minute() { return 5; }
inline int second() { return 6; }
inline int day() { return 3; }
inline int month() { return 2; }
inline int year() { return 2001; }
inline int weekday() { return 1; }
inline const char *monthShortStr(int) { return "Feb"; }

inline void setSyncProvider(time_t (*provider)())
{
    hostSyncProvider = provider;
    // The real TimeLib synchronises immediately.
    const time_t value = provider();
    if (value != 0)
    {
        setTime(value);
    }
}
