#include "Atime.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/time.h>

SerialStub Serial;
WireStub Wire;

bool hostGetLocalTimeResult = false;
std::tm hostLocalTime{};
time_t hostNow = 0;
time_t hostSystemTime = 0;
time_t hostMakeTimeResult = 0;
int hostMakeTimeCalls = 0;
int hostSetTimeCalls = 0;
int hostSetSystemTimeCalls = 0;
long hostConfigTimeTimezone = 0;
int hostConfigTimeDaylight = 0;
tmElements_t hostLastMakeTime{};
time_t (*hostSyncProvider)() = nullptr;
sntp_sync_time_cb_t hostSntpCallback = nullptr;
bool hostNtpAnswers = false;

extern "C" time_t time(time_t *value)
{
    if (value != nullptr)
    {
        *value = hostSystemTime;
    }
    return hostSystemTime;
}

extern "C" int settimeofday(const struct timeval *value, const struct timezone *)
{
    if (value == nullptr)
    {
        return -1;
    }
    hostSystemTime = value->tv_sec;
    ++hostSetSystemTimeCalls;
    return 0;
}

void delay(unsigned long) {}

time_t getNTPTime();
time_t getRTCTime();
extern RtcDS3231<TwoWire> RTC;

namespace
{
int failures = 0;
int checks = 0;

void expect(bool condition, const std::string &message)
{
    ++checks;
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message.c_str());
        ++failures;
    }
}

void resetHost()
{
    // A boot without network forgets any earlier NTP answer.
    static domopool_Config bootConfig{};
    hostGetLocalTimeResult = false;
    hostNtpAnswers = false;
    RTC = RtcDS3231<TwoWire>(Wire);
    initSystemTime(bootConfig, 35, 34);

    hostLocalTime = std::tm{};
    hostLocalTime.tm_year = 124;
    hostLocalTime.tm_mon = 0;
    hostLocalTime.tm_mday = 2;
    hostLocalTime.tm_hour = 3;
    hostLocalTime.tm_min = 4;
    hostLocalTime.tm_sec = 5;
    hostLocalTime.tm_wday = 2;
    hostNow = 0;
    hostSystemTime = 0;
    hostMakeTimeResult = 1700000000;
    hostMakeTimeCalls = 0;
    hostSetTimeCalls = 0;
    hostSetSystemTimeCalls = 0;
    hostConfigTimeTimezone = 0;
    hostConfigTimeDaylight = 0;
    hostLastMakeTime = tmElements_t{};
    hostSyncProvider = nullptr;
    RTC = RtcDS3231<TwoWire>(Wire);
}

void answerNtp()
{
    hostGetLocalTimeResult = true;
    hostSntpCallback(nullptr);
}

void testReadableClockIsNotNtp()
{
    resetHost();
    hostGetLocalTimeResult = true;
    domopool_Config config{};
    config.states.rtc = true;

    setSytemTime(config);

    expect(!config.states.ntp && RTC.setDateTimeCalls == 0 && hostSetTimeCalls == 0,
           "a system clock that NTP never set is not reported as NTP nor copied to the RTC");
}

void testNtpCorrectsRtcAtBootAndIsNeverOverwritten()
{
    resetHost();
    hostGetLocalTimeResult = true;
    hostNtpAnswers = true;
    RTC.dateTime = RtcDateTime(2000, 1, 1, 0, 0, 0);
    domopool_Config config{};

    initSystemTime(config, 35, 34);

    expect(config.states.ntp && RTC.lastSetDateTime.Year() == 2024,
           "NTP corrects a wrong RTC at boot");
    hostSyncProvider();
    hostSyncProvider();
    expect(hostSetSystemTimeCalls == 0,
           "periodic RTC synchronisation never overwrites the NTP system clock");
}

void testRtcWithLostPowerIsNotTrusted()
{
    resetHost();
    RTC.dateTimeValid = false;
    domopool_Config config{};

    initSystemTime(config, 35, 34);

    expect(config.alarms.rtc && hostSetSystemTimeCalls == 0 && hostSetTimeCalls == 0,
           "a reset RTC date raises the alarm and sets no clock");
    expect(config.states.rtc, "the RTC module itself stays usable");

    answerNtp();
    expect(hostSyncProvider() == 1700000000, "NTP replaces an invalid RTC date");
    expect(config.alarms.rtc, "the alarm stays until the RTC is written");
    setSytemTime(config);
    expect(!config.alarms.rtc && RTC.setDateTimeCalls == 1,
           "the next NTP synchronisation repairs the RTC");
}

