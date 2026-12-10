#include "EnvEvaluator.h"
#include <math.h>

namespace EnvEvaluator {

EnvBand classifyTemperature(float tempC, bool valid, EnvBand previousBand, const EnvThresholds& cfg) {
    if (!valid || isnan(tempC) || tempC < -40.0f || tempC > 85.0f) {
        return EnvBand::Invalid;
    }

    const float h = cfg.tempHysteresisC;
    if (tempC < cfg.tempCriticalLowC || (previousBand == EnvBand::CriticalLow && tempC < (cfg.tempCriticalLowC + h))) {
        return EnvBand::CriticalLow;
    }
    if (tempC > cfg.tempCriticalHighC || (previousBand == EnvBand::CriticalHigh && tempC > (cfg.tempCriticalHighC - h))) {
        return EnvBand::CriticalHigh;
    }
    if (tempC < cfg.tempComfortableMinC || (previousBand == EnvBand::ModerateLow && tempC < (cfg.tempComfortableMinC + h))) {
        return EnvBand::ModerateLow;
    }
    if (tempC > cfg.tempComfortableMaxC || (previousBand == EnvBand::ModerateHigh && tempC > (cfg.tempComfortableMaxC - h))) {
        return EnvBand::ModerateHigh;
    }
    return EnvBand::Comfortable;
}

EnvBand classifyHumidity(float humPct, bool valid, EnvBand previousBand, const EnvThresholds& cfg) {
    if (!valid || isnan(humPct) || humPct < 0.0f || humPct > 100.0f) {
        return EnvBand::Invalid;
    }

    const float h = cfg.humHysteresisPct;
    if (humPct < cfg.humCriticalLowPct || (previousBand == EnvBand::CriticalLow && humPct < (cfg.humCriticalLowPct + h))) {
        return EnvBand::CriticalLow;
    }
    if (humPct > cfg.humCriticalHighPct || (previousBand == EnvBand::CriticalHigh && humPct > (cfg.humCriticalHighPct - h))) {
        return EnvBand::CriticalHigh;
    }
    if (humPct < cfg.humComfortableMinPct || (previousBand == EnvBand::ModerateLow && humPct < (cfg.humComfortableMinPct + h))) {
        return EnvBand::ModerateLow;
    }
    if (humPct > cfg.humComfortableMaxPct || (previousBand == EnvBand::ModerateHigh && humPct > (cfg.humComfortableMaxPct - h))) {
        return EnvBand::ModerateHigh;
    }
    return EnvBand::Comfortable;
}

AlertLevel bandToAlertLevel(EnvBand band) {
    switch (band) {
        case EnvBand::Comfortable:
            return AlertLevel::Normal;
        case EnvBand::ModerateLow:
        case EnvBand::ModerateHigh:
            return AlertLevel::Warning;
        case EnvBand::CriticalLow:
        case EnvBand::CriticalHigh:
        case EnvBand::Invalid:
            return AlertLevel::Critical;
    }
    return AlertLevel::Critical;
}

const char* temperatureLabel(EnvBand band, DisplayLanguage lang) {
    const bool es = (lang == DisplayLanguage::Spanish);
    switch (band) {
        case EnvBand::Comfortable:  return es ? "CONFORTABLE" : "COMFORTABLE";
        case EnvBand::ModerateLow:  return es ? "FRESCO" : "COOL";
        case EnvBand::ModerateHigh: return es ? "CÁLIDO" : "WARM";
        case EnvBand::CriticalLow:  return es ? "TEMP. BAJA" : "LOW TEMP";
        case EnvBand::CriticalHigh: return es ? "TEMP. ALTA" : "HIGH TEMP";
        case EnvBand::Invalid:      return es ? "ERROR SENSOR" : "SENSOR ERR";
    }
    return "SENSOR ERR";
}

const char* humidityLabel(EnvBand band, DisplayLanguage lang) {
    const bool es = (lang == DisplayLanguage::Spanish);
    switch (band) {
        case EnvBand::Comfortable:  return es ? "CONFORTABLE" : "COMFORTABLE";
        case EnvBand::ModerateLow:  return es ? "SECO" : "DRY";
        case EnvBand::ModerateHigh: return es ? "HÚMEDO" : "HUMID";
        case EnvBand::CriticalLow:  return es ? "HUMEDAD BAJA" : "LOW HUMIDITY";
        case EnvBand::CriticalHigh: return es ? "HUMEDAD ALTA" : "HIGH HUMIDITY";
        case EnvBand::Invalid:      return es ? "ERROR SENSOR" : "SENSOR ERR";
    }
    return "SENSOR ERR";
}

bool isSignificantChange(float prevTempC, float newTempC, float prevHumPct, float newHumPct,
                         bool prevValid, bool newValid, const EnvThresholds& cfg) {
    if (prevValid != newValid) {
        return true;
    }
    if (!newValid) {
        return false;
    }
    return (fabsf(newTempC - prevTempC) >= cfg.significantTempDeltaC) ||
           (fabsf(newHumPct - prevHumPct) >= cfg.significantHumDeltaPct);
}

}  // namespace EnvEvaluator
