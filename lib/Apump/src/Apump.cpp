#include "Apump.h"
#include "PumpSafety.h"
#include "MonotonicTime.h"
#include "TemperatureSafety.h"
#include <DallasTemperature.h>

Preferences pumpPrefs;
// const int8_t chWaitThreshold = 72;
bool pump[24];
uint16_t ton;
uint16_t toff;
bool phInject = false;
bool phOn = false;

uint32_t phStartedMs;
static bool blankChValid = false;
// Set when a safety condition overrode the schedule, so that the schedule is
// evaluated again on the next pass instead of at the next hour change.
static bool scheduleRecheck = false;
int pumpFilterRelayPin;
int pumpPhRelayPin;
int pumpChRelayPin;
int lightRelayPin;
int countForceDuration = 0;

uint8_t tabDynamic[31][24] = {
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, // 0
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, // 1
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 2
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 3
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 4
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 5
    {0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 6
    {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 7
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 8
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0}, // 9
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0}, // 10
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0}, // 11
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0}, // 12
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0}, // 13
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0}, // 14
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0}, // 15
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0}, // 16
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0}, // 17
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0}, // 18
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0}, // 19
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0}, // 20
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0}, // 21
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0}, // 22
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0}, // 23
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0}, // 24
    {0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0}, // 25
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0}, // 26
    {0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0}, // 27
    {0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0}, // 28
    {0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0}, // 29
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, // 30
};

uint8_t tabHalf[1][24] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0}, // 0
};

uint8_t tabFull[1][24] = {
    {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}, // 0
};

void pumpInit(domopool_Config &config, int filterPin, int chPin, int phPin)
{

    Serial.print(F("[Filter] Filter pin: "));
    Serial.println(filterPin);

    pinMode(filterPin, OUTPUT);
    digitalWrite(filterPin, HIGH);

    Serial.print(F("[Filter] CH pin: "));
    Serial.println(chPin);

    pinMode(chPin, OUTPUT);
    digitalWrite(chPin, HIGH);

    Serial.print(F("[Filter] PH pin: "));
    Serial.println(phPin);

    pinMode(phPin, OUTPUT);
    digitalWrite(phPin, HIGH);

    pumpFilterRelayPin = filterPin;
    pumpPhRelayPin = phPin;
    pumpChRelayPin = chPin;

    pumpPrefs.begin("pump");
    // A persisted wall-clock timestamp cannot be compared with millis() after
    // reboot. Clear both the old value and its validity at boot.
    blankChValid = false;
    pumpPrefs.putUInt("blank_ch", 0);
    config.metrics.over_ch_t_high_duration = pumpPrefs.getShort("chDuration", 0);
    if (config.metrics.over_ch_t_high_duration >= 10000) // more then 1 year, seems the data have never been initialized correctly
    {
        config.metrics.over_ch_t_high_duration = 0;
        pumpPrefs.putShort("chDuration", 0);
    }

    config.metrics.saved_twater = pumpPrefs.getFloat("saved_twater", 14);
    if (isInvalidTemp(config.metrics.saved_twater))
    {
        config.metrics.saved_twater = 14;
    }
}

void lightInit(int lightPin)
{

    Serial.print(F("[Relay] Light pin: "));
    Serial.println(lightPin);

    pinMode(lightPin, OUTPUT);
    digitalWrite(lightPin, HIGH);

    lightRelayPin = lightPin;
}

void setLightState(domopool_Config &config)
{

    if (config.global.force_light)
    {
        digitalWrite(lightRelayPin, LOW);
        config.states.light_on = true;
    }
    else
    {
        digitalWrite(lightRelayPin, HIGH);
        config.states.light_on = false;
    }
}

void pumpFullTime(bool pump[24], bool state) {
    for (uint8_t i = 0; i < 24; ++i) {
        pump[i] = state;
    }
}

