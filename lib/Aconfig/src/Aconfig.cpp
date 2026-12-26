#include "Aconfig.h"
#include "ConfigValidation.h"
#include "SafetyConfigValidation.h"

const char *networkFile = "/network.jsn";
Preferences prefs;
String defaultNtpServer = "fr.pool.ntp.org";
String defaultMQTTServer = "192.168.10.201";
static bool prefsDirty = true;

void markConfigDirty()
{
    prefsDirty = true;
}

bool configNeedsReload()
{
    return prefsDirty;
}

void setConfigPumpTime(domopool_Config &config)
{
    config.states.half_day = false;
    config.states.full_day = false;
    config.states.dynamic = false;

    int16_t timing = prefs.getShort("pumpTiming", 0);
    switch (timing)
    {
    case 1:
        config.pump.timing = domopool_Pump_timing_half_day;
        config.states.half_day = true;
        break;
    case 2:
        config.pump.timing = domopool_Pump_timing_full_day;
        config.states.full_day = true;
        break;

    default:
        config.pump.timing = domopool_Pump_timing_dynamic;
        config.states.dynamic = true;
        break;
    }
}

void pref2config(domopool_Config &config)
{
    prefsDirty = false;
    setConfigPumpTime(config);

    // default not working
    config.global.ack_tone = prefs.getDouble("ack_tone", 4000);
    String ntpServer = prefs.getString("ntp_server", defaultNtpServer);
    String mqttServer = prefs.getString("mqtt_server", defaultMQTTServer);
    strlcpy(config.network.ntp.server, ntpServer.c_str(), sizeof(config.network.ntp.server));
    strlcpy(config.network.mqtt.server, mqttServer.c_str(), sizeof(config.network.mqtt.server));

    // no bug
    config.global.lcd_backlight_duration = prefs.getShort("BacklightTime", 30000);
    config.global.ack_duration = prefs.getInt("ackDuration", 100);
    config.global.wdt_duration = prefs.getInt("wdtDuration", 60);
    config.global.serial_out = prefs.getBool("serialOut", true);
    config.global.display_startup = prefs.getBool("displayStartup", false);
    config.global.force_light = prefs.getBool("forceLight", false);

    config.network.ntp.day_light = prefs.getShort("dayLight", 3600);
    config.network.ntp.timezone = prefs.getShort("timeZone", 3600);
    config.network.dhcp = prefs.getBool("dhcp", true);
    config.network.allow_post = prefs.getBool("allowPost", true);
    config.network.mqtt.enabled = prefs.getBool("mqtt_enabled", false);

    config.sensors.ph.enabled = prefs.getBool("ph_enabled", false);
    config.sensors.ph.threshold = normalizeRangedUint32Float(
        prefs.getFloat("ph_threshold", 7.4), 0, 14, 7);
    config.sensors.ph.threshold_accuracy = normalizePressureAccuracy(
        prefs.getShort("ph_t_accuracy", 0), 0);
    config.sensors.ph.vmin = normalizeUint32Float(prefs.getFloat("ph_vmin", 0), 0);
    config.sensors.ph.vmax = normalizeUint32Float(prefs.getFloat("ph_vmax", 0), 0);
    if (config.sensors.ph.vmin > config.sensors.ph.vmax)
    {
        config.sensors.ph.vmin = 0;
        config.sensors.ph.vmax = 0;
    }
    config.sensors.ph.adc_pin = prefs.getShort("ph_adc_pin", 2);
    config.sensors.ph.precision_factor = nonzeroFactor(prefs.getShort("ph_prec_fact", 100), 100);
    config.sensors.ph.auto_cal = prefs.getBool("ph_auto_cal", true);

    config.sensors.ch.enabled = prefs.getBool("ch_enabled", false);
    config.sensors.ch.threshold = normalizeRangedUint32Float(
        prefs.getFloat("ch_threshold", 0), 0, MAX_CH_CONFIG_VALUE, 0);
    config.sensors.ch.threshold_accuracy = normalizePressureAccuracy(
        prefs.getShort("ch_t_accuracy", 0), 0);
    config.sensors.ch.vmin = normalizeUint32Float(prefs.getFloat("ch_vmin", 0), 0);
    config.sensors.ch.vmax = normalizeUint32Float(prefs.getFloat("ch_vmax", 0), 0);
    if (config.sensors.ch.vmin > config.sensors.ch.vmax)
    {
        config.sensors.ch.vmin = 0;
        config.sensors.ch.vmax = 0;
    }
    config.sensors.ch.adc_pin = prefs.getShort("ch_adc_pin", 1);
    config.sensors.ch.precision_factor = nonzeroFactor(prefs.getShort("ch_prec_fact", 100), 100);
    config.sensors.ch.auto_cal = prefs.getBool("ch_auto_cal", true);

    config.sensors.wp.enabled = prefs.getBool("wp_enabled", false);
    config.sensors.wp.threshold = prefs.getUInt("wp_threshold", 500000);
    config.sensors.wp.threshold_accuracy = normalizePressureAccuracy(
        prefs.getShort("wp_t_accuracy", 8), 8);
    config.sensors.wp.vmin = prefs.getUInt("wp_vmin", 500000);
    config.sensors.wp.vmax = prefs.getUInt("wp_vmax", 4500000);
    config.sensors.wp.v_accuracy = prefs.getUInt("v_accuracy", DEFAULT_V_ACCURACY);
    normalizeWpSensorConfig(config.sensors.wp);
    config.sensors.wp.adc_pin = prefs.getShort("wp_adc_pin", 3);
    config.sensors.wp.precision_factor = nonzeroFactor(prefs.getShort("wp_prec_fact", 100), 100);
    config.sensors.wp.auto_cal = prefs.getBool("wp_auto_cal", true);

    config.sensors.wait_for_conversion = prefs.getBool("waitConvertion", true);
    config.sensors.temp_resolution = prefs.getShort("tempResolution", 12);
    config.sensors.precision_factor = nonzeroFactor(prefs.getShort("precisonFact", 10), 10);
    config.sensors.twin.enabled = prefs.getBool("twin_enabled", false);
    config.sensors.twin.init = prefs.getBool("twin_init", false);
    config.sensors.twout.enabled = true;
    config.sensors.twout.init = prefs.getBool("twout_init", false);
    config.sensors.tamb.enabled = true;
    config.sensors.tamb.init = prefs.getBool("tamb_init", false);
    config.sensors.adc_mode = prefs.getShort("adcMode", 1);
    config.sensors.adc_datarate = prefs.getShort("adcDatarate", 1);
    config.sensors.adc_gain = prefs.getShort("adcGain", 1);

    config.pump.force_filter = prefs.getBool("forceFilter", false);
    config.pump.force_ph = prefs.getBool("forcePH", false);
    config.pump.force_ch = prefs.getBool("forceCH", false);
    config.pump.automatic = prefs.getBool("auto", true);
    config.states.automatic = config.pump.automatic;
    config.pump.recover = prefs.getBool("recover", false);
    config.pump.force_check = prefs.getBool("forceCheck", false);
    config.pump.force_duration = normalizeForceDuration(prefs.getShort("forceDuration", 0));
    config.pump.force_start_time = prefs.getUInt("forceStartTime", 0);

    config.limits.ch_min = prefs.getFloat("ch_min", 0);
    config.limits.ch_max = prefs.getFloat("ch_max", 0);
    config.limits.ph_min = prefs.getFloat("ph_min", 0);
    config.limits.ph_max = prefs.getFloat("ph_max", 0);
    config.limits.wp_min = prefs.getUInt("wp_min", 200000);
    config.limits.wp_max = prefs.getUInt("wp_max", 2000000);
    config.limits.ch_temp_threshold_high = prefs.getFloat("ch_t_high", 15);
    config.limits.ch_temp_threshold_low = prefs.getFloat("ch_t_low", 14);
    config.limits.ch_wait_before_allow = prefs.getShort("ch_wait_allow", 24);
    config.limits.ch_wait_before_deny = prefs.getShort("ch_wait_deny", 24);
    config.limits.wp_0_derive = prefs.getUInt("wp_0_derive", 10000);
    config.limits.tw_min = prefs.getFloat("tw_min", 2);
    config.limits.tw_max = prefs.getFloat("tw_max", 30);
    config.limits.tamb_min = prefs.getFloat("tamb_min", 0);

    normalizeSafetyLimits(config.limits);

    config.alarms.reboot = prefs.getBool("reboot", false);
}

