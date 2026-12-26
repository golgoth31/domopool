#include "Asensors.h"
#include <Wire.h>

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

SerialStub Serial;
WireStub Wire;

extern uint8_t blankFilterStart;
extern uint8_t blankMaxNumber;
extern Preferences sensPrefs;

float roundVal(float val, uint8_t factor);
uint32_t autoWPThreshold(domopool_Config &config);

void disableWP() {}

namespace {
int failures = 0;

void expect(bool condition, const std::string &message)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message.c_str());
        failures++;
    }
}

domopool_Config pressureConfig()
{
    domopool_Config config{};
    config.sensors.wp.threshold = 100;
    config.sensors.wp.v_accuracy = 100;
    config.sensors.wp.auto_cal = false;
    config.limits.wp_min = 100;
    config.limits.wp_max = 1000;
    config.limits.wp_0_derive = 100;
    config.states.filter_on = true;
    config.alarms.wp_high = true;
    config.alarms.wp_low = true;
    config.alarms.wp_value = 888;
    config.metrics.wp = 777;
    return config;
}

void checkFailedPressureRead(const char *label, ADS1115 &ads, bool notStarted,
                             uint32_t staleWpVolt, float readVoltage)
{
    domopool_Config config = pressureConfig();
    config.alarms.ads1115.not_started = notStarted;
    config.metrics.wp_volt = staleWpVolt;
    ads.voltage = readVoltage;
    blankFilterStart = blankMaxNumber;

    getWP(config, ads);

    expect(config.alarms.wp_broken, std::string(label) + ": failed read sets wp_broken");
    expect(!config.alarms.wp_high, std::string(label) + ": failed read suppresses wp_high");
    expect(!config.alarms.wp_low, std::string(label) + ": failed read suppresses wp_low");
    expect(config.metrics.wp == 0, std::string(label) + ": failed read clears wp metric");
    expect(config.metrics.wp_volt == UINT32_MAX,
           std::string(label) + ": failed read invalidates stale wp_volt");
    expect(config.alarms.wp_value == 0,
           std::string(label) + ": failed read clears the published wp_value alarm");
}

domopool_Config temperatureConfig()
{
    domopool_Config config{};
    config.tests.enabled = false;
    config.sensors.twin.enabled = false;
    config.sensors.precision_factor = 10;
    config.limits.tw_min = 5;
    config.limits.tw_max = 30;
    config.limits.tamb_min = 0;
    config.metrics.twater = 20;
    config.metrics.tamb = 20;
    config.alarms.tw_frost = true;
    config.alarms.tw_high = true;
    config.alarms.tamb_frost = true;
    return config;
}

void testRoundValZeroFactor()
{
    expect(roundVal(12.5f, 0) == 12.5f, "roundVal returns the input for a zero factor");
}

void testRoundValRejectsNonFiniteAndOutOfRangeTemperatures()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    expect(roundVal(nan, 10) == DEVICE_DISCONNECTED_C,
           "roundVal normalizes NaN before float-to-int conversion");
    expect(roundVal(-100.0f, 10) == DEVICE_DISCONNECTED_C,
           "roundVal normalizes an unlisted below-range temperature");
    expect(roundVal(std::numeric_limits<float>::infinity(), 10) == DEVICE_DISCONNECTED_C,
           "roundVal normalizes infinity before float-to-int conversion");
}

