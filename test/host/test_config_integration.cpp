#include "Aconfig.h"
#include "NetworkCommands.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

SerialStub Serial;
extern Preferences prefs;

namespace
{
int failures = 0;
int resetSensorsCalls = 0;

void expect(bool condition, const std::string &message)
{
    if (!condition)
    {
        std::fprintf(stderr, "FAIL: %s\n", message.c_str());
        ++failures;
    }
}

domopool_Config loadedConfig()
{
    prefs.clear();
    domopool_Config config = domopool_Config_init_default;
    loadDefaultConfig(config);
    return config;
}

domopool_Limits validLimits()
{
    domopool_Limits limits = domopool_Limits_init_default;
    limits.wp_min = 200000;
    limits.wp_max = 2000000;
    limits.ph_min = 6.5f;
    limits.ph_max = 8.0f;
    limits.ch_min = 1.0f;
    limits.ch_max = 4.0f;
    limits.ch_temp_threshold_high = 15.0f;
    limits.ch_temp_threshold_low = 14.0f;
    limits.wp_0_derive = 10000;
    limits.tw_min = 2.0f;
    limits.tw_max = 30.0f;
    limits.tamb_min = -2.0f;
    return limits;
}

void enqueueAcknowledgedSetters()
{
    domopool_Mqtt mqtt = domopool_Mqtt_init_default;
    std::snprintf(mqtt.server, sizeof(mqtt.server), "%s", "mqtt.acknowledged");
    expect(enqueueNetworkCommand(NetworkCommandType::MqttSet, mqtt),
           "MQTT setter command enters the real queue");

    domopool_Limits limits = validLimits();
    expect(enqueueNetworkCommand(NetworkCommandType::LimitsSet, limits),
           "limits setter command enters the real queue");
}

void expectAcknowledgedValues(const domopool_Config &config, const char *label)
{
    expect(std::strcmp(config.network.mqtt.server, "mqtt.acknowledged") == 0,
           std::string(label) + ": live MQTT configuration includes the acknowledged setter");
    expect(config.limits.tamb_min == -2.0f && config.limits.ph_min == 6.5f &&
               config.limits.ch_max == 4.0f,
           std::string(label) + ": live limits include the acknowledged setter");
    const String persistedMqtt = prefs.getString("mqtt_server", "");
    expect(std::strcmp(persistedMqtt.c_str(), "mqtt.acknowledged") == 0,
           std::string(label) + ": full save retains the acknowledged MQTT NVS value");
    expect(prefs.getFloat("tamb_min", 0) == -2.0f &&
               prefs.getFloat("ph_min", 0) == 6.5f &&
               prefs.getFloat("ch_max", 0) == 4.0f,
           std::string(label) + ": full save retains all acknowledged limit NVS values");
}

void makePreExistingDirtyConfiguration()
{
    // Simulate a newer NVS writer after the live configuration was loaded.
    // The values match the acknowledged-setter fixture, but no setter command
    // is queued in the terminal-first regressions.
    prefs.putString("mqtt_server", "mqtt.acknowledged");
    prefs.putFloat("tamb_min", -2.0f);
    prefs.putFloat("ph_min", 6.5f);
    prefs.putFloat("ph_max", 8.0f);
    prefs.putFloat("ch_min", 1.0f);
    prefs.putFloat("ch_max", 4.0f);
    markConfigDirty();
}

void expectPreExistingDirtyFixture(const domopool_Config &config)
{
    expect(configNeedsReload(), "terminal-first fixture starts with dirty configuration");
    expect(std::strcmp(config.network.mqtt.server, "mqtt.acknowledged") != 0 &&
               config.limits.tamb_min != -2.0f,
           "terminal-first fixture starts with stale live configuration");
}

void testDirtyTerminalFirstResetSensors()
{
    domopool_Config config = loadedConfig();
    makePreExistingDirtyConfiguration();
    expectPreExistingDirtyFixture(config);
    expect(enqueueNetworkCommand(NetworkCommandType::ResetSensors, 0, 0),
           "terminal-first ResetSensors enters the real queue");

    processNetworkCommands(config);

    expect(resetSensorsCalls == 1, "terminal-first ResetSensors runs exactly once");
    expectAcknowledgedValues(config, "pre-existing dirty/terminal-first ResetSensors");
}

void testDirtyTerminalFirstReboot()
{
    domopool_Config config = loadedConfig();
    makePreExistingDirtyConfiguration();
    expectPreExistingDirtyFixture(config);
    expect(enqueueNetworkCommand(NetworkCommandType::Reboot, 0, 0),
           "terminal-first Reboot enters the real queue");

    processNetworkCommands(config);

    processNetworkCommands(config);
    expect(config.alarms.reboot, "terminal-first Reboot reaches the main loop");
    expectAcknowledgedValues(config, "pre-existing dirty/terminal-first Reboot");
}

void testSetterBeforeResetSensors()
{
    domopool_Config config = loadedConfig();
    enqueueAcknowledgedSetters();
    expect(enqueueNetworkCommand(NetworkCommandType::ResetSensors, 0, 0),
           "ResetSensors enters the real queue");

    processNetworkCommands(config);

    expect(resetSensorsCalls == 1, "ResetSensors runs exactly once");
    expectAcknowledgedValues(config, "setter/ResetSensors batch");
}

void testSetterBeforeReboot()
{
    domopool_Config config = loadedConfig();
    enqueueAcknowledgedSetters();
    expect(enqueueNetworkCommand(NetworkCommandType::Reboot, 0, 0),
           "Reboot enters the real queue");

    processNetworkCommands(config);

    processNetworkCommands(config);
    expect(config.alarms.reboot, "Reboot reaches the main loop");
    expectAcknowledgedValues(config, "setter/Reboot batch");
}

void testTerminalCommandsWithFailingStorage()
{
    domopool_Config config = loadedConfig();
    prefs.failWrites = true;
    expect(enqueueNetworkCommand(NetworkCommandType::ResetConfig, 0, 0),
           "ResetConfig enters the real queue");
    processNetworkCommands(config);
    processNetworkCommands(config);
    expect(!config.alarms.reboot, "a reset that was not recorded does not reboot");
    expect(enqueueNetworkCommand(NetworkCommandType::RelayStop, 0, 0),
           "commands are accepted again after a failed reset");
    processNetworkCommands(config);

    expect(enqueueNetworkCommand(NetworkCommandType::Reboot, 0, 0), "Reboot is accepted");
    processNetworkCommands(config);
    processNetworkCommands(config);
    expect(config.alarms.reboot, "a reboot does not depend on a working NVS");
    prefs.failWrites = false;
}

void testNvsValidation()
{
    domopool_Config config = loadedConfig();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();

    prefs.putUInt("v_accuracy", 0);
    prefs.putFloat("tamb_min", nan);
    prefs.putFloat("ch_t_high", infinity);
    prefs.putFloat("ch_t_low", nan);
    prefs.putFloat("ph_min", nan);
    prefs.putFloat("ch_max", infinity);
    prefs.putFloat("ph_threshold", nan);
    prefs.putFloat("ch_threshold", infinity);
    pref2config(config);

    expect(config.sensors.wp.v_accuracy == 1000000,
           "zero NVS v_accuracy is replaced by the supported default");
    expect(config.limits.tamb_min == 0.0f,
           "NaN NVS tamb_min is replaced by a finite default");
    expect(config.limits.ch_temp_threshold_high == 15.0f &&
               config.limits.ch_temp_threshold_low == 14.0f,
           "non-finite CH temperature thresholds restore ordered defaults");
    expect(config.limits.ph_min == 0.0f && config.limits.ph_max == 0.0f &&
               config.limits.ch_min == 0.0f && config.limits.ch_max == 0.0f,
           "non-finite pH/CH limits restore finite defaults");
    expect(config.sensors.ph.threshold == 7 && config.sensors.ch.threshold == 0,
           "non-finite NVS sensor thresholds are validated before integer conversion");

    prefs.putUInt("v_accuracy", UINT32_MAX);
    pref2config(config);
    expect(config.sensors.wp.v_accuracy == 1000000,
           "out-of-range NVS v_accuracy is replaced by the supported default");

    prefs.clear();
    prefs.putFloat("ph_min", 9);
    prefs.putFloat("ph_max", 7);
    prefs.putFloat("ch_min", 5);
    prefs.putFloat("ch_max", 4);
    prefs.putFloat("ch_t_high", 10);
    prefs.putFloat("ch_t_low", 14);
    prefs.putUInt("wp_min", 3000000000UL);
    prefs.putUInt("wp_max", 2500000000UL);
    pref2config(config);
    expect(config.limits.ph_min == 0.0f && config.limits.ph_max == 0.0f &&
               config.limits.ch_min == 0.0f && config.limits.ch_max == 0.0f,
           "reversed pH/CH limits are replaced at the NVS boundary");
    expect(config.limits.ch_temp_threshold_high == 15.0f &&
               config.limits.ch_temp_threshold_low == 14.0f,
           "reversed CH temperature thresholds are replaced at the NVS boundary");
    expect(config.limits.wp_min == 200000 && config.limits.wp_max == 2000000,
           "reversed pressure limits are replaced at the NVS boundary");

    prefs.clear();
    prefs.putUInt("wp_min", 2500000000UL);
    prefs.putUInt("wp_max", 3000000000UL);
    pref2config(config);
    expect(config.limits.wp_min == 2500000000UL &&
               config.limits.wp_max == 3000000000UL,
           "ordered pressure limits above INT32_MAX remain supported");
}

void testSetterValidation()
{
    domopool_Config config = loadedConfig();
    domopool_AnalogSensor analog = domopool_AnalogSensor_init_default;
    analog.threshold = 2000000000UL;
    analog.threshold_accuracy = 8;
    analog.vmin = 500000;
    analog.vmax = 4500000;
    analog.v_accuracy = 0;
    prefs.putUInt("v_accuracy", 123456);

    setWP(analog);
    pref2config(config);

    expect(config.sensors.wp.threshold == 2000000000UL,
           "setWP preserves a supported 2,000,000,000 threshold");
    expect(config.sensors.wp.v_accuracy == 1000000,
           "setWP persists a supported non-zero v_accuracy");

    analog.v_accuracy = UINT32_MAX;
    setWP(analog);
    pref2config(config);
    expect(config.sensors.wp.v_accuracy == 1000000,
           "setWP clamps an out-of-range v_accuracy to the supported default");

    analog.adc_pin = 7;
    setWP(analog);
    pref2config(config);
    expect(config.sensors.wp.adc_pin == 3, "setWP replaces an ADC channel that does not exist");

    domopool_Limits limits = validLimits();
    limits.tamb_min = std::numeric_limits<float>::quiet_NaN();
    limits.ch_temp_threshold_high = std::numeric_limits<float>::infinity();
    limits.ph_min = 9;
    limits.ph_max = 7;
    limits.wp_0_derive = 0;
    setLimits(limits);
    pref2config(config);
    expect(config.limits.wp_0_derive == 10000, "setLimits replaces a zero wp_0_derive");
    expect(config.limits.tamb_min == 0.0f &&
               config.limits.ch_temp_threshold_high == 15.0f &&
               config.limits.ch_temp_threshold_low == 14.0f &&
               config.limits.ph_min == 0.0f && config.limits.ph_max == 0.0f,
           "setLimits normalizes non-finite and reversed safety-critical values");
}
} // namespace