bool initConfig()
{
    Serial.println(F("[Conf] Loading configuration..."));
    if (!prefs.begin("domopool"))
    {
        Serial.println(F("[Conf] Unable to start preferences"));
        return false;
    }
    return true;
}

void loadDefaultConfig(domopool_Config &config)
{
    // domopool_Config_init_zero();
    config.has_alarms = true;
    config.alarms.has_ads1115 = true;
    config.has_global = true;
    config.has_metrics = true;
    config.has_network = true;
    config.network.has_mqtt = true;
    config.network.has_ntp = true;
    config.has_pump = true;
    config.has_sensors = true;
    config.sensors.has_ch = true;
    config.sensors.has_ph = true;
    config.sensors.has_tamb = true;
    config.sensors.has_twin = true;
    config.sensors.has_twout = true;
    config.sensors.has_wp = true;
    config.has_states = true;
    config.has_tests = true;
    config.has_limits = true;
    config.alarms.has_mqtt = true;
    boolean init = prefs.getBool("init", false);
    if (!init)
    {
        Serial.println(F("[Conf] Preferences not set; using default."));
        prefs.clear();
        Serial.print("[Conf] free entries: ");
        Serial.println(prefs.freeEntries());
        prefs.putBool("init", true);

        prefs.putDouble("ack_tone", 4000);
        prefs.putString("ntp_server", defaultNtpServer);
        prefs.putString("mqtt_server", defaultMQTTServer);
        prefs.putFloat("ph_threshold", 7.4);
    }
    pref2config(config);
    config.states.startup = true;
    Serial.println(F("[Conf] Done"));
}

