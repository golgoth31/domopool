#include "Apump.h"
#include <DallasTemperature.h>

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

SerialStub Serial;

extern int pumpFilterRelayPin;
extern int pumpChRelayPin;
extern int pumpPhRelayPin;
extern bool phInject;
extern bool phOn;
extern uint16_t ton;
extern Preferences prefs;
extern Preferences pumpPrefs;

void initConfigData(domopool_Config &config);

namespace {
int failures = 0;
uint32_t fakeMillis = 0;
unsigned long fakeNow = 0;
int relayStates[64];
int relayWriteCounts[64];

void expect(bool condition, const std::string &message)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message.c_str());
        failures++;
    }
}

void resetRelays(int initialState = HIGH)
{
    for (int pin = 0; pin < 64; ++pin)
    {
        relayStates[pin] = initialState;
        relayWriteCounts[pin] = 0;
    }
    pumpFilterRelayPin = 1;
    pumpChRelayPin = 2;
    pumpPhRelayPin = 3;
}

domopool_Config pumpConfig()
{
    domopool_Config config{};
    config.pump.force_filter = true;
    config.pump.force_ch = true;
    config.pump.automatic = false;
    config.pump.force_duration = 0;
    config.sensors.wp.enabled = false;
    config.metrics.saved_twater = 14;
    config.metrics.twater = 20;
    config.metrics.tamb = 20;
    config.limits.ch_temp_threshold_high = 15;
    return config;
}

void testPumpFullTimeSetsAllEntries()
{
    bool schedule[24];
    for (int i = 0; i < 24; ++i)
    {
        schedule[i] = i % 2 == 0;
    }

    pumpFullTime(schedule, true);
    for (int i = 0; i < 24; ++i)
    {
        expect(schedule[i], "pumpFullTime sets entry " + std::to_string(i) + " to true");
    }

    pumpFullTime(schedule, false);
    for (int i = 0; i < 24; ++i)
    {
        expect(!schedule[i], "pumpFullTime sets entry " + std::to_string(i) + " to false");
    }
}

void checkInvalidTemperature(float water, float ambient, const char *label)
{
    domopool_Config config = pumpConfig();
    config.metrics.twater = water;
    config.metrics.tamb = ambient;
    config.states.filter_on = true;
    config.states.ch_on = true;
    resetRelays(LOW);

    setFilterState(config, 12);

    expect(!config.states.filter_on, std::string(label) + ": filter fails closed");
    expect(!config.states.ch_on, std::string(label) + ": chlorinator fails closed");
    expect(relayStates[pumpFilterRelayPin] == HIGH, std::string(label) + ": filter relay is off");
    expect(relayStates[pumpChRelayPin] == HIGH, std::string(label) + ": chlorinator relay is off");
    expect(relayWriteCounts[pumpFilterRelayPin] == 1,
           std::string(label) + ": filter relay receives one physical LOW-to-HIGH write");
    expect(relayWriteCounts[pumpChRelayPin] == 1,
           std::string(label) + ": chlorinator relay receives one physical LOW-to-HIGH write");
}

void testInvalidWaterFailsClosed()
{
    checkInvalidTemperature(DEVICE_DISCONNECTED_C, 20, "invalid twater");
}

void testInvalidAmbientFailsClosed()
{
    checkInvalidTemperature(20, DEVICE_DISCONNECTED_C, "invalid tamb");
}

void testNonFiniteAndOutOfRangeTemperaturesFailClosed()
{
    checkInvalidTemperature(std::numeric_limits<float>::quiet_NaN(), 20, "NaN twater");
    checkInvalidTemperature(20, std::numeric_limits<float>::infinity(), "infinite tamb");
    checkInvalidTemperature(-100, 20, "below-range twater");
    checkInvalidTemperature(20, 200, "above-range tamb");
}

void testInvalidSavedTemperatureIsNormalizedBeforeConversion()
{
    domopool_Config config = pumpConfig();
    config.metrics.saved_twater = std::numeric_limits<float>::quiet_NaN();
    resetRelays();

    setFilterState(config, 12);

    expect(config.metrics.saved_twater == 14.0f,
           "NaN saved_twater is replaced before float-to-int schedule conversion");

    pumpPrefs.clear();
    pumpPrefs.putFloat("saved_twater", std::numeric_limits<float>::infinity());
    pumpInit(config, 1, 2, 3);
    expect(config.metrics.saved_twater == 14.0f,
           "non-finite persisted saved_twater is replaced during pump initialization");
    pumpPrefs.clear();
}

