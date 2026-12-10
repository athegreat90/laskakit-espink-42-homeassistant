#include "BatteryEstimator.h"
#include <math.h>

namespace BatteryEstimator {

namespace {

struct LutPoint {
    float voltage;
    uint8_t soc;
};

// 12-point resting single-cell LiPo discharge curve (descending voltage)
constexpr LutPoint kLipoLut[] = {
    {4.20f, 100},
    {4.10f, 92},
    {4.00f, 82},
    {3.92f, 73},
    {3.85f, 62},
    {3.80f, 50},
    {3.75f, 38},
    {3.70f, 25},
    {3.65f, 16},
    {3.58f, 9},
    {3.50f, 4},
    {3.30f, 0},
};

}  // namespace

float adcMillivoltsToVoltage(float adcMv, float dividerRatio, float gain, float offset) {
    return (adcMv / 1000.0f) * dividerRatio * gain + offset;
}

bool isVoltageValid(float voltageV) {
    return !isnan(voltageV) && voltageV >= kMinValidVoltageV && voltageV <= kMaxValidVoltageV;
}

uint8_t estimateSocPercent(float voltageV) {
    if (!isVoltageValid(voltageV)) {
        return 0;
    }
    if (voltageV >= kLipoLut[0].voltage) {
        return 100;
    }
    constexpr size_t kCount = sizeof(kLipoLut) / sizeof(kLipoLut[0]);
    if (voltageV <= kLipoLut[kCount - 1].voltage) {
        return 0;
    }

    for (size_t i = 0; i + 1 < kCount; ++i) {
        const LutPoint& hi = kLipoLut[i];
        const LutPoint& lo = kLipoLut[i + 1];
        if (voltageV <= hi.voltage && voltageV >= lo.voltage) {
            const float span = hi.voltage - lo.voltage;
            const float frac = (span > 0.0f) ? ((voltageV - lo.voltage) / span) : 0.0f;
            const float pct = static_cast<float>(lo.soc) + frac * static_cast<float>(hi.soc - lo.soc);
            const int rounded = static_cast<int>(lroundf(pct));
            if (rounded < 0) return 0;
            if (rounded > 100) return 100;
            return static_cast<uint8_t>(rounded);
        }
    }
    return 0;
}

BatteryLevelState classifyLevel(float voltageV, uint8_t socPct, bool valid, BatteryLevelState previous) {
    if (!valid || !isVoltageValid(voltageV)) {
        return BatteryLevelState::Unknown;
    }

    if (voltageV <= kCutoffVoltageThresholdV ||
        (previous == BatteryLevelState::ProtectiveCutoff && voltageV < (kCutoffVoltageThresholdV + kVoltageHysteresisV))) {
        return BatteryLevelState::ProtectiveCutoff;
    }

    if (voltageV <= kCriticalVoltageThresholdV || socPct <= kVeryLowSocThresholdPct ||
        (previous == BatteryLevelState::VeryLow &&
         (voltageV < (kCriticalVoltageThresholdV + kVoltageHysteresisV) ||
          socPct <= (kVeryLowSocThresholdPct + kSocHysteresisPct)))) {
        return BatteryLevelState::VeryLow;
    }

    if (voltageV <= kLowVoltageThresholdV || socPct <= kLowSocThresholdPct ||
        (previous == BatteryLevelState::Low &&
         (voltageV < (kLowVoltageThresholdV + kVoltageHysteresisV) ||
          socPct <= (kLowSocThresholdPct + kSocHysteresisPct)))) {
        return BatteryLevelState::Low;
    }

    return BatteryLevelState::Normal;
}

AlertLevel toAlertLevel(BatteryLevelState state) {
    switch (state) {
        case BatteryLevelState::Normal:
            return AlertLevel::Normal;
        case BatteryLevelState::Low:
            return AlertLevel::Warning;
        case BatteryLevelState::VeryLow:
        case BatteryLevelState::ProtectiveCutoff:
        case BatteryLevelState::Unknown:
            return AlertLevel::Critical;
    }
    return AlertLevel::Critical;
}

const char* chargingToString(ChargingState state) {
    switch (state) {
        case ChargingState::Unknown:     return "unknown";
        case ChargingState::Charging:    return "charging";
        case ChargingState::Discharging: return "discharging";
        case ChargingState::Full:        return "full";
    }
    return "unknown";
}

}  // namespace BatteryEstimator
