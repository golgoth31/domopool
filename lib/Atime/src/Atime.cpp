#include "Atime.h"

#include <atomic>
#include <ctime>
#include <esp_sntp.h>
#include <sys/time.h>

tm timedata;
RtcDateTime rdt;
static domopool_Config *rtcConfig = nullptr;
static domopool_Config *ntpConfig = nullptr;

// The system clock can also be set from the RTC, so a readable clock does not
// prove that NTP answered. Only the SNTP client sets this flag, from its task.
static std::atomic<bool> ntpSynced{false};

static void onNtpSync(struct timeval *)
{
    ntpSynced.store(true);
}

static bool readNtpTime(tm *value)
{
    return ntpSynced.load() && getLocalTime(value);
}

RtcDS3231<TwoWire>
    RTC(Wire);
void formatTime(char *buf, size_t len, bool seconds)
{
    if (seconds)
    {
        snprintf(buf, len, "%02dh%02dm%02ds", hour(), minute(), second());
    }
    else
    {
        snprintf(buf, len, "%02dh%02d", hour(), minute());
    }
}

void formatDate(char *buf, size_t len)
{
    snprintf(buf, len, "%02d %s %d", day(), monthShortStr(month()), year());
}

String printTime(bool seconds)
{
    char time[16];
    formatTime(time, sizeof(time), seconds);
    return String(time);
}

String printDate()
{
    char date[16];
    formatDate(date, sizeof(date));
    return String(date);
}

void setSytemTime(domopool_Config &config)
{
    Serial.println(F("[Time] Get ntp time"));

    if (readNtpTime(&timedata))
    {
        tmElements_t tmElem;
        tmElem.Day = timedata.tm_mday;
        tmElem.Hour = timedata.tm_hour;
        tmElem.Minute = timedata.tm_min;
        tmElem.Month = timedata.tm_mon + 1;
        tmElem.Second = timedata.tm_sec;
        tmElem.Wday = timedata.tm_wday;
        tmElem.Year = (timedata.tm_year + 1900) - 1970;
        time_t now = makeTime(tmElem);
        setTime(now);
        config.states.ntp = true;
        if (config.states.rtc)
        {
            Serial.println(F("[Time] Set RTC time"));
            RTC.SetDateTime(RtcDateTime(
                timedata.tm_year + 1900,
                tmElem.Month,
                tmElem.Day,
                tmElem.Hour,
                tmElem.Minute,
                tmElem.Second));
            config.states.rtc = (RTC.LastError() == 0);
            config.alarms.rtc = !config.states.rtc;
        }
    }
    else
    {
        Serial.println(F("[Time] Unable to set NTP Time"));
        config.states.ntp = false;
    }
}

time_t getNTPTime()
{
    if (!readNtpTime(&timedata))
    {
        if (ntpConfig != nullptr)
        {
            ntpConfig->states.ntp = false;
        }
        return 0;
    }
    if (ntpConfig != nullptr)
    {
        ntpConfig->states.ntp = true;
    }
    tmElements_t tmElem;
    tmElem.Day = timedata.tm_mday;
    tmElem.Hour = timedata.tm_hour;
    tmElem.Minute = timedata.tm_min;
    tmElem.Month = timedata.tm_mon + 1;
    tmElem.Second = timedata.tm_sec;
    tmElem.Wday = timedata.tm_wday;
    tmElem.Year = (timedata.tm_year + 1900) - 1970;
    return makeTime(tmElem);
}

// Boot fallback when NTP is unavailable. Never call it periodically: it would
// overwrite the NTP-disciplined system clock with the drifting RTC.
static void syncSystemUtcFromRtc(const RtcDateTime &value)
{
    // configTime() only installs the configured UTC and DST offsets; the dates of
    // the DST changes are the C library's defaults. mktime() interprets the RTC's
    // local calendar with them and returns the corresponding UTC epoch; TimeLib
    // continues to receive the local fields.
    struct tm local = {};
    local.tm_year = value.Year() - 1900;
    local.tm_mon = value.Month() - 1;
    local.tm_mday = value.Day();
    local.tm_hour = value.Hour();
    local.tm_min = value.Minute();
    local.tm_sec = value.Second();
    local.tm_isdst = -1;
    const time_t utc = mktime(&local);
    if (utc == static_cast<time_t>(-1))
    {
        return;
    }
    struct timeval systemTime = {};
    systemTime.tv_sec = utc;
    systemTime.tv_usec = 0;
    settimeofday(&systemTime, nullptr);
}