void testValidTemperaturesKeepRequestedState()
{
    domopool_Config config = pumpConfig();
    config.states.filter_on = false;
    config.states.ch_on = false;
    resetRelays();

    setFilterState(config, 12);

    expect(config.states.filter_on, "valid temperatures preserve a requested filter start");
    expect(config.states.ch_on, "valid temperatures preserve a requested chlorinator start");
    expect(relayStates[pumpFilterRelayPin] == LOW, "valid filter request energizes the relay");
    expect(relayStates[pumpChRelayPin] == LOW, "valid chlorinator request energizes the relay");
}

void testBrokenPressureStillFailsClosed()
{
    domopool_Config config = pumpConfig();
    config.sensors.wp.enabled = true;
    config.alarms.wp_broken = true;
    config.states.filter_on = true;
    config.states.ch_on = true;
    resetRelays(LOW);

    setFilterState(config, 12);

    expect(!config.states.filter_on && !config.states.ch_on,
           "broken pressure retains the existing fail-closed behavior");
    expect(relayStates[pumpFilterRelayPin] == HIGH && relayWriteCounts[pumpFilterRelayPin] == 1,
           "broken pressure physically switches the filter relay from LOW to HIGH");
    expect(relayStates[pumpChRelayPin] == HIGH && relayWriteCounts[pumpChRelayPin] == 1,
           "broken pressure physically switches the chlorinator relay from LOW to HIGH");
}

void testForcedRelayWraparound()
{
    domopool_Config config = pumpConfig();
    const uint32_t start = UINT32_MAX - 4;
    config.pump.force_duration = 1;
    config.pump.force_start_time = start;
    resetRelays();
    prefs.clear();
    prefs.putShort("forceDuration", 1);

    fakeMillis = start + 10;
    setFilterState(config, 12);
    expect(prefs.getShort("forceDuration", -1) == 1,
           "forced relay retains its duration after the millisecond counter wraps");

    fakeMillis = start + 59999;
    setFilterState(config, 12);
    expect(prefs.getShort("forceDuration", -1) == 1,
           "forced relay remains active one millisecond before expiry");

    fakeMillis = start + 60000;
    setFilterState(config, 12);
    expect(prefs.getShort("forceDuration", -1) == 0,
           "forced relay stops at sixty seconds after the millisecond counter wraps");
    fakeMillis = 0;
}

void testPhWraparound()
{
    domopool_Config config = pumpConfig();
    config.metrics.ph = 7.1f;
    config.sensors.ph.threshold = 7.0f;
    const uint32_t start = UINT32_MAX - 4;
    phInject = false;
    phOn = false;
    ton = 0;
    fakeMillis = start;
    resetRelays();

    setPhState(config);
    expect(phInject && phOn && ton == 120,
           "pH injection starts a 120-second activation across the millisecond wrap");

    fakeMillis = start + 119999;
    setPhState(config);
    expect(phInject && phOn,
           "pH injection remains active one millisecond before its activation ends");

    fakeMillis = start + 120000;
    setPhState(config);
    expect(phInject && !phOn,
           "pH activation ends at 120 seconds while the 600-second cycle remains active");

    fakeMillis = start + 600000;
    setPhState(config);
    expect(!phInject && !phOn,
           "pH injection resets at 600 seconds after the millisecond counter wraps");

    fakeMillis = 0;
    phInject = false;
    phOn = false;
    ton = 0;
}

