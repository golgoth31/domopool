#pragma once

#include <domopool.pb.h>

#include "ConfigValidation.h"

// Proto3 does not transmit zero values, so a zero in these fields means that the
// client omitted them: keep the current setting.
inline void keepOmittedWpFields(domopool_AnalogSensor &sensor,
                                const domopool_AnalogSensor &current) {
    if (sensor.v_accuracy == 0) sensor.v_accuracy = current.v_accuracy;
    if (sensor.adc_pin == 0) sensor.adc_pin = current.adc_pin;
    if (sensor.threshold == 0) sensor.threshold = current.threshold;
    if (sensor.threshold_accuracy == 0) {
        sensor.threshold_accuracy = current.threshold_accuracy;
    }
    if (sensor.vmin == 0 && sensor.vmax == 0) {
        sensor.vmin = current.vmin;
        sensor.vmax = current.vmax;
    }
}

inline void keepOmittedLimits(domopool_Limits &limits, const domopool_Limits &current) {
    if (limits.wp_0_derive == 0) limits.wp_0_derive = current.wp_0_derive;
}

inline bool validWpSensorConfig(const domopool_AnalogSensor &sensor) {
    return validVAccuracy(sensor.v_accuracy) &&
           validPressureAccuracy(sensor.threshold_accuracy) &&
           sensor.adc_pin <= MAX_ADC_PIN &&
           sensor.vmin <= sensor.vmax;
}

inline void normalizeWpSensorConfig(domopool_AnalogSensor &sensor) {
    sensor.v_accuracy = normalizeVAccuracy(sensor.v_accuracy);
    sensor.threshold_accuracy = normalizePressureAccuracy(sensor.threshold_accuracy, 8);
    if (sensor.adc_pin > MAX_ADC_PIN) {
        sensor.adc_pin = DEFAULT_WP_ADC_PIN;
    }
    if (sensor.vmin > sensor.vmax) {
        sensor.vmin = 500000;
        sensor.vmax = 4500000;
    }
}

inline bool validSafetyLimits(const domopool_Limits &limits) {
    return validPressureLimits(limits.wp_min, limits.wp_max) &&
           limits.wp_0_derive > 0 &&
           validPhLimits(limits.ph_min, limits.ph_max) &&
           validChLimits(limits.ch_min, limits.ch_max) &&
           validChTemperatureLimits(limits.ch_temp_threshold_low,
                                    limits.ch_temp_threshold_high) &&
           validTemperatureLimits(limits.tw_min, limits.tw_max) &&
           validTemperatureValue(limits.tamb_min);
}

inline void normalizeSafetyLimits(domopool_Limits &limits) {
    if (!validPressureLimits(limits.wp_min, limits.wp_max)) {
        limits.wp_min = 200000;
        limits.wp_max = 2000000;
    }
    if (limits.wp_0_derive == 0) {
        limits.wp_0_derive = DEFAULT_WP_0_DERIVE;
    }
    if (!validPhLimits(limits.ph_min, limits.ph_max)) {
        limits.ph_min = 0;
        limits.ph_max = 0;
    }
    if (!validChLimits(limits.ch_min, limits.ch_max)) {
        limits.ch_min = 0;
        limits.ch_max = 0;
    }
    if (!validChTemperatureLimits(limits.ch_temp_threshold_low,
                                  limits.ch_temp_threshold_high)) {
        limits.ch_temp_threshold_low = 14;
        limits.ch_temp_threshold_high = 15;
    }
    if (!validTemperatureLimits(limits.tw_min, limits.tw_max)) {
        limits.tw_min = 2;
        limits.tw_max = 30;
    }
    if (!validTemperatureValue(limits.tamb_min)) {
        limits.tamb_min = 0;
    }
}