void setFilterState(domopool_Config &config, int hour)
{
    bool fOn = config.pump.force_filter;
    bool chOn = config.pump.force_ch;
    bool save_temp = false;

    if (isInvalidTemp(config.metrics.saved_twater))
    {
        config.metrics.saved_twater = 14;
    }
    int tempWaterAbs = static_cast<int>(config.metrics.saved_twater);
    if (tempWaterAbs < 0)
    {
        tempWaterAbs = 0;
    }
    else if (tempWaterAbs > 30)
    {
        tempWaterAbs = 30;
    }

    if (hour < 0)
    {
        hour = 0;
    }
    else if (hour > 23)
    {
        hour = 23;
    }

    // We set the default state depending on temp and hour and automatic
    if (config.pump.automatic)
    {
        // Enforce filter on alarms or recovering mode
        if (config.alarms.tw_frost || config.alarms.tamb_frost || config.alarms.tw_high || config.pump.recover)
        {
            fOn = true;
        }
        else
        {
            // only change once per hour if needed
            if (config.metrics.hour != static_cast<uint32_t>(hour) ||
                config.pump.force_check || scheduleRecheck)
            {
                switch (config.pump.timing)
                {
                case domopool_Pump_timing_half_day:
                    fOn = tabHalf[0][hour];
                    break;
                case domopool_Pump_timing_full_day:
                    fOn = tabFull[0][hour];
                    break;
                default:
                    fOn = tabDynamic[tempWaterAbs][hour];
                    break;
                }

                if (config.pump.force_check)
                {
                    unsetForceCheck();
                }
            }
            else
            {
                fOn = config.states.filter_on;
            }
        }

        if (config.metrics.saved_twater >= config.limits.ch_temp_threshold_high)
        {
            chOn = fOn;
        }
        else
        {
            // enforce ch off
            chOn = false;
        }
    }

    scheduleRecheck = false;
    const bool waterValid = !isInvalidTemp(config.metrics.twater);

    if (!pressureSafetyAllows(config.sensors.wp.enabled,
                              config.alarms.wp_high,
                              config.alarms.wp_low,
                              config.alarms.wp_broken)) {
        fOn = false;
        chOn = false;
        // Resume as soon as a latched trip has been reset.
        scheduleRecheck = config.alarms.wp_high || config.alarms.wp_low;
    }

    // Without a water temperature, never dose chlorine and do not run the filter,
    // unless a valid ambient reading demands frost protection. The ambient probe
    // only feeds frost detection, so losing it does not stop filtration.
    if (!waterValid)
    {
        chOn = false;
        if (!config.alarms.tamb_frost)
        {
            fOn = false;
            scheduleRecheck = true;
        }
    }

    if (config.pump.automatic && waterValid && fOn && !config.states.filter_on)
    {
        if (config.metrics.twater < config.metrics.saved_twater ||
            config.metrics.saved_twater >= config.limits.ch_temp_threshold_high ||
            config.metrics.twater < config.limits.ch_temp_threshold_high)
        {
            save_temp = true;
        }
        else
        {
            pumpPrefs.putUInt("blank_ch", millis());
            blankChValid = true;
        }
    }

    // Apply states to relay only on transitions
    if (fOn)
    {
        if (!config.states.filter_on)
        {
            Serial.println(F("[Filter] On"));
            digitalWrite(pumpFilterRelayPin, LOW);
            config.states.filter_on = true;
            delay(500);
        }
        if (chOn != config.states.ch_on)
        {
            if (chOn)
            {
                digitalWrite(pumpChRelayPin, LOW);
                config.states.ch_on = true;
            }
            else
            {
                digitalWrite(pumpChRelayPin, HIGH);
                config.states.ch_on = false;
            }
        }

        if (waterValid &&
            (save_temp ||
             (blankChValid &&
              elapsedMilliseconds(millis(), pumpPrefs.getUInt("blank_ch", 0)) / 1000 > 1800)))
        {
            config.metrics.saved_twater = config.metrics.twater;
            save_temp = true;
        }
    }
    else
    {
        if (config.states.filter_on || config.states.ch_on)
        {
            Serial.println(F("[Filter] Off"));
            digitalWrite(pumpChRelayPin, HIGH);
            config.states.ch_on = false;
            delay(500);
            digitalWrite(pumpFilterRelayPin, HIGH);
            if (config.states.filter_on)
            {
                pumpPrefs.putFloat("saved_twater", config.metrics.saved_twater);
            }
            config.states.filter_on = false;
        }
        save_temp = false;
    }

    if (config.pump.force_filter && config.pump.force_duration != 0)
    {
        uint32_t diff_time = elapsedMilliseconds(millis(), config.pump.force_start_time) / 1000;
        uint32_t duration_sec = 60 * config.pump.force_duration;
        if (diff_time < duration_sec)
        {
            Serial.print("[pump] Force pump for ");
            Serial.print(duration_sec - diff_time);
            Serial.println("s");
        }
        if (diff_time >= duration_sec)
        {
            Serial.println("[pump] Stopping forced with duration");
            stopRelay(domopool_Relay_names_filter);
        }
    }
    config.metrics.hour = hour;
}