void testFailedNtpReadReturnsZero()
{
    resetHost();
    hostMakeTimeResult = 123;

    expect(getNTPTime() == 0, "failed getLocalTime makes getNTPTime return zero");
    expect(hostMakeTimeCalls == 0, "failed getLocalTime returns before building tmElements_t");
}

void testSuccessfulNtpReadBuildsTime()
{
    resetHost();
    answerNtp();

    expect(getNTPTime() == 1700000000, "successful NTP read returns makeTime result");
    expect(hostMakeTimeCalls == 1, "successful NTP read builds time once");
    expect(hostLastMakeTime.Year == 54 && hostLastMakeTime.Month == 1 &&
               hostLastMakeTime.Day == 2 && hostLastMakeTime.Hour == 3 &&
               hostLastMakeTime.Minute == 4 && hostLastMakeTime.Second == 5 &&
               hostLastMakeTime.Wday == 2,
           "successful NTP read preserves all calendar fields");
}

void testFailedRtcReadReturnsZero()
{
    resetHost();
    RTC.getDateTimeError = 7;
    RTC.dateTime = RtcDateTime(2024, 1, 2, 3, 4, 5);
    hostMakeTimeResult = 123;

    expect(getRTCTime() == 0, "RTC LastError makes getRTCTime return zero");
    expect(hostMakeTimeCalls == 0, "failed RTC read returns before building tmElements_t");
    expect(RTC.getDateTimeCalls == 1, "RTC read is attempted once");
}

void testSuccessfulRtcReadBuildsTime()
{
    resetHost();
    RTC.dateTime = RtcDateTime(2024, 1, 2, 3, 4, 5);

    expect(getRTCTime() == 1700000000, "successful RTC read returns makeTime result");
    expect(hostMakeTimeCalls == 1, "successful RTC read builds time once");
    expect(hostLastMakeTime.Year == 54 && hostLastMakeTime.Month == 1 &&
               hostLastMakeTime.Day == 2 && hostLastMakeTime.Hour == 3 &&
               hostLastMakeTime.Minute == 4 && hostLastMakeTime.Second == 5,
           "successful RTC read preserves all calendar fields");
}

void testNtpFailureClearsStateWithoutWritingRtc()
{
    resetHost();
    domopool_Config config{};
    config.states.ntp = true;
    config.states.rtc = true;

    setSytemTime(config);

    expect(!config.states.ntp, "failed NTP read clears states.ntp");
    expect(hostSetTimeCalls == 0, "failed NTP read does not call setTime");
    expect(RTC.setDateTimeCalls == 0, "failed NTP read does not write the RTC");
}

void testNtpSuccessSetsStateAndTime()
{
    resetHost();
    answerNtp();
    domopool_Config config{};

    setSytemTime(config);

    expect(config.states.ntp, "successful NTP read and setTime set states.ntp");
    expect(hostSetTimeCalls == 1, "successful NTP read calls setTime once");
    expect(hostNow == 1700000000, "setTime receives the successful NTP value");
}

void testRtcWriteFailureUpdatesStateAndAlarm()
{
    resetHost();
    answerNtp();
    RTC.setDateTimeError = 9;
    domopool_Config config{};
    config.states.rtc = true;
    config.alarms.rtc = false;

    setSytemTime(config);

    expect(config.states.ntp, "RTC write failure does not invalidate a successful NTP read");
    expect(RTC.setDateTimeCalls == 1, "RTC write is attempted once");
    expect(!config.states.rtc, "RTC write failure clears states.rtc");
    expect(config.alarms.rtc, "RTC write failure sets alarms.rtc");
}

void testRtcWriteSuccessClearsAlarm()
{
    resetHost();
    answerNtp();
    domopool_Config config{};
    config.states.rtc = true;
    config.alarms.rtc = true;

    setSytemTime(config);

    expect(config.states.ntp && config.states.rtc,
           "successful NTP read and RTC write keep both states valid");
    expect(!config.alarms.rtc, "successful RTC write clears a stale alarms.rtc");
    expect(RTC.lastSetDateTime.Year() == 2024 && RTC.lastSetDateTime.Month() == 1 &&
               RTC.lastSetDateTime.Day() == 2 && RTC.lastSetDateTime.Hour() == 3 &&
               RTC.lastSetDateTime.Minute() == 4 && RTC.lastSetDateTime.Second() == 5,
           "RTC write receives the NTP calendar fields");
}

void testRtcInitFailureUpdatesStateAndAlarm()
{
    resetHost();
    RTC.beginError = 4;
    domopool_Config config{};
    config.states.rtc = true;
    config.alarms.rtc = false;

    initSystemTime(config, 35, 34);

    expect(!config.states.rtc, "RTC initialization failure clears states.rtc");
    expect(config.alarms.rtc, "RTC initialization failure sets alarms.rtc");
    expect(hostSyncProvider == getNTPTime, "RTC initialization failure selects NTP sync");
}

