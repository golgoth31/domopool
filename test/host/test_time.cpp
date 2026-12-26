#include "Atime.h"

#include <cstdio>
#include <cstring>
#include <string>

SerialStub Serial;
WireStub Wire;

bool hostGetLocalTimeResult = false;
std::tm hostLocalTime{};
time_t hostNow = 0;
time_t hostMakeTimeResult = 0;
int hostMakeTimeCalls = 0;
int hostSetTimeCalls = 0;
tmElements_t hostLastMakeTime{};
time_t (*hostSyncProvider)() = nullptr;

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
    hostGetLocalTimeResult = false;
    hostLocalTime = std::tm{};
    hostLocalTime.tm_year = 124;
    hostLocalTime.tm_mon = 0;
    hostLocalTime.tm_mday = 2;
    hostLocalTime.tm_hour = 3;
    hostLocalTime.tm_min = 4;
    hostLocalTime.tm_sec = 5;
    hostLocalTime.tm_wday = 2;
    hostNow = 0;
    hostMakeTimeResult = 1700000000;
    hostMakeTimeCalls = 0;
    hostSetTimeCalls = 0;
    hostLastMakeTime = tmElements_t{};
    hostSyncProvider = nullptr;
    RTC = RtcDS3231<TwoWire>(Wire);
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
    hostGetLocalTimeResult = true;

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
    hostGetLocalTimeResult = true;
    domopool_Config config{};

    setSytemTime(config);

    expect(config.states.ntp, "successful NTP read and setTime set states.ntp");
    expect(hostSetTimeCalls == 1, "successful NTP read calls setTime once");
    expect(hostNow == 1700000000, "setTime receives the successful NTP value");
}

void testRtcWriteFailureUpdatesStateAndAlarm()
{
    resetHost();
    hostGetLocalTimeResult = true;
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
    hostGetLocalTimeResult = true;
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

void testFormatCurrentTimeUsesUtc()
{
    resetHost();
    hostNow = 1700000000;
    char buffer[24];

    formatCurrentTime(buffer, sizeof(buffer));

    expect(std::strcmp(buffer, "2023-11-14T22:13:20Z") == 0,
           "fixed epoch 1700000000 formats as 2023-11-14T22:13:20Z in UTC");
}
} // namespace

int main()
{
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
    testFormatCurrentTimeUsesUtc();

    if (failures != 0)
    {
        std::fprintf(stderr, "FAIL: %d of %d time checks failed\n", failures, checks);
        return 1;
    }
    std::printf("OK: %d time checks passed\n", checks);
    return 0;
}