void config2pref(domopool_Config &config)
{
    markConfigDirty();
    if (config.sensors.ph.threshold > 14)
    {
        config.sensors.ph.threshold = 7;
    }
    config.sensors.ph.threshold_accuracy = normalizePressureAccuracy(
        config.sensors.ph.threshold_accuracy, 0);
    if (config.sensors.ph.vmin > config.sensors.ph.vmax)
    {
        config.sensors.ph.vmin = 0;
        config.sensors.ph.vmax = 0;
    }
    if (config.sensors.ch.threshold > static_cast<uint32_t>(MAX_CH_CONFIG_VALUE))
    {
        config.sensors.ch.threshold = 0;
    }
    config.sensors.ch.threshold_accuracy = normalizePressureAccuracy(
        config.sensors.ch.threshold_accuracy, 0);
    if (config.sensors.ch.vmin > config.sensors.ch.vmax)
    {
        config.sensors.ch.vmin = 0;
        config.sensors.ch.vmax = 0;
    }
    normalizeWpSensorConfig(config.sensors.wp);
    normalizeSafetyLimits(config.limits);
    prefs.putBool("dhcp", config.network.dhcp);
    prefs.putBool("allowPost", config.network.allow_post);
    prefs.putBool("twin_enabled", config.sensors.twin.enabled);
    prefs.putBool("waitConvertion", config.sensors.wait_for_conversion);
    prefs.putShort("tempResolution", config.sensors.temp_resolution);
    prefs.putShort("precisonFact", config.sensors.precision_factor);
    prefs.putBool("ph_enabled", config.sensors.ph.enabled);
    prefs.putFloat("ph_threshold", config.sensors.ph.threshold);
    prefs.putShort("ph_t_accuracy", config.sensors.ph.threshold_accuracy);
    prefs.putFloat("ph_vmin", config.sensors.ph.vmin);
    prefs.putFloat("ph_vmax", config.sensors.ph.vmax);
    prefs.putShort("ph_adc_pin", config.sensors.ph.adc_pin);
    prefs.putShort("ph_prec_fact", config.sensors.ph.precision_factor);
    prefs.putBool("ph_auto_cal", config.sensors.ph.auto_cal);
    prefs.putBool("ch_enabled", config.sensors.ch.enabled);
    prefs.putFloat("ch_threshold", config.sensors.ch.threshold);
    prefs.putShort("ch_t_accuracy", config.sensors.ch.threshold_accuracy);
    prefs.putFloat("ch_vmin", config.sensors.ch.vmin);
    prefs.putFloat("ch_vmax", config.sensors.ch.vmax);
    prefs.putShort("ch_adc_pin", config.sensors.ch.adc_pin);
    prefs.putShort("ch_prec_fact", config.sensors.ch.precision_factor);
    prefs.putBool("ch_auto_cal", config.sensors.ch.auto_cal);
    prefs.putBool("wp_enabled", config.sensors.wp.enabled);
    prefs.putUInt("wp_threshold", config.sensors.wp.threshold);
    prefs.putShort("wp_t_accuracy", config.sensors.wp.threshold_accuracy);
    prefs.putUInt("wp_vmin", config.sensors.wp.vmin);
    prefs.putUInt("wp_vmax", config.sensors.wp.vmax);
    prefs.putUInt("v_accuracy", config.sensors.wp.v_accuracy);
    prefs.putShort("wp_adc_pin", config.sensors.wp.adc_pin);
    prefs.putShort("wp_prec_fact", config.sensors.wp.precision_factor);
    prefs.putBool("wp_auto_cal", config.sensors.wp.auto_cal);
    prefs.putShort("BacklightTime", config.global.lcd_backlight_duration);
    prefs.putDouble("ack_tone", config.global.ack_tone);
    prefs.putInt("ackDuration", config.global.ack_duration);
    prefs.putInt("wdtDuration", config.global.wdt_duration);
    prefs.putBool("serialOut", config.global.serial_out);
    prefs.putBool("displayStartup", config.global.display_startup);
    prefs.putShort("dayLight", config.network.ntp.day_light);
    prefs.putShort("timeZone", config.network.ntp.timezone);
    prefs.putString("ntp_server", config.network.ntp.server);
    prefs.putBool("forceFilter", config.pump.force_filter);
    prefs.putBool("forcePH", config.pump.force_ph);
    prefs.putBool("forceCH", config.pump.force_ch);
    prefs.putBool("forceLight", config.global.force_light);
    prefs.putBool("forceCheck", config.pump.force_check);
    prefs.putShort("forceDuration", config.pump.force_duration);
    prefs.putUInt("forceStartTime", config.pump.force_start_time);
    prefs.putString("mqtt_server", config.network.mqtt.server);
    prefs.putBool("mqtt_enabled", config.network.mqtt.enabled);
    prefs.putFloat("ch_min", config.limits.ch_min);
    prefs.putFloat("ch_max", config.limits.ch_max);
    prefs.putFloat("ph_min", config.limits.ph_min);
    prefs.putFloat("ph_max", config.limits.ph_max);
    prefs.putUInt("wp_min", config.limits.wp_min);
    prefs.putUInt("wp_max", config.limits.wp_max);
    prefs.putFloat("ch_t_high", config.limits.ch_temp_threshold_high);
    prefs.putFloat("ch_t_low", config.limits.ch_temp_threshold_low);
    prefs.putShort("ch_wait_allow", config.limits.ch_wait_before_allow);
    prefs.putShort("ch_wait_deny", config.limits.ch_wait_before_deny);
    prefs.putUInt("wp_0_derive", config.limits.wp_0_derive);
    prefs.putFloat("tw_min", config.limits.tw_min);
    prefs.putFloat("tw_max", config.limits.tw_max);
    prefs.putFloat("tamb_min", config.limits.tamb_min);
    prefs.putShort("adcMode", config.sensors.adc_mode);
    prefs.putShort("adcDatarate", config.sensors.adc_datarate);
    prefs.putShort("adcGain", config.sensors.adc_gain);
}