void setPhState(domopool_Config &config)
{
    // Must run even when pH is disabled: disabling it has to stop the dosing pump.
    if (!config.sensors.ph.enabled)
    {
        phInject = false;
        phOn = false;
        digitalWrite(pumpPhRelayPin, HIGH);
        config.states.ph_on = false;
        return;
    }

    // Ph pump have 10m cycles (600s)
    // activate pump for 20% of 10m if ph val is under threshold+0.15
    if ((config.metrics.ph <= config.sensors.ph.threshold) && !(phInject))
    {
        ton = 0;
    }
    else if ((config.metrics.ph <= (config.sensors.ph.threshold + 0.15)) && !(phInject))
    {
        ton = 120;
        phInject = true;
        phStartedMs = millis();
    }
    // activate pump for 50% of 10m if ph val is under threshold+0.30
    else if ((config.metrics.ph <= (config.sensors.ph.threshold + 0.30)) && !(phInject))
    {
        ton = 300;
        phInject = true;
        phStartedMs = millis();
    }
    // activate pump for 75% of 10m if ph val is under threshold+0.45
    else if ((config.metrics.ph <= (config.sensors.ph.threshold + 0.45)) && !(phInject))
    {
        ton = 450;
        phInject = true;
        phStartedMs = millis();
    }
    // activate pump for 100% of 10m if ph val is over threshold+0.45
    else if ((config.metrics.ph > (config.sensors.ph.threshold + 0.45)) && !(phInject))
    {
        ton = 600;
        phInject = true;
        phStartedMs = millis();
    }

    if (phInject)
    {
        uint32_t deltaTime = elapsedMilliseconds(millis(), phStartedMs) / 1000;
        if (deltaTime < ton)
        {
            phOn = true;
        }
        else
        {
            phOn = false;
        }
        if (deltaTime >= 600)
        {
            phInject = false;
        }
    }

    // Pilotage Relais Pompe Injection Ph
    if ((phOn || config.pump.force_ph) && config.states.filter_on)
    {
        // digitalWrite(pumpPhRelayPin, HIGH);
        digitalWrite(pumpPhRelayPin, LOW);
        config.states.ph_on = true;
    }
    else
    {
        digitalWrite(pumpPhRelayPin, HIGH);
        // digitalWrite(pumpPhRelayPin, LOW);
        config.states.ph_on = false;
    }

    Serial.print(F("[PH] Pump state: "));
    Serial.println(config.states.ph_on);
}

bool forceChDuration(domopool_Config &config)
{
    pumpPrefs.putShort("chDuration", config.limits.ch_wait_before_allow + 1);
    return true;
}
