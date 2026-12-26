#pragma once

#include <stdint.h>
#include <Wire.h>

using TwoWire = WireStub;

class RtcDateTime
{
public:
    RtcDateTime() = default;

    RtcDateTime(uint16_t year, uint8_t month, uint8_t day,
                uint8_t hour, uint8_t minute, uint8_t second)
        : year_(year), month_(month), day_(day), hour_(hour),
          minute_(minute), second_(second)
    {
    }

    uint16_t Year() const { return year_; }
    uint8_t Month() const { return month_; }
    uint8_t Day() const { return day_; }
    uint8_t Hour() const { return hour_; }
    uint8_t Minute() const { return minute_; }
    uint8_t Second() const { return second_; }
    uint8_t DayOfWeek() const { return 2; }

private:
    uint16_t year_ = 2000;
    uint8_t month_ = 1;
    uint8_t day_ = 1;
    uint8_t hour_ = 0;
    uint8_t minute_ = 0;
    uint8_t second_ = 0;
};

enum DS3231SquareWavePin
{
    DS3231SquareWavePin_ModeNone = 0
};

template <typename WireType>
class RtcDS3231
{
public:
    explicit RtcDS3231(WireType &) {}

    void Begin(int, int) { lastError = beginError; }
    uint8_t LastError() { return lastError; }
    bool IsDateTimeValid() { return dateTimeValid; }
    bool GetIsRunning() { return running; }

    void SetIsRunning(bool value)
    {
        ++setIsRunningCalls;
        running = value;
        lastError = setIsRunningError;
    }

    RtcDateTime GetDateTime()
    {
        ++getDateTimeCalls;
        lastError = getDateTimeError;
        return dateTime;
    }

    void SetDateTime(const RtcDateTime &value)
    {
        ++setDateTimeCalls;
        lastSetDateTime = value;
        if (setDateTimeError == 0)
        {
            dateTime = value;
            dateTimeValid = true;
        }
        lastError = setDateTimeError;
    }

    void Enable32kHzPin(bool)
    {
        ++enable32kHzPinCalls;
        lastError = enable32kHzPinError;
    }

    void SetSquareWavePin(DS3231SquareWavePin)
    {
        ++setSquareWavePinCalls;
        lastError = setSquareWavePinError;
    }

    uint8_t beginError = 0;
    uint8_t setIsRunningError = 0;
    uint8_t getDateTimeError = 0;
    uint8_t setDateTimeError = 0;
    uint8_t enable32kHzPinError = 0;
    uint8_t setSquareWavePinError = 0;
    uint8_t lastError = 0;
    bool running = true;
    bool dateTimeValid = true;
    RtcDateTime dateTime{};
    RtcDateTime lastSetDateTime{};
    int getDateTimeCalls = 0;
    int setDateTimeCalls = 0;
    int setIsRunningCalls = 0;
    int enable32kHzPinCalls = 0;
    int setSquareWavePinCalls = 0;
};
