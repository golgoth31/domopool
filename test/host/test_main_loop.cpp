// Runs the real setup() and loop() with the real sensor, pump and configuration
// code. Only the hardware, the display, the network and the clock are stubbed.
#include <ADS1X15.h>
#include <Aconfig.h>
#include <Apump.h>
#include <Asensors.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <esp_task_wdt.h>

#include <cstdio>
#include <functional>
#include <string>
#include <sys/wait.h>
#include <unistd.h>

SerialStub Serial;
WireStub Wire;

extern ADS1115 ads;
extern DallasTemperature tempSensors;
extern domopool_Config config;
extern Preferences prefs;

void setup();
void loop();

namespace
{
constexpr int FILTER = 13;
constexpr int PH = 32;
constexpr int CH = 33;
constexpr int LIGHT = 16;
constexpr float IDLE_VOLTAGE = 0.5f;    // 0 bar
constexpr float RUNNING_VOLTAGE = 0.7f; // between wp_min and wp_max
constexpr float RESIDUAL_VOLTAGE = 0.8f;
constexpr float HIGH_VOLTAGE = 1.1f;

int failures = 0;
unsigned long fakeMillis = 0;
int fakeHour = 12;
int relays[64];
int relayOnWrites[64];
int restarts = 0;
int ntpRefreshes = 0;
int networkStarts = 0;
bool networkUp = true;
int wdtReconfigureResult = ESP_OK;
int wdtInitResult = ESP_OK;
int wdtAddResult = ESP_OK;
int wdtInits = 0;
int wdtResets = 0;
esp_task_wdt_config_t wdtConfig{};

void expect(bool condition, const std::string &message)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message.c_str());
        ++failures;
    }
}

bool on(int pin) { return relays[pin] == LOW; }

void tick(int count = 1)
{
    for (int i = 0; i < count; ++i)
    {
        fakeMillis += 2000;
        loop();
    }
}

void boot()
{
    tempSensors.readByAddress = true;
    tempSensors.deviceCount = 2;
    tempSensors.deviceAddresses[0][0] = 40;
    tempSensors.deviceAddresses[1][0] = 41;
    tempSensors.readings[0] = 20;
    tempSensors.readings[1] = 15;
    ads.voltage = IDLE_VOLTAGE;
    setup();
}

// Boot with pressure protection enabled and leave the startup blanking.
void bootProtected()
{
    prefs.putBool("wp_enabled", true);
    prefs.putBool("auto", false);
    boot();
    tick(6);
}

void force(int8_t relay)
{
    startRelay(relay, 0);
}

void resetAlarms()
{
    config.alarms = domopool_Alarms_init_default;
}

void testBootKeepsRelaysOffDuringBlanking()
{
    prefs.putShort("pumpTiming", 2);
    boot();
    expect(!on(FILTER) && !on(CH) && !on(PH) && !on(LIGHT), "setup leaves every relay off");
    tick(4);
    expect(relayOnWrites[FILTER] == 0, "no relay is driven during startup blanking");
    tick(3);
    expect(on(FILTER), "the schedule starts the filter after startup blanking");
}

void testWatchdog()
{
    boot();
    expect(wdtConfig.timeout_ms == 60000 && wdtConfig.trigger_panic,
           "the watchdog panics after 60 seconds");
    expect(wdtInits == 0, "the running watchdog is only reconfigured");
    const int before = wdtResets;
    tick(3);
    expect(wdtResets == before + 3, "each sensor pass feeds the watchdog");
}

void testWatchdogFallbackAndFailures()
{
    wdtReconfigureResult = 1;
    boot();
    tick(1);
    expect(wdtInits == 1 && wdtResets == 1, "the watchdog is initialised when not running");
}

void testWatchdogAddFailure()
{
    wdtAddResult = 1;
    boot();
    tick(3);
    expect(wdtResets == 0, "a watchdog that does not watch the task is never fed");
}

void testWatchdogInitFailure()
{
    wdtReconfigureResult = 1;
    wdtInitResult = 1;
    boot();
    tick(3);
    expect(wdtResets == 0, "a watchdog that did not start is never fed");
}

void testReboot()
{
    boot();
    tick(3);
    expect(restarts == 0, "nothing restarts the board by itself");
    prefs.failWrites = true;
    reboot();
    tick(1);
    expect(restarts == 1, "a reboot request restarts the board even if NVS fails");
}