void testPressureCalculationUsesWideArithmetic()
{
    domopool_Config config = pressureConfig();
    config.sensors.wp.threshold = 2000000000UL;
    config.sensors.wp.v_accuracy = 1;
    config.limits.wp_min = 0;
    config.limits.wp_max = UINT32_MAX;
    config.states.filter_on = true;
    ADS1115 ads;
    ads.connected = true;
    ads.ready = true;
    ads.voltage = 4000000000.0f;
    blankFilterStart = 0;

    getWP(config, ads);

    const uint64_t wideExpected =
        (static_cast<uint64_t>(config.metrics.wp_volt) - 2000000000ULL) * 4;
    const uint32_t expected = wideExpected > UINT32_MAX ? UINT32_MAX
                                                         : static_cast<uint32_t>(wideExpected);
    expect(config.metrics.wp_volt > 2000000000UL,
           "wide-pressure fixture reads above the 2,000,000,000 threshold");
    expect(wideExpected > UINT32_MAX,
           "wide-pressure fixture exercises derived-pressure clamping");
    expect(config.metrics.wp == expected,
           "pressure subtraction and multiplication do not overflow signed 32-bit arithmetic");
}

void testVoltageConversionClampsAndRejectsInvalidValues()
{
    domopool_Config config = pressureConfig();
    config.sensors.wp.threshold = 0;
    config.sensors.wp.v_accuracy = 1000;
    config.limits.wp_min = 0;
    config.limits.wp_max = UINT32_MAX;
    config.states.filter_on = true;
    ADS1115 ads;
    ads.connected = true;
    ads.ready = true;
    ads.voltage = std::numeric_limits<float>::max();
    blankFilterStart = 0;

    getWP(config, ads);

    expect(config.metrics.wp_volt == UINT32_MAX - 1,
           "finite voltage overflow clamps without colliding with the invalid sentinel");
    expect(config.metrics.wp == UINT32_MAX,
           "derived pressure clamps to the protobuf uint32 range");

    config = pressureConfig();
    config.sensors.wp.v_accuracy = 1000;
    config.metrics.wp_volt = 123;
    ads.voltage = std::numeric_limits<float>::quiet_NaN();
    getWP(config, ads);

    expect(config.alarms.ads1115.not_ready && config.alarms.wp_broken,
           "non-finite voltage fails the pressure read closed");
    expect(config.metrics.wp_volt == UINT32_MAX && config.metrics.wp == 0,
           "non-finite voltage normalizes pressure metrics to invalid/zero");
}

void testAutoCalibrationUsesWideBoundedArithmetic()
{
    domopool_Config config = pressureConfig();
    config.sensors.wp.vmin = 4000000000UL;
    config.sensors.wp.threshold_accuracy = 200;
    config.metrics.wp_volt = 1000;
    config.alarms.wp_broken = true;

    autoWPThreshold(config);

    expect(!config.alarms.wp_broken,
           "auto-calibration bounds use wide intermediates and explicit clamping");
    expect(config.sensors.wp.threshold == 1000,
           "a reading inside the clamped auto-calibration bounds updates the threshold");
}

void testFailedPressureReads()
{
    ADS1115 notReady;
    notReady.connected = true;
    notReady.ready = false;
    checkFailedPressureRead("not_ready", notReady, false, 1000, 10);

    ADS1115 notConnected;
    notConnected.connected = false;
    notConnected.ready = true;
    checkFailedPressureRead("not_connected", notConnected, false, 2000, 10);

    ADS1115 notStarted;
    notStarted.connected = true;
    notStarted.ready = true;
    checkFailedPressureRead("not_started", notStarted, true, 3000, 20);
}

void testValidPressureReadClearsBroken()
{
    domopool_Config config = pressureConfig();
    config.states.filter_on = false;
    config.alarms.wp_broken = true;
    config.metrics.wp_volt = 0;
    ADS1115 ads;
    ads.connected = true;
    ads.ready = true;
    ads.voltage = 1;

    getWP(config, ads);

    expect(!config.alarms.wp_broken, "valid read clears an earlier wp_broken");
    expect(!config.alarms.wp_high, "valid read recomputes wp_high");
    expect(!config.alarms.wp_low, "valid read recomputes wp_low");
    expect(config.metrics.wp == 0, "valid read updates wp metric");
}