void saveConfiguration(domopool_Config &config)
{
    Serial.println(F("[Conf] Saving config to preferences"));
    config2pref(config);
    Serial.println(F("[Conf] Done"));
}

void initConfigData(domopool_Config &config)
{
    config.states.startup = true;
    config.states.filter_on = false;
    config.states.ch_on = false;
    config.states.ph_on = false;
    config.pump.force_filter = false;
    config.pump.force_ch = false;
    config.pump.force_ph = false;
    config.pump.force_duration = 0;
    config.pump.force_start_time = 0;
    prefs.putBool("forceFilter", false);
    prefs.putBool("forceCH", false);
    prefs.putBool("forcePH", false);
    prefs.putShort("forceDuration", 0);
    prefs.putUInt("forceStartTime", 0);
    prefs.putBool("reboot", false);
    config.alarms.reboot = false;
}

bool stopRelay(const int8_t p)
{
    markConfigDirty();
    switch (p)
    {
    case domopool_Relay_names_filter:
        unsetRelayAuto();
        prefs.putBool("forceFilter", false);
        prefs.putBool("forceCH", false);
        prefs.putBool("forcePH", false);
        break;
    case domopool_Relay_names_ch:
        unsetRelayAuto();
        prefs.putBool("forceCH", false);
        break;
    case domopool_Relay_names_ph:
        unsetRelayAuto();
        prefs.putBool("forcePH", false);
        break;
    case domopool_Relay_names_all:
        unsetRelayAuto();
        prefs.putBool("forceFilter", false);
        prefs.putBool("forceCH", false);
        prefs.putBool("forcePH", false);
        break;
    default:
        return false;
        break;
    }
    prefs.putShort("forceDuration", 0);
    return true;
}

