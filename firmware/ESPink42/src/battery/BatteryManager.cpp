#include "BatteryManager.h"
#include <Arduino.h>
#include <algorithm>
#include <math.h>
#include "../../espink_pins.h"

float BatteryManager::sampleTrimmedMeanMv() {
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_BATTERY_ADC, ADC_11db);

    delay(2);  // Allow high-impedance divider & ADC sampling capacitor to settle
    for (int i = 0; i < kDiscardSamples; ++i) {
        (void)analogReadMilliVolts(PIN_BATTERY_ADC);
        delayMicroseconds(250);
    }

    int32_t samples[kMeasureSamples];
    for (int i = 0; i < kMeasureSamples; ++i) {
        samples[i] = analogReadMilliVolts(PIN_BATTERY_ADC);
        delayMicroseconds(500);
    }

    std::sort(samples, samples + kMeasureSamples);

    const int trim = kMeasureSamples / 4;  // Drop lowest 25% and highest 25%
    int64_t sum = 0;
    int count = 0;
    for (int i = trim; i < (kMeasureSamples - trim); ++i) {
        sum += samples[i];
        ++count;
    }
    if (count == 0) {
        return 0.0f;
    }
    return static_cast<float>(sum) / static_cast<float>(count);
}

BatteryReading BatteryManager::measure(const BatteryConfig& cfg,
                                       BatteryLevelState previousState,
                                       int64_t nowUtcSec) {
    BatteryReading out{};
    out.timestampUtcSec = nowUtcSec;
    out.socEstimated = true;
    out.calibrated = cfg.calibrated;
    out.charging = ChargingState::Unknown;  // No hardware charger STAT pin verified

    const float mv = sampleTrimmedMeanMv();
    out.adcMillivolts = mv;
    out.voltageV = BatteryEstimator::adcMillivoltsToVoltage(
        mv, cfg.dividerRatio, cfg.calibrationGain, cfg.calibrationOffset);
    out.valid = BatteryEstimator::isVoltageValid(out.voltageV);

    if (out.valid) {
        out.socPercent = BatteryEstimator::estimateSocPercent(out.voltageV);
        out.levelState = BatteryEstimator::classifyLevel(out.voltageV, out.socPercent, true, previousState);
    } else {
        out.socPercent = 0;
        out.levelState = BatteryLevelState::Unknown;
    }
    return out;
}
