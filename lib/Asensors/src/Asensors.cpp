#include "Asensors.h"
#include "DeviceAddress.h"
#include "PressureAlarm.h"
#include "ConfigValidation.h"
#include "MonotonicTime.h"
#include "TemperatureSafety.h"
#include <TimeLib.h>
#include <Wire.h>

Preferences sensPrefs;

// domopool-proto stores wp_volt as uint32, so use an explicit invalid sentinel
// rather than NaN when no fresh pressure voltage is available.
constexpr uint32_t INVALID_WP_VOLT = UINT32_MAX;

const char *twout = "twout";
const char *twin = "twin";
const char *tamb = "tamb";
uint8_t blankFilterStart = 0;
uint8_t blankMaxNumber = 1;

// Residual pressure decays after the pump stops: do not calibrate on it.
constexpr uint32_t WP_SETTLE_MS = 30000;
static bool filterSeenOn = false;
static uint32_t filterLastOnMs = 0;
static bool registrationPending = false;

static void sensorPrefKey(char *key, size_t len, const char *temp, uint8_t index)
{
    snprintf(key, len, "%s%u", temp, index);
}

bool checkAddress(DeviceAddress deviceAddress, const char *temp)
{
    bool ret = true;
    char key[12];
    for (uint8_t i = 0; i < 8; i++)
    {
        sensorPrefKey(key, sizeof(key), temp, i);
        if (sensPrefs.getUChar(key, 0) != deviceAddress[i])
        {
            ret = false;
        }
    }
    Serial.print(F("Known "));
    Serial.print(temp);
    Serial.print(": ");
    Serial.print(ret);
    Serial.println();
    return ret;
}

void printAddress(DeviceAddress deviceAddress)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        Serial.print(F("0x"));
        if (deviceAddress[i] < 0x10)
        {
            Serial.print(F("0"));
        }
        Serial.print(deviceAddress[i], HEX);
        if (i < 7)
        {
            Serial.print(F(", "));
        }
    }
}

void printAddressFromPref(const char *temp)
{
    char key[12];
    for (uint8_t i = 0; i < 8; i++)
    {
        sensorPrefKey(key, sizeof(key), temp, i);
        Serial.print(F("0x"));
        if (sensPrefs.getUChar(key, 0) < 0x10)
        {
            Serial.print(F("0"));
        }
        Serial.print(sensPrefs.getUChar(key, 0), HEX);
        if (i < 7)
        {
            Serial.print(F(", "));
        }
    }
}

