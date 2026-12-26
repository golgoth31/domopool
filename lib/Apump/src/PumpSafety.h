#pragma once

inline bool pressureSafetyAllows(bool enabled, bool high, bool low, bool broken) {
    return !enabled || (!high && !low && !broken);
}
