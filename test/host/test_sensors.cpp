#include "Asensors.h"
#include <Wire.h>

#include <cstdio>
#include <string>

SerialStub Serial;
WireStub Wire;

extern uint8_t blankFilterStart;
extern uint8_t blankMaxNumber;
extern Preferences sensPrefs;

float roundVal(float val, uint8_t factor);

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