void registerDevices(domopool_Config &config, DallasTemperature &tempSensors)
{
    DeviceAddress deviceAddress;
    int num = tempSensors.getDeviceCount();

    Serial.print(F("[Sens] Found "));
    Serial.print(num);
    Serial.println(F(" sensors"));

    bool twout_bool = false;
    bool tamb_bool = false;
    bool twin_bool = false;

    for (int j = 0; j < num; j++)
    {

        bool devOk = tempSensors.getAddress(deviceAddress, j);
        if (devOk)
        {
            Serial.print(F("[Sens] Found ds18b20 address: "));
            printAddress(deviceAddress);
            Serial.println();

            twout_bool = checkAddress(deviceAddress, twout);
            tamb_bool = checkAddress(deviceAddress, tamb);
            if (config.sensors.twin.enabled)
            {
                twin_bool = checkAddress(deviceAddress, twin);
            }

            if (twout_bool)
            {
                if (storeDeviceAddress(deviceAddress, config.sensors.twout.addr,
                                        sizeof(config.sensors.twout.addr)))
                {
                    config.sensors.twout.init = true;
                }
                else
                {
                    config.sensors.twout.init = false;
                    Serial.println(F("[Sens] Failed to format twout address"));
                }
                continue;
            }
            else if (!config.sensors.twout.init && !tamb_bool && !twin_bool)
            {

                Serial.print(F("[Sens] twout read address: "));
                char key[12];
                for (uint8_t i = 0; i < 8; i++)
                {
                    sensorPrefKey(key, sizeof(key), twout, i);
                    sensPrefs.putUChar(key, deviceAddress[i]);
                }
                if (storeDeviceAddress(deviceAddress, config.sensors.twout.addr,
                                        sizeof(config.sensors.twout.addr)))
                {
                    config.sensors.twout.init = true;
                }
                else
                {
                    config.sensors.twout.init = false;
                    Serial.println(F("[Sens] Failed to format twout address"));
                }
                printAddress(deviceAddress);

                Serial.println();
                // Serial.print(F("[Sens] twout eeprom address: "));
                // printAddressFromEeprom(twoutOffset);
                // Serial.println();

                continue;
            }

            if (tamb_bool)
            {
                if (storeDeviceAddress(deviceAddress, config.sensors.tamb.addr,
                                        sizeof(config.sensors.tamb.addr)))
                {
                    config.sensors.tamb.init = true;
                }
                else
                {
                    config.sensors.tamb.init = false;
                    Serial.println(F("[Sens] Failed to format tamb address"));
                }
                continue;
            }
            else if (!config.sensors.tamb.init && !twout_bool && !twin_bool)
            {

                Serial.print(F("[Sens] tamb read address: "));

                char key[12];
                for (uint8_t i = 0; i < 8; i++)
                {
                    sensorPrefKey(key, sizeof(key), tamb, i);
                    sensPrefs.putUChar(key, deviceAddress[i]);
                }
                if (storeDeviceAddress(deviceAddress, config.sensors.tamb.addr,
                                        sizeof(config.sensors.tamb.addr)))
                {
                    config.sensors.tamb.init = true;
                }
                else
                {
                    config.sensors.tamb.init = false;
                    Serial.println(F("[Sens] Failed to format tamb address"));
                }
                printAddress(deviceAddress);

                Serial.println();
                // Serial.print(F("[Sens] tamb eeprom address: "));
                // printAddressFromEeprom(tambOffset);
                // Serial.println();
            }

            if (config.sensors.twin.enabled)
            {

                if (twin_bool)
                {
                    if (storeDeviceAddress(deviceAddress, config.sensors.twin.addr,
                                            sizeof(config.sensors.twin.addr)))
                    {
                        config.sensors.twin.init = true;
                    }
                    else
                    {
                        config.sensors.twin.init = false;
                        Serial.println(F("[Sens] Failed to format twin address"));
                    }
                    continue;
                    continue;
                }
                else if (!config.sensors.twin.init && !twout_bool && !tamb_bool)
                {

                    Serial.print(F("[Sens] twin read address: "));

                    char key[12];
                    for (uint8_t i = 0; i < 8; i++)
                    {
                        sensorPrefKey(key, sizeof(key), twin, i);
                        sensPrefs.putUChar(key, deviceAddress[i]);
                    }
                    if (storeDeviceAddress(deviceAddress, config.sensors.twin.addr,
                                            sizeof(config.sensors.twin.addr)))
                    {
                        config.sensors.twin.init = true;
                    }
                    else
                    {
                        config.sensors.twin.init = false;
                        Serial.println(F("[Sens] Failed to format twin address"));
                    }
                    printAddress(deviceAddress);

                    Serial.println();
                    // Serial.print(F("[Sens] twin eeprom address: "));
                    // printAddressFromEeprom(twinOffset);
                    // Serial.println();
                }
            }
        }
    }
}

float roundVal(float val, uint8_t factor)
{
    if (isInvalidTemp(val)) return DEVICE_DISCONNECTED_C;
    if (factor == 0) return val;
    int abs = static_cast<int>(val * factor);
    // int dec = (val - abs) * 100;
    // if (dec < 25)
    // {
    //     val = abs;
    // }
    // else if (dec >= 25 && dec < 75)
    // {
    //     val = abs + 0.5;
    // }
    // else
    // {
    //     val = abs + 1;
    // }
    return (float)abs / (float)factor;
}

void showAddressFromPref()
{

    Serial.print(F("[Sens] twout pref address: "));
    printAddressFromPref(twout);
    Serial.println();
    Serial.print(F("[Sens] tamb pref address: "));
    printAddressFromPref(tamb);
    Serial.println();
    Serial.print(F("[Sens] twin pref address: "));
    printAddressFromPref(twin);
    Serial.println();
}

void resetSensorsTempAddr(domopool_Config &config)
{
    sensPrefs.clear();
    config.sensors.twout.init = false;
    config.sensors.twin.init = false;
    config.sensors.tamb.init = false;
    registrationPending = true;
}

bool sensorRegistrationPending()
{
    return registrationPending;
}

static void scanAndRegister(domopool_Config &config, DallasTemperature &tempSensors)
{
    tempSensors.begin();

    Serial.println(F("[Sens] Registering addresses..."));

    registerDevices(config, tempSensors);
    registrationPending = false;
}

void initializeDS18B20(domopool_Config &config, DallasTemperature &tempSensors)
{
    sensPrefs.begin("sensors");
    scanAndRegister(config, tempSensors);
    showAddressFromPref();
    tempSensors.setWaitForConversion(config.sensors.wait_for_conversion);
    tempSensors.setResolution(config.sensors.temp_resolution);

    Serial.println(F("[Sens] Setting sensors options..."));
}

