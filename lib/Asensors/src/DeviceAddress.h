#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

inline bool formatDeviceAddress(const uint8_t address[8], char *destination, size_t capacity)
{
    const int written = snprintf(destination, capacity,
                                 "%u.%u.%u.%u.%u.%u.%u.%u",
                                 static_cast<unsigned int>(address[0]),
                                 static_cast<unsigned int>(address[1]),
                                 static_cast<unsigned int>(address[2]),
                                 static_cast<unsigned int>(address[3]),
                                 static_cast<unsigned int>(address[4]),
                                 static_cast<unsigned int>(address[5]),
                                 static_cast<unsigned int>(address[6]),
                                 static_cast<unsigned int>(address[7]));
    return written >= 0 && static_cast<size_t>(written) < capacity;
}

inline bool storeDeviceAddress(const uint8_t address[8], char *destination, size_t capacity)
{
    char temporary[32];
    if (!formatDeviceAddress(address, temporary, sizeof(temporary)))
    {
        return false;
    }

    const size_t length = strlen(temporary);
    if (length >= capacity)
    {
        return false;
    }

    memcpy(destination, temporary, length + 1);
    return true;
}
