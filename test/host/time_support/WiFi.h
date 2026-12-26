#pragma once

#include <ctime>

extern bool hostGetLocalTimeResult;
extern std::tm hostLocalTime;

inline bool getLocalTime(std::tm *value)
{
    if (!hostGetLocalTimeResult)
    {
        return false;
    }
    *value = hostLocalTime;
    return true;
}

inline void configTime(long, int, const char *) {}