bool setADS1115(domopool_Config &config, ADS1115 &ads)
{
    if (ads.isConnected())
    {
        ads.setGain(config.sensors.adc_gain);
        ads.setDataRate(config.sensors.adc_datarate);
        ads.setMode(config.sensors.adc_mode);
        config.alarms.ads1115.not_connected = false;
        return true;
    }
    else
    {
        config.alarms.ads1115.not_connected = true;
        return false;
    }
}

void initializeADS115(domopool_Config &config, ADS1115 &ads, int sda, int scl)
{
    Wire.begin(sda, scl);
    if (ads.begin())
    {
        config.alarms.ads1115.not_started = false;
        if (setADS1115(config, ads))
        {
            ads.requestADC(config.sensors.wp.adc_pin);
            Serial.println(F("[Sens] ADS1115 started"));
        }
    }
    else
    {
        config.alarms.ads1115.not_started = true;
        Serial.println(F("[Sens] ADS1115 not started"));
    };
}

// Called when wp is too far from 0 while the filter pump is stopped.
// The measured voltage becomes the new threshold only if it is within
// vmin +/- threshold_accuracy percent. Below that window the sensor is faulty
// (unplugged or shorted): wp_broken is set, which keeps the pumps off. Above it
// the circuit is still under pressure: the current threshold is kept.
// Pressure protection is never disabled from here; only the user can do that.
uint32_t autoWPThreshold(domopool_Config &config)
{
    const uint32_t accuracy = clampPressureAccuracy(config.sensors.wp.threshold_accuracy);
    const uint64_t vmin = config.sensors.wp.vmin;
    const uint64_t pct = (vmin * static_cast<uint64_t>(accuracy)) / 100;
    const uint32_t l_min = pct >= vmin ? 0 : static_cast<uint32_t>(vmin - pct);
    const uint64_t upper = vmin + pct;
    const uint32_t l_max = upper >= static_cast<uint64_t>(MAX_SCALED_WP_VOLT)
                               ? MAX_SCALED_WP_VOLT
                               : static_cast<uint32_t>(upper);

    // UINT32_MAX remains invalid and must never become a calibration threshold.
    if (config.metrics.wp_volt != INVALID_WP_VOLT && l_min <= l_max &&
        l_min <= config.metrics.wp_volt && config.metrics.wp_volt <= l_max)
    {
        config.alarms.wp_broken = false;
        config.sensors.wp.threshold = config.metrics.wp_volt;
    }
    else if (config.metrics.wp_volt == INVALID_WP_VOLT || config.metrics.wp_volt < l_min)
    {
        config.alarms.wp_broken = true;
    }

    return config.metrics.wp;
}

void getWPAnalog(domopool_Config &config, ADS1115 &ads)
{
    int16_t raw = 0;
    float val = 0;

    if (!setADS1115(config, ads))
    {
        return;
    }

    // get data from ads1115
    if (ads.isReady())
    {
        raw = ads.getValue();
        ads.requestADC(config.sensors.wp.adc_pin);
        val = ads.toVoltage(raw);
        uint32_t scaled = 0;
        if (!scaleWPVoltage(val, config.sensors.wp.v_accuracy, scaled))
        {
            config.alarms.ads1115.not_ready = true;
            config.metrics.wp_volt = INVALID_WP_VOLT;
            return;
        }
        config.metrics.wp_volt = scaled;
        config.alarms.ads1115.not_ready = false;
    }
    else
    {
        config.alarms.ads1115.not_ready = true;
    }
}

// wp_high and wp_low are latched: stopping the pump removes the condition that
// tripped them, so clearing them automatically would restart the pump in a loop.
// They stay set until the alarms are reset (or a reboot).
void getWP(domopool_Config &config, ADS1115 &ads)
{
    getWPAnalog(config, ads);

    if (config.states.filter_on)
    {
        filterSeenOn = true;
        filterLastOnMs = millis();
    }

    // Without protection the alarms are informative only. Do not latch them, or
    // enabling the protection later would block the pump on an old event.
    if (!config.sensors.wp.enabled)
    {
        config.alarms.wp_high = false;
        config.alarms.wp_low = false;
    }

    if (config.alarms.ads1115.not_ready ||
        config.alarms.ads1115.not_connected ||
        config.alarms.ads1115.not_started ||
        config.metrics.wp_volt == INVALID_WP_VOLT)
    {
        config.alarms.wp_broken = true;
        if (!config.alarms.wp_high && !config.alarms.wp_low)
        {
            config.alarms.wp_value = 0;
        }
        config.metrics.wp = 0;
        config.metrics.wp_volt = INVALID_WP_VOLT;
        return;
    }

    config.alarms.wp_broken = false;

    const int64_t wp = pressureDelta(config.metrics.wp_volt, config.sensors.wp.threshold);
    // Keep the signed value for alarms and clamp the unsigned protobuf metric.
    config.metrics.wp = pressureMetric(wp);

    // autocalibrate if we have derived from 0 Bar
    const int64_t derive = static_cast<int64_t>(config.limits.wp_0_derive);
    const bool settled = !filterSeenOn ||
                         elapsedMilliseconds(millis(), filterLastOnMs) >= WP_SETTLE_MS;
    if (!config.states.filter_on && settled && config.sensors.wp.auto_cal &&
        (wp >= derive || wp <= -derive))
    {
        autoWPThreshold(config);
    }

    // Check if we have a high water pressure value
    if (highPressure(wp, config.limits.wp_max))
    {
        config.alarms.wp_high = true;
        config.alarms.wp_value = config.metrics.wp;
    }

    if (lowPressureNotSuspected(config.states.filter_on, wp, config.limits.wp_min))
    {
        blankFilterStart = 0;
    }
    else
    {
        if (blankFilterStart == blankMaxNumber)
        {
            config.alarms.wp_low = true;
            config.alarms.wp_value = config.metrics.wp;
        }
        else
        {
            blankFilterStart++;
        }
    }

    // if (config.tests.enabled)
    // {
    //     config.metrics.wp = config.tests.pressure;
    // }
}

