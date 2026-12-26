#pragma once

#include <domopool.pb.h>

#include "ConfigValidation.h"

inline bool validWpSensorConfig(const domopool_AnalogSensor &sensor) {
    return validVAccuracy(sensor.v_accuracy) &&
           validPressureAccuracy(sensor.threshold_accuracy) &&
           sensor.vmin <= sensor.vmax;
}

inline void normalizeWpSensorConfig(domopool_AnalogSensor &sensor) {
    sensor.v_accuracy = normalizeVAccuracy(sensor.v_accuracy);
    sensor.threshold_accuracy = normalizePressureAccuracy(sensor.threshold_accuracy, 8);
    if (sensor.vmin > sensor.vmax) {
        sensor.vmin = 500000;
        sensor.vmax = 4500000;
    }
}

inline bool validSafetyLimits(const domopool_Limits &limits) {
    return validPressureLimits(limits.wp_min, limits.wp_max) &&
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