void testPeriods()
{
    boot();
    int reads = tempSensors.requests;
    tick(6);
    expect(tempSensors.requests == reads, "temperatures are not read every 10 seconds");
    tick(299 - 6);
    expect(tempSensors.requests == reads, "temperatures are not read before 10 minutes");
    tick(2);
    expect(tempSensors.requests == reads + 1, "temperatures are read every 10 minutes");

    expect(ntpRefreshes == 0, "the clock is not refreshed before 30 minutes");
    tick(600);
    expect(ntpRefreshes == 1, "the clock is refreshed every 30 minutes");

    force(domopool_Relay_names_filter);
    tick(16);
    reads = tempSensors.requests;
    tick(15);
    expect(tempSensors.requests == reads + 1,
           "temperatures are read every 30 seconds during a forced run");
}

void testNetworkIsRestarted()
{
    networkUp = false;
    boot();
    expect(networkStarts == 1, "setup starts the network");
    tick(895);
    expect(networkStarts == 1, "the network is not restarted before 30 minutes");
    tick(10);
    expect(networkStarts == 2, "a lost network is restarted after 30 minutes");
}

void testDryPumpStaysOff()
{
    bootProtected();
    force(domopool_Relay_names_all);
    tick(1);
    expect(on(FILTER) && on(CH), "a forced run starts");
    tick(3);
    expect(!on(FILTER) && !on(CH) && config.alarms.wp_low, "a dry pump trips and stops");
    const int starts = relayOnWrites[FILTER];
    tick(200);
    expect(relayOnWrites[FILTER] == starts && config.alarms.wp_low,
           "a dry pump never restarts by itself");

    resetAlarms();
    ads.voltage = RUNNING_VOLTAGE;
    tick(5);
    expect(on(FILTER), "resetting the alarms allows a new start");
}

void testBlockedOutletKeepsProtection()
{
    bootProtected();
    ads.voltage = RUNNING_VOLTAGE;
    force(domopool_Relay_names_filter);
    tick(5);
    expect(on(FILTER), "normal pressure keeps the pump running");
    ads.voltage = HIGH_VOLTAGE;
    tick(1);
    expect(!on(FILTER) && config.alarms.wp_high, "high pressure stops the pump at once");

    const int starts = relayOnWrites[FILTER];
    ads.voltage = RESIDUAL_VOLTAGE;
    tick(100);
    expect(config.sensors.wp.enabled && prefs.getBool("wp_enabled", false),
           "residual pressure never disables the protection");
    expect(relayOnWrites[FILTER] == starts, "a blocked pump never restarts by itself");
}

void testUnpluggedPressureSensorBlocksStart()
{
    bootProtected();
    ads.voltage = 0;
    tick(20);
    expect(config.alarms.wp_broken && prefs.getBool("wp_enabled", false),
           "an unplugged sensor is reported and the protection stays enabled");
    const int starts = relayOnWrites[FILTER];
    force(domopool_Relay_names_filter);
    tick(20);
    expect(relayOnWrites[FILTER] == starts, "the pump does not start without a working sensor");

    ads.voltage = IDLE_VOLTAGE;
    tick(1);
    expect(on(FILTER), "the pump starts once the sensor works again");
}

void testSensorResetKeepsFiltration()
{
    prefs.putShort("pumpTiming", 2);
    boot();
    tick(8);
    expect(on(FILTER), "fixture filters");
    resetSensorsTempAddr(config);
    tick(1);
    expect(!sensorRegistrationPending() && on(FILTER),
           "probes are registered again on the next pass");
    tick(400);
    expect(on(FILTER) && config.metrics.twater == 20,
           "resetting the probe addresses does not stop filtration");
}

void testLostProbes()
{
    prefs.putShort("pumpTiming", 2);
    boot();
    tick(8);
    tempSensors.readings[1] = DEVICE_DISCONNECTED_C;
    tick(400);
    expect(on(FILTER), "losing the ambient probe does not stop filtration");

    tempSensors.readings[1] = 15;
    tempSensors.readings[0] = DEVICE_DISCONNECTED_C;
    tick(400);
    expect(!on(FILTER), "losing the water probe stops filtration");
    tempSensors.readings[0] = 20;
    tick(16);
    expect(on(FILTER), "filtration resumes within about 30 seconds, not at the next hour");

    tempSensors.readings[0] = DEVICE_DISCONNECTED_C;
    tempSensors.readings[1] = -5;
    tick(400);
    expect(on(FILTER) && !on(CH), "frost protection works without the water probe");
}

