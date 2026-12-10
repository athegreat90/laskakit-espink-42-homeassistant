#pragma once

#include <stdint.h>
#include "../display/DashboardLayout.h"
#include "../time/CalendarFormatter.h"

enum class EnvBand : uint8_t {
    Comfortable = 0,
    ModerateLow = 1,
    ModerateHigh = 2,
    CriticalLow = 3,
    CriticalHigh = 4,
    Invalid = 5
};

struct EnvThresholds {
    float tempComfortableMinC = 18.0f;
    float tempComfortableMaxC = 26.0f;
    float tempCriticalLowC = 15.0f;
    float tempCriticalHighC = 30.0f;
    float tempHysteresisC = 0.5f;

    float humComfortableMinPct = 40.0f;
    float humComfortableMaxPct = 60.0f;
    float humCriticalLowPct = 30.0f;
    float humCriticalHighPct = 65.0f;
    float humHysteresisPct = 2.0f;

    float significantTempDeltaC = 0.5f;
    float significantHumDeltaPct = 3.0f;
};

namespace EnvEvaluator {

EnvBand classifyTemperature(float tempC, bool valid, EnvBand previousBand, const EnvThresholds& cfg);
EnvBand classifyHumidity(float humPct, bool valid, EnvBand previousBand, const EnvThresholds& cfg);

AlertLevel bandToAlertLevel(EnvBand band);
const char* temperatureLabel(EnvBand band, DisplayLanguage lang);
const char* humidityLabel(EnvBand band, DisplayLanguage lang);

bool isSignificantChange(float prevTempC, float newTempC, float prevHumPct, float newHumPct,
                         bool prevValid, bool newValid, const EnvThresholds& cfg);

}  // namespace EnvEvaluator