bool startRelay(const int8_t p, uint32_t duration)
{
    markConfigDirty();
    switch (p)
    {
    // start filter
    case domopool_Relay_names_filter:
        unsetRelayAuto();
        prefs.putBool("forceFilter", true);
        prefs.putBool("forceCH", false);
        prefs.putBool("forcePH", false);
        break;
    // start ch
    case domopool_Relay_names_ch:
        unsetRelayAuto();
        prefs.putBool("forceFilter", true);
        prefs.putBool("forceCH", true);
        break;
    // start ph
    case domopool_Relay_names_ph:
        unsetRelayAuto();
        prefs.putBool("forceFilter", true);
        prefs.putBool("forcePH", true);
        break;
    // start light
    // case domopool_Relay_names_light:
    //     prefs.putBool("forceLight", true);
    //     break;
    // all relay
    case domopool_Relay_names_all:
        unsetRelayAuto();
        prefs.putBool("forceFilter", true);
        prefs.putBool("forceCH", true);
        prefs.putBool("forcePH", true);
        break;
    default:
        return false;
        break;
    }
    const int32_t boundedDuration = duration > static_cast<uint32_t>(INT32_MAX)
                                        ? INT32_MAX
                                        : static_cast<int32_t>(duration);
    prefs.putShort("forceDuration", normalizeForceDuration(boundedDuration));
    prefs.putUInt("forceStartTime", millis());
    return true;
}

// Auto state
void setRelayAuto()
{
    markConfigDirty();
    prefs.putBool("auto", true);
    prefs.putBool("forceFilter", false);
    prefs.putBool("forceCH", false);
    prefs.putBool("forcePH", false);
    prefs.putShort("forceDuration", 0);
    setForceCheck();
}

void unsetRelayAuto()
{
    markConfigDirty();
    prefs.putBool("auto", false);
    prefs.putShort("forceDuration", 0);
}

void toggleRelayAuto()
{
    if (prefs.getBool("auto", true))
    {
        unsetRelayAuto();
    }
    else
    {
        setRelayAuto();
    }
}

void setPumpTime(const int8_t p)
{
    markConfigDirty();
    int16_t oldTiming = prefs.getShort("pumpTiming", 0);
    int16_t curTiming;

    switch (p)
    {
    case domopool_Pump_timing_half_day:
        curTiming = 1;
        break;
    case domopool_Pump_timing_full_day:
        curTiming = 2;
        break;

    default:
        curTiming = 0;
        break;
    }

    prefs.putShort("pumpTiming", curTiming);
    if (oldTiming == curTiming)
    {
        toggleRelayAuto();
    }
    else
    {
        setRelayAuto();
    }
}

