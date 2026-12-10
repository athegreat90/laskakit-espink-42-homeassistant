#pragma once

#include <stdint.h>
#include "../display/DashboardLayout.h"

enum class BatteryLevelState : uint8_t {
    Unknown = 0,
    Normal = 1,
    Low = 2,
    VeryLow = 3,
    ProtectiveCutoff = 4
};

enum class ChargingState : uint8_t {
    Unknown = 0,
    Charging = 1,
    Discharging = 2,
    Full = 3
};

struct BatteryReading {
    float adcMillivolts;
    float voltageV;
    uint8_t socPercent;
    bool valid;
    bool socEstimated;
    bool calibrated;
    BatteryLevelState levelState;
    ChargingState charging;
    int64_t timestampUtcSec;
};

namespace BatteryEstimator {

constexpr float kMinValidVoltageV = 2.50f;
constexpr float kMaxValidVoltageV = 4.50f;
constexpr float kLowVoltageThresholdV = 3.60f;
constexpr float kCriticalVoltageThresholdV = 3.45f;
constexpr float kCutoffVoltageThresholdV = 3.35f;
constexpr uint8_t kLowSocThresholdPct = 20;
constexpr uint8_t kVeryLowSocThresholdPct = 10;
constexpr uint8_t kSocHysteresisPct = 2;
constexpr float kVoltageHysteresisV = 0.03f;

float adcMillivoltsToVoltage(float adcMv, float dividerRatio, float gain, float offset);
bool isVoltageValid(float voltageV);

/**
 * Piecewise linear interpolation over a single-cell 3.7V LiPo resting discharge LUT.
 * Clamped strictly to [0, 100]. Capacity does NOT alter voltage-to-SoC conversion.
 */
uint8_t estimateSocPercent(float voltageV);

/**
 * Classifies battery state using BOTH voltage thresholds and SoC thresholds with hysteresis.
 */
BatteryLevelState classifyLevel(float voltageV, uint8_t socPct, bool valid, BatteryLevelState previous);

AlertLevel toAlertLevel(BatteryLevelState state);
const char* chargingToString(ChargingState state);

}  // namespace BatteryEstimator