// Read one probe, with one more conversion if the first result is unusable, so a
// single bad bus transaction does not stop filtration.
static float readProbe(DallasTemperature &tempSensors, const char *name)
{
    uint8_t address[8];
    char key[12];
    for (uint8_t i = 0; i < 8; i++)
    {
        sensorPrefKey(key, sizeof(key), name, i);
        address[i] = sensPrefs.getUChar(key, 0);
    }
    float value = tempSensors.getTempC(address);
    if (isInvalidTemp(value))
    {
        tempSensors.requestTemperatures();
        value = tempSensors.getTempC(address);
    }
    return value;
}

void getDS18B20(domopool_Config &config, DallasTemperature &tempSensors)
{
    if (registrationPending)
    {
        scanAndRegister(config, tempSensors);
        tempSensors.setResolution(config.sensors.temp_resolution);
    }

    bool waterOk = false;
    bool tambOk = false;

    if (!config.tests.enabled)
    {
        tempSensors.requestTemperatures();
        float twout_val = readProbe(tempSensors, twout);
        Serial.print(F("[Sens] twout temp: "));
        if (isInvalidTemp(twout_val))
        {
            Serial.print("could not read twout temperature data");
        }
        else
        {
            Serial.print(twout_val);
        }
        Serial.println();
        float tempMoy = twout_val;
        waterOk = !isInvalidTemp(twout_val);

        if (config.sensors.twin.enabled)
        {
            float twin_val = readProbe(tempSensors, twin);
            Serial.print(F("[Sens] twin temp: "));
            if (isInvalidTemp(twin_val))
            {
                Serial.print("could not read twin");
            }
            else
            {
                Serial.print(twin_val);
            }
            Serial.println();
            if (waterOk && !isInvalidTemp(twin_val))
            {
                tempMoy = (twout_val + twin_val) / 2;
            }
            else if (!isInvalidTemp(twin_val))
            {
                tempMoy = twin_val;
                waterOk = true;
            }
        }

        if (waterOk)
        {
            config.metrics.twater = roundVal(tempMoy, config.sensors.precision_factor);
        }

        float tamb_val = readProbe(tempSensors, tamb);
        Serial.print(F("[Sens] tamb temp: "));
        tambOk = !isInvalidTemp(tamb_val);
        if (!tambOk)
        {
            Serial.print("could not read tamb");
        }
        else
        {
            config.metrics.tamb = roundVal(tamb_val, config.sensors.precision_factor);
            Serial.print(config.metrics.tamb);
        }
        Serial.println();
    }
    else
    {
        config.metrics.twater = config.tests.twater;
        config.metrics.tamb = config.tests.tamb;
        waterOk = !isInvalidTemp(config.metrics.twater);
        tambOk = !isInvalidTemp(config.metrics.tamb);
    }

    if (!waterOk)
    {
        config.metrics.twater = DEVICE_DISCONNECTED_C;
    }
    if (!tambOk)
    {
        config.metrics.tamb = DEVICE_DISCONNECTED_C;
    }

    if (waterOk && config.metrics.twater < config.limits.tw_min)
    {
        config.alarms.tw_frost = true;
    }
    else
    {
        config.alarms.tw_frost = false;
    }

    if (waterOk && config.metrics.twater >= config.limits.tw_max)
    {
        config.alarms.tw_high = true;
    }
    else
    {
        config.alarms.tw_high = false;
    }

    if (tambOk && config.metrics.tamb <= config.limits.tamb_min)
    {
        config.alarms.tamb_frost = true;
    }
    else
    {
        config.alarms.tamb_frost = false;
    }
}