void testFailedAutoCalibrationCanSetBroken()
{
    domopool_Config config = pressureConfig();
    config.states.filter_on = false;
    config.sensors.wp.auto_cal = true;
    config.sensors.wp.vmin = 500;
    config.sensors.wp.threshold_accuracy = 10;
    config.alarms.wp_broken = false;
    config.limits.wp_max = 10000;
    ADS1115 ads;
    ads.connected = true;
    ads.ready = true;
    ads.voltage = 10;

    getWP(config, ads);

    expect(config.alarms.wp_broken, "failed auto-calibration sets wp_broken after a valid read");
}

void testInvalidWaterReadingInvalidatesMetricAndAlarms()
{
    for (float staleWater : {-10.0f, 40.0f})
    {
        domopool_Config config = temperatureConfig();
        config.metrics.twater = staleWater;
        DallasTemperature sensors;
        sensors.readings[0] = DEVICE_DISCONNECTED_C;
        sensors.readings[1] = 10;

        getDS18B20(config, sensors);

        expect(config.metrics.twater == DEVICE_DISCONNECTED_C,
               "invalid water reading replaces stale twater with DEVICE_DISCONNECTED_C");
        expect(!config.alarms.tw_frost, "invalid water reading suppresses stale tw_frost");
        expect(!config.alarms.tw_high, "invalid water reading suppresses stale tw_high");
        expect(config.metrics.tamb == 10, "valid ambient reading is still acquired");
        expect(!config.alarms.tamb_frost, "valid ambient reading still controls tamb_frost");
    }
}

void testInvalidAmbientReadingInvalidatesMetricAndAlarm()
{
    domopool_Config config = temperatureConfig();
    config.metrics.tamb = -5;
    DallasTemperature sensors;
    sensors.readings[0] = 20;
    sensors.readings[1] = DEVICE_DISCONNECTED_C;

    getDS18B20(config, sensors);

    expect(config.metrics.tamb == DEVICE_DISCONNECTED_C,
           "invalid ambient reading replaces stale tamb with DEVICE_DISCONNECTED_C");
    expect(!config.alarms.tamb_frost, "invalid ambient reading suppresses stale tamb_frost");
    expect(config.metrics.twater == 20, "valid water reading is still acquired");
    expect(!config.alarms.tw_frost && !config.alarms.tw_high,
           "valid water reading still controls water alarms");
}

void testInvalidTwinDoesNotLeaveStaleWater()
{
    domopool_Config config = temperatureConfig();
    config.sensors.twin.enabled = true;
    config.metrics.twater = 40;
    DallasTemperature sensors;
    sensors.readings[0] = DEVICE_DISCONNECTED_C;
    sensors.readings[1] = DEVICE_DISCONNECTED_C;
    sensors.readings[2] = 15;

    getDS18B20(config, sensors);

    expect(config.metrics.twater == DEVICE_DISCONNECTED_C,
           "invalid primary and twin readings invalidate twater");
    expect(!config.alarms.tw_frost && !config.alarms.tw_high,
           "invalid primary and twin readings suppress water alarms");
    expect(config.metrics.tamb == 15, "ambient reading remains valid when both water sensors fail");
}

void testValidTwinFallbackRemainsValid()
{
    domopool_Config config = temperatureConfig();
    config.sensors.twin.enabled = true;
    config.metrics.twater = -10;
    DallasTemperature sensors;
    sensors.readings[0] = DEVICE_DISCONNECTED_C;
    sensors.readings[1] = 20;
    sensors.readings[2] = 10;

    getDS18B20(config, sensors);

    expect(config.metrics.twater == 20, "a valid twin reading remains a valid water fallback");
    expect(!config.alarms.tw_frost && !config.alarms.tw_high,
           "valid twin fallback drives water alarms from fresh data");
}