void testDisablingPhStopsDosing()
{
    prefs.putBool("ph_enabled", true);
    boot();
    tick(6);
    force(domopool_Relay_names_ph);
    tick(2);
    expect(on(PH), "fixture doses pH");
    disablePH();
    tick(1);
    expect(!on(PH) && on(FILTER), "disabling pH stops the dosing pump only");
}

void testFailedStopWrite()
{
    boot();
    tick(6);
    force(domopool_Relay_names_all);
    tick(2);
    expect(on(FILTER) && on(CH), "fixture runs");
    prefs.failWrites = true;
    stopRelay(domopool_Relay_names_all);
    tick(40);
    expect(!on(FILTER) && !on(CH), "a stop works although NVS fails");
}

void testForcedRunExpires()
{
    boot();
    tick(6);
    startRelay(domopool_Relay_names_filter, 1);
    tick(29);
    expect(on(FILTER), "a one minute run is still active before a minute");
    tick(3);
    expect(!on(FILTER), "a one minute run physically stops the relay");
}

struct Scenario
{
    const char *name;
    void (*run)();
};

const Scenario scenarios[] = {
    {"boot", testBootKeepsRelaysOffDuringBlanking},
    {"watchdog", testWatchdog},
    {"watchdog fallback", testWatchdogFallbackAndFailures},
    {"watchdog add failure", testWatchdogAddFailure},
    {"watchdog init failure", testWatchdogInitFailure},
    {"reboot", testReboot},
    {"periods", testPeriods},
    {"network restart", testNetworkIsRestarted},
    {"dry pump", testDryPumpStaysOff},
    {"blocked outlet", testBlockedOutletKeepsProtection},
    {"unplugged pressure sensor", testUnpluggedPressureSensorBlocksStart},
    {"sensor reset", testSensorResetKeepsFiltration},
    {"lost probes", testLostProbes},
    {"pH disable", testDisablingPhStopsDosing},
    {"failed stop write", testFailedStopWrite},
    {"forced run expiry", testForcedRunExpires},
};
} // namespace

unsigned long now() { return 0; }
unsigned long millis() { return fakeMillis; }
int hour() { return fakeHour; }
void delay(unsigned long) {}
void pinMode(int, int) {}
void digitalWrite(int pin, int value)
{
    relays[pin] = value;
    if (value == LOW)
    {
        ++relayOnWrites[pin];
    }
}

int esp_task_wdt_reconfigure(const esp_task_wdt_config_t *value)
{
    wdtConfig = *value;
    return wdtReconfigureResult;
}
int esp_task_wdt_init(const esp_task_wdt_config_t *)
{
    ++wdtInits;
    return wdtInitResult;
}
int esp_task_wdt_add(void *) { return wdtAddResult; }
int esp_task_wdt_reset()
{
    ++wdtResets;
    return ESP_OK;
}
void esp_restart() { ++restarts; }

void initSystemTime(domopool_Config &, int, int) {}
void setSytemTime(domopool_Config &) { ++ntpRefreshes; }
String printTime(bool) { return String(""); }
void setOtaPassword(const char *) {}
void restartNetwork(const char *, const char *, domopool_Config &value)
{
    ++networkStarts;
    value.states.net_active = networkUp;
}
void handleNetwork(domopool_Config &) {}
void sendMetricsMqtt(domopool_Config &) {}
void sendStatesMqtt(domopool_Config &) {}
void sendAlarmsMqtt(domopool_Config &) {}
void sendTempsMqtt(domopool_Config &) {}

int main()
{
    // The firmware keeps its state in globals, so each scenario gets a process.
    int failed = 0;
    for (const Scenario &scenario : scenarios)
    {
        std::fflush(nullptr);
        const pid_t child = fork();
        if (child == 0)
        {
            // An uninitialised NVS would be wiped by setup().
            prefs.putBool("init", true);
            scenario.run();
            std::fflush(nullptr);
            _exit(failures == 0 ? 0 : 1);
        }
        int status = 0;
        if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
            WEXITSTATUS(status) != 0)
        {
            std::fprintf(stderr, "FAIL: scenario %s\n", scenario.name);
            ++failed;
        }
    }
    if (failed != 0)
    {
        return 1;
    }
    std::puts("OK: main loop safety scenarios passed");
    return 0;
}