time_t getRTCTime()
{
    rdt = RTC.GetDateTime();
    if (RTC.LastError() != 0)
    {
        if (rtcConfig != nullptr)
        {
            rtcConfig->states.rtc = false;
            rtcConfig->alarms.rtc = true;
        }
        return ntpSynced.load() ? getNTPTime() : 0;
    }
    // After a power loss with a dead battery the module answers, but with a reset
    // date. It stays usable: the next NTP synchronisation writes it again.
    if (!RTC.IsDateTimeValid())
    {
        if (rtcConfig != nullptr)
        {
            rtcConfig->alarms.rtc = true;
        }
        return ntpSynced.load() ? getNTPTime() : 0;
    }
    if (rtcConfig != nullptr)
    {
        rtcConfig->states.rtc = true;
        rtcConfig->alarms.rtc = false;
    }
    tmElements_t tmElem;
    tmElem.Day = rdt.Day();
    tmElem.Hour = rdt.Hour();
    tmElem.Minute = rdt.Minute();
    tmElem.Month = rdt.Month();
    tmElem.Second = rdt.Second();
    tmElem.Wday = rdt.DayOfWeek();
    tmElem.Year = rdt.Year() - 1970;
    return makeTime(tmElem);
}
time_t getCurrentTime()
{
    tmElements_t tmElem;
    tmElem.Day = day();
    tmElem.Hour = hour();
    tmElem.Minute = minute();
    tmElem.Month = month();
    tmElem.Second = second();
    tmElem.Wday = weekday();
    tmElem.Year = year() - 1970;
    return makeTime(tmElem);
}

void formatCurrentTime(char *buf, size_t len)
{
    time_t utc = time(nullptr);
    struct tm utcTime;
    gmtime_r(&utc, &utcTime);
    snprintf(buf, len, "%04d-%02d-%02dT%02d:%02d:%02dZ",
             utcTime.tm_year + 1900, utcTime.tm_mon + 1, utcTime.tm_mday,
             utcTime.tm_hour, utcTime.tm_min, utcTime.tm_sec);
}

String getCurrentTimeAsString()
{
    char date[24];
    formatCurrentTime(date, sizeof(date));
    return String(date);
}

void initSystemTime(domopool_Config &config, int sda, int scl)
{
    rtcConfig = &config;
    ntpConfig = &config;
    ntpSynced.store(false);
    sntp_set_time_sync_notification_cb(onNtpSync);
    configTime(
        config.network.ntp.timezone,
        config.network.ntp.day_light,
        config.network.ntp.server);
    // delay 2s to let ntp set the current time
    delay(2000);
    // Wire.begin(35, 34, 400000);
    RTC.Begin(sda, scl);
    uint8_t rtcError = RTC.LastError();
    auto captureRtcError = [&rtcError]()
    {
        if (rtcError == 0)
        {
            rtcError = RTC.LastError();
        }
    };
    bool running = true;
    if (rtcError == 0)
    {
        running = RTC.GetIsRunning();
        captureRtcError();
    }
    if (rtcError == 0 && !running)
    {
        RTC.SetIsRunning(true);
        captureRtcError();
    }
    if (rtcError == 0)
    {
        RTC.Enable32kHzPin(false);
        captureRtcError();
        RTC.SetSquareWavePin(DS3231SquareWavePin_ModeNone);
        captureRtcError();
    }

    config.states.rtc = (rtcError == 0);
    config.alarms.rtc = !config.states.rtc;
    if (!config.states.rtc)
    {
        Serial.println(F("[Time] no rtc module"));
        Serial.print(F("[Time] RTC error: "));
        Serial.println(rtcError);
    }
    else
    {
        Serial.println(F("[Time] RTC found"));
    }
    // setSyncInterval(3600);
    // Use NTP first: setSyncProvider() calls the provider immediately, so the RTC
    // must already have been corrected when it is installed below.
    setSytemTime(config);
    bool rtcTimeValid = true;
    if (!config.states.ntp && config.states.rtc)
    {
        const time_t rtcLocalTime = getRTCTime();
        rtcTimeValid = rtcLocalTime != 0;
        if (rtcTimeValid)
        {
            // SNTP may have answered in the meantime; its clock wins.
            if (!ntpSynced.load())
            {
                syncSystemUtcFromRtc(rdt);
            }
            setTime(rtcLocalTime);
        }
    }

    // SetDateTime() can clear LastError(), so retain initialization failures
    // separately and evaluate the final state only after every init operation.
    captureRtcError();
    config.states.rtc = (rtcError == 0);
    config.alarms.rtc = !config.states.rtc || !rtcTimeValid;
    setSyncProvider(config.states.rtc ? getRTCTime : getNTPTime);
}