void testInvalidTestInjectionsClearAlarmsAndNormalizeMetrics()
{
    struct InjectionCase
    {
        const char *label;
        float water;
        float ambient;
        float expectedWater;
        float expectedAmbient;
    };
    const InjectionCase cases[] = {
        {"invalid injected water", DEVICE_DISCONNECTED_C, 20,
         DEVICE_DISCONNECTED_C, 20},
        {"invalid injected ambient", 20, DEVICE_DISCONNECTED_C,
         20, DEVICE_DISCONNECTED_C},
        {"invalid injected water and ambient", 85, DEVICE_FAULT_OPEN_C,
         DEVICE_DISCONNECTED_C, DEVICE_DISCONNECTED_C},
        {"NaN injected water", std::numeric_limits<float>::quiet_NaN(), 20,
         DEVICE_DISCONNECTED_C, 20},
        {"below-range injected ambient", 20, -100,
         20, DEVICE_DISCONNECTED_C},
        {"infinite injected water", std::numeric_limits<float>::infinity(), 20,
         DEVICE_DISCONNECTED_C, 20},
    };

    for (const InjectionCase &testCase : cases)
    {
        domopool_Config config = temperatureConfig();
        config.tests.enabled = true;
        config.tests.twater = testCase.water;
        config.tests.tamb = testCase.ambient;
        DallasTemperature sensors;

        getDS18B20(config, sensors);

        expect(config.metrics.twater == testCase.expectedWater,
               std::string(testCase.label) + ": twater is normalized");
        expect(config.metrics.tamb == testCase.expectedAmbient,
               std::string(testCase.label) + ": tamb is normalized");
        expect(!config.alarms.tw_frost && !config.alarms.tw_high &&
                   !config.alarms.tamb_frost,
               std::string(testCase.label) + ": preloaded temperature alarms clear");
        expect(sensors.readIndex == 0,
               std::string(testCase.label) + ": test injection bypasses physical reads");
    }
}

void testRegistrationStoresMaximumRealisticAddressInProtobuf()
{
    const uint8_t address[8] = {40, 255, 255, 255, 255, 255, 255, 255};
    const char expected[] = "40.255.255.255.255.255.255.255";
    sensPrefs.clear();
    for (uint8_t i = 0; i < 8; ++i)
    {
        char key[12];
        std::snprintf(key, sizeof(key), "twout%u", i);
        sensPrefs.putUChar(key, address[i]);
    }

    DallasTemperature sensors;
    sensors.deviceCount = 1;
    memcpy(sensors.deviceAddresses[0], address, sizeof(address));
    domopool_Config config{};

    registerDevices(config, sensors);

    expect(config.sensors.twout.init,
           "registration initializes twout for a known maximum-length DS18B20 address");
    expect(strcmp(config.sensors.twout.addr, expected) == 0,
           "registration stores the exact address in the real protobuf destination");
    expect(strlen(config.sensors.twout.addr) + 1 == sizeof(config.sensors.twout.addr),
           "maximum realistic DS18B20 address exactly fills the protobuf destination");
    sensPrefs.clear();
}
} // namespace

int main()
{
    testRoundValZeroFactor();
    testRoundValRejectsNonFiniteAndOutOfRangeTemperatures();
    testPressureCalculationUsesWideArithmetic();
    testVoltageConversionClampsAndRejectsInvalidValues();
    testAutoCalibrationUsesWideBoundedArithmetic();
    testFailedPressureReads();
    testValidPressureReadClearsBroken();
    testFailedAutoCalibrationCanSetBroken();
    testInvalidWaterReadingInvalidatesMetricAndAlarms();
    testInvalidAmbientReadingInvalidatesMetricAndAlarm();
    testInvalidTwinDoesNotLeaveStaleWater();
    testValidTwinFallbackRemainsValid();
    testInvalidTestInjectionsClearAlarmsAndNormalizeMetrics();
    testRegistrationStoresMaximumRealisticAddressInProtobuf();

    if (failures != 0)
    {
        std::fprintf(stderr, "Sensor regression tests: %d failure(s)\n", failures);
        return 1;
    }

    std::puts("Sensor regression tests passed");
    return 0;
}