void unsetForceCheck()
{
    markConfigDirty();
    prefs.putBool("forceCheck", false);
}
void setForceCheck()
{
    markConfigDirty();
    prefs.putBool("forceCheck", true);
}
void startMqtt()
{
    markConfigDirty();
    prefs.putBool("mqtt_enabled", true);
}
void stopMqtt()
{
    markConfigDirty();
    prefs.putBool("mqtt_enabled", false);
}
void setMqtt(String server)
{
    markConfigDirty();
    prefs.putString("mqtt_server", server);
}

void resetConfig()
{
    markConfigDirty();
    prefs.putBool("init", false);
}

void reboot()
{
    markConfigDirty();
    Serial.println(F("[WiFi] System asked to reboot"));
    prefs.putBool("reboot", true);
}

void setADC(domopool_Sensors &sens)
{
    markConfigDirty();
    prefs.putShort("adcMode", sens.adc_mode);
    prefs.putShort("adcGain", sens.adc_gain);
    prefs.putShort("adcDatarate", sens.adc_datarate);
}

void setWP(domopool_AnalogSensor &analog)
{
    markConfigDirty();
    normalizeWpSensorConfig(analog);
    prefs.putUInt("wp_threshold", analog.threshold);
    prefs.putShort("wp_t_accuracy", analog.threshold_accuracy);
    prefs.putShort("wp_adc_pin", analog.adc_pin);
    prefs.putUInt("wp_vmin", analog.vmin);
    prefs.putUInt("wp_vmax", analog.vmax);
    prefs.putUInt("v_accuracy", analog.v_accuracy);
    prefs.putBool("wp_auto_cal", analog.auto_cal);
}

void enableWP()
{
    markConfigDirty();
    prefs.putBool("wp_enabled", true);
}

void disableWP()
{
    markConfigDirty();
    prefs.putBool("wp_enabled", false);
}

void setPH(domopool_AnalogSensor &analog)
{
    markConfigDirty();
    if (analog.threshold > 14)
    {
        analog.threshold = 7;
    }
    analog.threshold_accuracy = normalizePressureAccuracy(analog.threshold_accuracy, 0);
    if (analog.vmin > analog.vmax)
    {
        analog.vmin = 0;
        analog.vmax = 0;
    }
    prefs.putFloat("ph_threshold", analog.threshold);
    prefs.putShort("ph_t_accuracy", analog.threshold_accuracy);
    prefs.putShort("ph_adc_pin", analog.adc_pin);
    prefs.putFloat("ph_vmin", analog.vmin);
    prefs.putFloat("ph_vmax", analog.vmax);
    prefs.putBool("ph_auto_cal", analog.auto_cal);
}

void enablePH()
{
    markConfigDirty();
    prefs.putBool("ph_enabled", true);
}

void disablePH()
{
    markConfigDirty();
    prefs.putBool("ph_enabled", false);
}

void setCH(domopool_AnalogSensor &analog)
{
    markConfigDirty();
    if (analog.threshold > static_cast<uint32_t>(MAX_CH_CONFIG_VALUE))
    {
        analog.threshold = 0;
    }
    analog.threshold_accuracy = normalizePressureAccuracy(analog.threshold_accuracy, 0);
    if (analog.vmin > analog.vmax)
    {
        analog.vmin = 0;
        analog.vmax = 0;
    }
    prefs.putFloat("ch_threshold", analog.threshold);
    prefs.putShort("ch_t_accuracy", analog.threshold_accuracy);
    prefs.putShort("ch_adc_pin", analog.adc_pin);
    prefs.putFloat("ch_vmin", analog.vmin);
    prefs.putFloat("ch_vmax", analog.vmax);
    prefs.putBool("ch_auto_cal", analog.auto_cal);
}

void enableCH()
{
    markConfigDirty();
    prefs.putBool("ch_enabled", true);
}

