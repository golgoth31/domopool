#pragma once

#include <sys/time.h>

using sntp_sync_time_cb_t = void (*)(struct timeval *);
extern sntp_sync_time_cb_t hostSntpCallback;
// Result of the SNTP exchange that configTime() starts.
extern bool hostNtpAnswers;

inline void sntp_set_time_sync_notification_cb(sntp_sync_time_cb_t callback)
{
    hostSntpCallback = callback;
}
