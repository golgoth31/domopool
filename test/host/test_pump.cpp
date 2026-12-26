#include "Apump.h"
#include <DallasTemperature.h>

#include <cstdio>
#include <string>

SerialStub Serial;

extern int pumpFilterRelayPin;
extern int pumpChRelayPin;

namespace {
int failures = 0;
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
} // namespace

unsigned long now() { return 0; }
unsigned long millis() { return now(); }
void pinMode(int, int) {}
void digitalWrite(int pin, int value)
{
    relayStates[pin] = value;
    relayWriteCounts[pin]++;
}
void delay(unsigned long) {}
void unsetForceCheck() {}
bool stopRelay(const int8_t) { return true; }

int main()
{
    testInvalidWaterFailsClosed();
    testInvalidAmbientFailsClosed();
    testValidTemperaturesKeepRequestedState();
    testBrokenPressureStillFailsClosed();

    if (failures != 0)
    {
        std::fprintf(stderr, "Pump regression tests: %d failure(s)\n", failures);
        return 1;
    }

    std::puts("Pump regression tests passed");
    return 0;
}