void testBootClearsForcedRelays()
{
    domopool_Config config{};
    config.pump.force_filter = true;
    config.pump.force_ch = true;
    config.pump.force_ph = true;
    config.pump.force_duration = 123;
    config.pump.force_start_time = 456;
    config.alarms.reboot = true;
    prefs.clear();
    prefs.putBool("forceFilter", true);
    prefs.putBool("forceCH", true);
    prefs.putBool("forcePH", true);
    prefs.putShort("forceDuration", 123);
    prefs.putUInt("forceStartTime", 456);
    prefs.putBool("reboot", true);

    initConfigData(config);

    expect(!config.pump.force_filter && !config.pump.force_ch && !config.pump.force_ph,
           "boot clears every in-memory forced-relay flag");
    expect(!prefs.getBool("forceFilter", true) &&
               !prefs.getBool("forceCH", true) &&
               !prefs.getBool("forcePH", true),
           "boot persists every forced-relay flag as false");
    expect(config.pump.force_duration == 0,
           "boot clears the in-memory forced duration");
    expect(config.pump.force_start_time == 0,
           "boot clears the in-memory forced start time");
    expect(prefs.getShort("forceDuration", -1) == 0,
           "boot persists a zero forced duration");
    expect(prefs.getUInt("forceStartTime", UINT32_MAX) == 0,
           "boot persists a zero forced start time");
    expect(!config.alarms.reboot && !prefs.getBool("reboot", true),
           "boot clears the reboot flag in memory and preferences");

    phInject = false;
    phOn = false;
    ton = 0;
    resetRelays();
    setFilterState(config, 12);
    setPhState(config);

    expect(!config.states.filter_on && !config.states.ch_on && !config.states.ph_on,
           "cleared force flags cannot restart relays after boot");
    expect(relayStates[pumpFilterRelayPin] == HIGH &&
               relayStates[pumpChRelayPin] == HIGH &&
               relayStates[pumpPhRelayPin] == HIGH,
           "all relays remain physically off/HIGH after boot clearing");
}

void testBlankChUsesMonotonicTime()
{
    domopool_Config config = pumpConfig();
    config.pump.automatic = true;
    config.pump.recover = true;
    config.pump.force_filter = false;
    config.pump.force_ch = false;
    resetRelays();
    pumpPrefs.clear();
    fakeMillis = 1000;
    fakeNow = 100000;

    setFilterState(config, 12);
    expect(pumpPrefs.getUInt("blank_ch", 0) == fakeMillis,
           "blank_ch records the monotonic millisecond timestamp");
    expect(config.metrics.saved_twater == 14,
           "blank_ch does not expire immediately when wall time is ahead");

    fakeNow = 500000;
    fakeMillis += 1800000;
    setFilterState(config, 12);
    expect(config.metrics.saved_twater == 14,
           "blank_ch remains pending at exactly 1800 monotonic seconds despite clock adjustment");

    fakeNow = 0;
    fakeMillis += 1000;
    setFilterState(config, 12);
    expect(config.metrics.saved_twater == 20,
           "blank_ch expires after 1800 monotonic seconds even when wall time moves backward");

    fakeMillis = 0;
    fakeNow = 0;
    pumpPrefs.clear();
}

void testBootClearsBlankCh()
{
    domopool_Config config = pumpConfig();
    pumpPrefs.clear();
    pumpPrefs.putUInt("blank_ch", 123456);

    pumpInit(config, 1, 2, 3);

    expect(pumpPrefs.getUInt("blank_ch", UINT32_MAX) == 0,
           "boot clears a persisted wall-clock blank_ch timestamp");

    config.states.filter_on = true;
    config.states.ch_on = true;
    fakeMillis = 1801000;
    fakeNow = 0;
    resetRelays(LOW);
    setFilterState(config, 12);
    expect(config.metrics.saved_twater == 14,
           "a cleared blank_ch interval cannot expire relative to the boot timestamp");

    fakeMillis = 0;
    pumpPrefs.clear();
}
} // namespace

unsigned long now() { return fakeNow; }
unsigned long millis() { return fakeMillis; }
void pinMode(int, int) {}
void digitalWrite(int pin, int value)
{
    relayStates[pin] = value;
    relayWriteCounts[pin]++;
}
void delay(unsigned long) {}

int main()
{
    testPumpFullTimeSetsAllEntries();
    testInvalidWaterFailsClosed();
    testInvalidAmbientFailsClosed();
    testNonFiniteAndOutOfRangeTemperaturesFailClosed();
    testInvalidSavedTemperatureIsNormalizedBeforeConversion();
    testValidTemperaturesKeepRequestedState();
    testBrokenPressureStillFailsClosed();
    testForcedRelayWraparound();
    testPhWraparound();
    testBootClearsForcedRelays();
    testBlankChUsesMonotonicTime();
    testBootClearsBlankCh();

    if (failures != 0)
    {
        std::fprintf(stderr, "Pump regression tests: %d failure(s)\n", failures);
        return 1;
    }

    std::puts("Pump regression tests passed");
    return 0;
}