void disableCH()
{
    markConfigDirty();
    prefs.putBool("ch_enabled", false);
}

void setLimits(domopool_Limits &limits)
{
    markConfigDirty();
    normalizeSafetyLimits(limits);
    prefs.putFloat("ch_min", limits.ch_min);
    prefs.putFloat("ch_max", limits.ch_max);
    prefs.putFloat("ph_min", limits.ph_min);
    prefs.putFloat("ph_max", limits.ph_max);
    prefs.putUInt("wp_min", limits.wp_min);
    prefs.putUInt("wp_max", limits.wp_max);
    prefs.putFloat("ch_t_high", limits.ch_temp_threshold_high);
    prefs.putFloat("ch_t_low", limits.ch_temp_threshold_low);
    prefs.putShort("ch_wait_allow", limits.ch_wait_before_allow);
    prefs.putShort("ch_wait_deny", limits.ch_wait_before_deny);
    prefs.putUInt("wp_0_derive", limits.wp_0_derive);
    prefs.putFloat("tw_min", limits.tw_min);
    prefs.putFloat("tw_max", limits.tw_max);
    prefs.putFloat("tamb_min", limits.tamb_min);
}

void alarms2doc(domopool_Config &config, JsonDocument &doc)
{
    // doc["alarms"]["adsNotConnect"] = config.alarms.ads1115.not_connected;
    // doc["alarms"]["adsNotReady"] = config.alarms.ads1115.not_ready;
    // doc["alarms"]["adsNotStarted"] = config.alarms.ads1115.not_started;
    doc["ch"] = config.alarms.ch;
    doc["filter"] = config.alarms.filter;
    // doc["alarms"]["mqttMetrics"] = config.alarms.mqtt.metrics;
    // doc["alarms"]["mqttStates"] = config.alarms.mqtt.states;
    // doc["alarms"]["mqttAlarms"] = config.alarms.mqtt.alarms;
    doc["ph"] = config.alarms.ph;
    doc["rtc"] = config.alarms.rtc;
    doc["tambFrost"] = config.alarms.tamb_frost;
    doc["twFrost"] = config.alarms.tw_frost;
    // doc["alarms"]["twHigh"] = config.alarms.tw_high;
    doc["wpBroken"] = config.alarms.wp_broken;
    doc["wpHigh"] = config.alarms.wp_high;
    // doc["wpHighValue"] = config.alarms.wp_high_value;
    doc["wpLow"] = config.alarms.wp_low;
    doc["wpValue"] = config.alarms.wp_value;
    doc["reboot"] = config.alarms.reboot;
}

void metrics2doc(domopool_Config &config, JsonDocument &doc)
{
    doc["overChTempDuration"] = config.metrics.over_ch_t_high_duration;
    doc["underChTempDuration"] = config.metrics.under_ch_t_low_duration;
    doc["ch"] = config.metrics.ch;
    doc["ph"] = config.metrics.ph;
    doc["wp"] = config.metrics.wp;
    doc["wpVolt"] = config.metrics.wp_volt;
    doc["time"] = config.metrics.time;
}

void temps2doc(domopool_Config &config, JsonDocument &doc)
{
    doc["tamb"] = config.metrics.tamb;
    doc["twater"] = config.metrics.twater;
    doc["hour"] = config.metrics.hour;
    doc["savedTwater"] = config.metrics.saved_twater;
}

void states2doc(domopool_Config &config, JsonDocument &doc)
{
    doc["filterOn"] = config.states.filter_on;
    doc["phOn"] = config.states.ph_on;
    doc["chOn"] = config.states.ch_on;
    doc["automatic"] = config.states.automatic;
    doc["startup"] = config.states.startup;
    doc["ntp"] = config.states.ntp;
    doc["rtc"] = config.states.rtc;
    doc["netActive"] = config.states.net_active;
    doc["lightOn"] = config.states.light_on;
    doc["dynamic"] = config.states.dynamic;
    doc["halfDay"] = config.states.half_day;
    doc["fullDay"] = config.states.full_day;
}
