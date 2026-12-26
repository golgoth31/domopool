#pragma once
#include <cmath>
#include <cstdint>

constexpr uint32_t DEFAULT_V_ACCURACY = 1000000;
// The display converts this integer to float; 2^24 is the largest range in
// which every supported integer value remains exactly representable.
constexpr uint32_t MAX_V_ACCURACY = 1UL << 24;
constexpr uint32_t MAX_PRESSURE_ACCURACY = 100;
constexpr uint32_t MAX_SCALED_WP_VOLT = UINT32_MAX - 1;
// The ADS1115 has four single-ended channels. The pressure sensor is wired to 3.
constexpr uint32_t MAX_ADC_PIN = 3;
constexpr uint32_t DEFAULT_WP_ADC_PIN = 3;
constexpr uint32_t DEFAULT_WP_0_DERIVE = 10000;
constexpr uint32_t DEFAULT_WP_ACCURACY = 8;
constexpr uint32_t DEFAULT_WP_VMIN = 500000;
constexpr uint32_t DEFAULT_WP_VMAX = 4500000;
constexpr uint32_t DEFAULT_WP_MIN = 200000;
constexpr uint32_t DEFAULT_WP_MAX = 2000000;
constexpr float DEFAULT_CH_TEMP_LOW = 14.0f;
constexpr float DEFAULT_CH_TEMP_HIGH = 15.0f;
constexpr float DEFAULT_TW_MIN = 2.0f;
constexpr float DEFAULT_TW_MAX = 30.0f;
constexpr float MIN_CONFIG_TEMPERATURE_C = -55.0f;
constexpr float MAX_CONFIG_TEMPERATURE_C = 125.0f;
constexpr float MAX_CH_CONFIG_VALUE = 1000.0f;

inline uint8_t nonzeroFactor(int32_t value, uint8_t fallback) {
    return value <= 0 || value > UINT8_MAX ? fallback : static_cast<uint8_t>(value);
}

inline int16_t normalizeForceDuration(int32_t value) {
    if (value <= 0) {
        return 0;
    }
    if (value > INT16_MAX) {
        return INT16_MAX;
    }
    return static_cast<int16_t>(value);
}

inline bool validVAccuracy(uint32_t value) {
    return value != 0 && value <= MAX_V_ACCURACY;
}

inline uint32_t normalizeVAccuracy(uint32_t value) {
    return validVAccuracy(value) ? value : DEFAULT_V_ACCURACY;
}

inline bool validPressureAccuracy(uint32_t value) {
    return value <= MAX_PRESSURE_ACCURACY;
}

inline uint32_t normalizePressureAccuracy(int64_t value, uint32_t fallback) {
    return value < 0 || value > MAX_PRESSURE_ACCURACY
               ? fallback
               : static_cast<uint32_t>(value);
}

inline uint32_t clampPressureAccuracy(uint32_t value) {
    return value > MAX_PRESSURE_ACCURACY ? MAX_PRESSURE_ACCURACY : value;
}

inline bool validPressureLimits(uint32_t minimum, uint32_t maximum) {
    // The protobuf fields are uint32. Wide alarm arithmetic supports the full
    // ordered range, including values above INT32_MAX.
    return minimum < maximum;
}

inline bool validTemperatureValue(float value) {
    return std::isfinite(value) && value >= MIN_CONFIG_TEMPERATURE_C &&
           value <= MAX_CONFIG_TEMPERATURE_C;
}

inline bool validTemperatureLimits(float minimum, float maximum) {
    return validTemperatureValue(minimum) && validTemperatureValue(maximum) &&
           minimum < maximum;
}

inline bool validPhValue(float value) {
    return std::isfinite(value) && value >= 0.0f && value <= 14.0f;
}

inline bool validPhLimits(float minimum, float maximum) {
    return validPhValue(minimum) && validPhValue(maximum) && minimum <= maximum;
}

inline bool validChValue(float value) {
    return std::isfinite(value) && value >= 0.0f && value <= MAX_CH_CONFIG_VALUE;
}

inline bool validChLimits(float minimum, float maximum) {
    return validChValue(minimum) && validChValue(maximum) && minimum <= maximum;
}

inline bool validChTemperatureLimits(float low, float high) {
    return validTemperatureValue(low) && validTemperatureValue(high) && low <= high;
}

inline uint32_t normalizeUint32Float(float value, uint32_t fallback) {
    const double wide = static_cast<double>(value);
    if (!std::isfinite(wide) || wide < 0.0 || wide > static_cast<double>(UINT32_MAX)) {
        return fallback;
    }
    return static_cast<uint32_t>(wide);
}

inline uint32_t normalizeRangedUint32Float(float value, float minimum, float maximum,
                                           uint32_t fallback) {
    if (!std::isfinite(value) || value < minimum || value > maximum) {
        return fallback;
    }
    return normalizeUint32Float(value, fallback);
}

inline bool scaleWPVoltage(float voltage, uint32_t accuracy, uint32_t &scaled) {
    if (!std::isfinite(voltage) || voltage < 0.0f || !validVAccuracy(accuracy)) {
        return false;
    }
    const double wide = static_cast<double>(voltage) * static_cast<double>(accuracy);
    if (!std::isfinite(wide) || wide < 0.0) {
        return false;
    }
    // UINT32_MAX is reserved as the invalid-measurement sentinel.
    scaled = wide >= static_cast<double>(MAX_SCALED_WP_VOLT)
                 ? MAX_SCALED_WP_VOLT
                 : static_cast<uint32_t>(wide);
    return true;
}