void testRtcInitSuccessClearsAlarm()
{
    resetHost();
    domopool_Config config{};
    config.states.rtc = false;
    config.alarms.rtc = true;

    initSystemTime(config, 35, 34);

    expect(config.states.rtc, "successful RTC initialization sets states.rtc");
    expect(!config.alarms.rtc, "successful RTC initialization clears a stale alarms.rtc");
    expect(hostSyncProvider == getRTCTime, "successful RTC initialization selects RTC sync");
}

void testOngoingRtcReadFailureUpdatesStateAndAlarm()
{
    resetHost();
    domopool_Config config{};
    initSystemTime(config, 35, 34);
    RTC.getDateTimeError = 7;

    expect(hostSyncProvider() == 0, "ongoing RTC sync returns zero after a read failure");
    expect(!config.states.rtc, "ongoing RTC read failure clears states.rtc");
    expect(config.alarms.rtc, "ongoing RTC read failure sets alarms.rtc");
}

void testOngoingRtcReadSuccessUpdatesStateAndAlarm()
{
    resetHost();
    domopool_Config config{};
    initSystemTime(config, 35, 34);
    config.states.rtc = false;
    config.alarms.rtc = true;
    RTC.dateTime = RtcDateTime(2024, 1, 2, 3, 4, 5);

    expect(hostSyncProvider() == 1700000000, "ongoing RTC sync returns the successful read");
    expect(config.states.rtc, "successful ongoing RTC read restores states.rtc");
    expect(!config.alarms.rtc, "successful ongoing RTC read clears alarms.rtc");
}

void testSetIsRunningFailureUpdatesStateAndAlarm()
{
    resetHost();
    RTC.running = false;
    RTC.setIsRunningError = 6;
    domopool_Config config{};
    config.states.rtc = true;
    config.alarms.rtc = false;

    initSystemTime(config, 35, 34);

    expect(RTC.setIsRunningCalls == 1, "stopped RTC initialization attempts SetIsRunning once");
    expect(!config.states.rtc, "SetIsRunning failure clears states.rtc");
    expect(config.alarms.rtc, "SetIsRunning failure sets alarms.rtc");
    expect(hostSyncProvider == getNTPTime, "SetIsRunning failure selects NTP sync");
}

void testOngoingNtpFailureAndRecoveryUpdateState()
{
    resetHost();
    RTC.beginError = 4;
    domopool_Config config{};
    initSystemTime(config, 35, 34);
    expect(hostSyncProvider == getNTPTime,
           "RTC initialization failure selects the ongoing NTP provider");

    config.states.ntp = true;
    hostGetLocalTimeResult = false;
    expect(hostSyncProvider() == 0, "ongoing NTP failure returns zero");
    expect(!config.states.ntp, "ongoing NTP failure clears states.ntp");

    config.states.ntp = false;
    answerNtp();
    expect(hostSyncProvider() == 1700000000,
           "ongoing NTP recovery returns the successful read");
    expect(config.states.ntp, "ongoing NTP recovery restores states.ntp");
}

void testEnable32kHzFailureSurvivesLaterInitialization()
{
    resetHost();
    hostGetLocalTimeResult = true;
    hostNtpAnswers = true;
    RTC.enable32kHzPinError = 8;
    domopool_Config config{};
    config.states.rtc = true;

    initSystemTime(config, 35, 34);

    expect(RTC.enable32kHzPinCalls == 1,
           "RTC initialization attempts Enable32kHzPin once");
    expect(!config.states.rtc,
           "Enable32kHzPin failure is not overwritten by later RTC writes");
    expect(config.alarms.rtc, "Enable32kHzPin failure sets alarms.rtc");
    expect(hostSyncProvider == getNTPTime,
           "Enable32kHzPin failure selects NTP after all initialization calls");
}

void testSetSquareWaveFailureSurvivesLaterInitialization()
{
    resetHost();
    hostGetLocalTimeResult = true;
    hostNtpAnswers = true;
    RTC.setSquareWavePinError = 9;
    domopool_Config config{};
    config.states.rtc = true;

    initSystemTime(config, 35, 34);

    expect(RTC.setSquareWavePinCalls == 1,
           "RTC initialization attempts SetSquareWavePin once");
    expect(!config.states.rtc,
           "SetSquareWavePin failure is not overwritten by later RTC writes");
    expect(config.alarms.rtc, "SetSquareWavePin failure sets alarms.rtc");
    expect(hostSyncProvider == getNTPTime,
           "SetSquareWavePin failure selects NTP after all initialization calls");
}

