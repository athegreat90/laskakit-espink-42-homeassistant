#pragma once

#include <stdint.h>
#include "BatteryEstimator.h"

struct BatteryConfig {
    float dividerRatio;
    float calibrationGain;
    float calibrationOffset;
    bool calibrated;
};

struct LoadSagReport {
    float restingV;
    float loadedMinV;
    float recoveryV;
    float sagV;
    bool valid;
};

class BatteryManager {
public:
    static constexpr int kDiscardSamples = 4;
    static constexpr int kMeasureSamples = 24;

    /**
     * Reads calibrated ADC millivolts on GPIO9 with settling delay, initial sample rejection,
     * and trimmed mean filtering (drops top & bottom 25%).
     * Always invoke BEFORE Wi-Fi association or display refresh for resting accuracy.
     */
    static BatteryReading measure(const BatteryConfig& cfg,
                                  BatteryLevelState previousState,
                                  int64_t nowUtcSec);

    /**
     * Samples raw ADC millivolts using trimmed mean (for calibration target).
     */
    static float sampleTrimmedMeanMv();
};
