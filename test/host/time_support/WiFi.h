#pragma once

#include <ctime>
#include <esp_sntp.h>

extern bool hostGetLocalTimeResult;
extern std::tm hostLocalTime;
extern long hostConfigTimeTimezone;
extern int hostConfigTimeDaylight;

inline bool getLocalTime(std::tm *value)
{
    if (!hostGetLocalTimeResult)
    {
        return false;
    }
    *value = hostLocalTime;
    return true;
}

inline void configTime(long timezone, int daylight, const char *)
{
    hostConfigTimeTimezone = timezone;
    hostConfigTimeDaylight = daylight;
    if (hostNtpAnswers && hostSntpCallback != nullptr)
    {
        hostSntpCallback(nullptr);
    }
}