void testRtcOnlySynchronizesUtcWithTimezoneAndDst()
{
    resetHost();
    setenv("TZ", "CET-1CEST,M3.5.0/2,M10.5.0/3", 1);
    tzset();
    domopool_Config config{};
    config.network.ntp.timezone = 3600;
    config.network.ntp.day_light = 3600;
    RTC.dateTime = RtcDateTime(2024, 7, 3, 11, 46, 40);
    hostMakeTimeResult = 123456;
    char buffer[24];

    initSystemTime(config, 35, 34);
    formatCurrentTime(buffer, sizeof(buffer));

    expect(!config.states.ntp && config.states.rtc,
           "RTC-only regression has valid RTC and unavailable NTP");
    expect(hostConfigTimeTimezone == 3600 && hostConfigTimeDaylight == 3600,
           "RTC fallback retains the configured non-zero timezone and DST offsets");
    expect(hostSetSystemTimeCalls == 1 && hostSystemTime == 1720000000,
           "valid local RTC synchronizes the system clock to actual UTC across DST");
    expect(hostNow == 123456,
           "RTC fallback still initializes the local TimeLib scheduling timebase");
    expect(hostLastMakeTime.Year == 54 && hostLastMakeTime.Month == 7 &&
               hostLastMakeTime.Day == 3 && hostLastMakeTime.Hour == 11 &&
               hostLastMakeTime.Minute == 46 && hostLastMakeTime.Second == 40,
           "UTC synchronization does not alter the local RTC fields used by TimeLib");
    expect(std::strcmp(buffer, "2024-07-03T09:46:40Z") == 0,
           "RTC-only MQTT timestamp is UTC rather than the unset epoch or local time");
    unsetenv("TZ");
    tzset();
}

void testFormatCurrentTimeUsesUtc()
{
    resetHost();
    hostNow = 1700000000;
    hostSystemTime = hostNow;
    char buffer[24];

    formatCurrentTime(buffer, sizeof(buffer));

    expect(std::strcmp(buffer, "2023-11-14T22:13:20Z") == 0,
           "fixed epoch 1700000000 formats as 2023-11-14T22:13:20Z in UTC");
}

void testFormatCurrentTimeIgnoresTimezoneAndDst()
{
    resetHost();
    setenv("TZ", "EST5EDT,M3.2.0/2,M11.1.0/2", 1);
    tzset();
    hostSystemTime = 1720000000;
    hostNow = hostSystemTime - 4 * 3600;
    std::tm local{};
    localtime_r(&hostSystemTime, &local);
    expect(local.tm_hour == 5 && local.tm_min == 46 && local.tm_isdst > 0,
           "UTC regression fixture has a non-zero daylight-saving offset");
    char buffer[24];

    formatCurrentTime(buffer, sizeof(buffer));

    expect(std::strcmp(buffer, "2024-07-03T09:46:40Z") == 0,
           "formatCurrentTime uses the system UTC clock rather than local TimeLib fields");
    unsetenv("TZ");
    tzset();
}
} // namespace

int main()
{
    testReadableClockIsNotNtp();
    testNtpCorrectsRtcAtBootAndIsNeverOverwritten();
    testRtcWithLostPowerIsNotTrusted();
    testFailedNtpReadReturnsZero();
    testSuccessfulNtpReadBuildsTime();
    testFailedRtcReadReturnsZero();
    testSuccessfulRtcReadBuildsTime();
    testNtpFailureClearsStateWithoutWritingRtc();
    testNtpSuccessSetsStateAndTime();
    testRtcWriteFailureUpdatesStateAndAlarm();
    testRtcWriteSuccessClearsAlarm();
    testRtcInitFailureUpdatesStateAndAlarm();
    testRtcInitSuccessClearsAlarm();
    testOngoingRtcReadFailureUpdatesStateAndAlarm();
    testOngoingRtcReadSuccessUpdatesStateAndAlarm();
    testSetIsRunningFailureUpdatesStateAndAlarm();
    testOngoingNtpFailureAndRecoveryUpdateState();
    testEnable32kHzFailureSurvivesLaterInitialization();
    testSetSquareWaveFailureSurvivesLaterInitialization();
    testRtcOnlySynchronizesUtcWithTimezoneAndDst();
    testFormatCurrentTimeUsesUtc();
    testFormatCurrentTimeIgnoresTimezoneAndDst();

    if (failures != 0)
    {
        std::fprintf(stderr, "FAIL: %d of %d time checks failed\n", failures, checks);
        return 1;
    }
    std::printf("OK: %d time checks passed\n", checks);
    return 0;
}