void resetSensorsTempAddr(domopool_Config &config)
{
    ++resetSensorsCalls;
    config.sensors.twout.init = false;
    config.sensors.twin.init = false;
    config.sensors.tamb.init = false;
}

unsigned long millis() { return 1000; }

int main(int argc, char **argv)
{
    const std::string mode = argc > 1 ? argv[1] : "--validation";
    if (mode == "--reset-sensors")
    {
        testSetterBeforeResetSensors();
    }
    else if (mode == "--reboot")
    {
        testSetterBeforeReboot();
    }
    else if (mode == "--dirty-reset-sensors")
    {
        testDirtyTerminalFirstResetSensors();
    }
    else if (mode == "--dirty-reboot")
    {
        testDirtyTerminalFirstReboot();
    }
    else if (mode == "--failing-storage")
    {
        testTerminalCommandsWithFailingStorage();
    }
    else if (mode == "--validation")
    {
        testNvsValidation();
        testSetterValidation();
    }
    else
    {
        std::fprintf(stderr, "FAIL: unknown mode %s\n", mode.c_str());
        return 2;
    }

    if (failures != 0)
    {
        std::fprintf(stderr, "FAIL: %d real-Aconfig integration checks failed in %s\n",
                     failures, mode.c_str());
        return 1;
    }
    std::printf("OK: real-Aconfig integration %s passed\n", mode.c_str());
    return 0;
}
