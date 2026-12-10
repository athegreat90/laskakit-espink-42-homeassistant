#pragma once

#include <stdint.h>
#include <stddef.h>
#include "../core/OperatingProfiles.h"
#include "../power/RefreshSafetyGate.h"
#include "../battery/BatteryEstimator.h"
#include "../network/WifiManager.h"

struct RtcStateData {
    uint32_t magic;
    uint16_t version;
    uint16_t reserved;
    uint32_t bootCount;
    int64_t monotonicEpochBaseSec;  // Accumulated monotonic seconds across deep sleep cycles

    // Environmental state
    bool hasEnv;
    float lastTempC;
    float lastHumPct;
    int64_t lastMeasurementUtcSec;
    uint8_t prevTempBand;
    uint8_t prevHumBand;

    // Battery state
    bool hasBattery;
    float lastBatteryV;
    uint8_t lastBatteryPct;
    uint8_t prevBatteryState;
    int64_t lastBatteryUtcSec;
    bool criticalAlertSent;

    // Time & NTP state
    int64_t lastNtpSyncUtcSec;
    float measuredDriftPpm;
    bool driftValid;

    // Display & predictive timing state
    int64_t lastRefreshStartMonoSec;
    int64_t lastRefreshCompleteMonoSec;
    int64_t lastDisplayUpdateUtcSec;
    int64_t nextPlannedDisplayUtcSec;
    uint32_t ewmaLatencyMs;
    uint32_t lastRefreshDurationMs;
    int32_t lastTimingErrorSec;
    bool pendingRefresh;
    uint8_t pendingRefreshKind;

    // Network & MQTT state
    WifiCachedLink wifiCache;
    int64_t lastMqttPublishUtcSec;
    bool pendingTelemetry;
    bool discoveryPublished;
    uint32_t discoveryVersionHash;
    uint8_t consecutiveNetFailures;
    int64_t nextNetRetryMonoSec;

    // Runtime preferences (mirrored to NVS only when changed)
    uint8_t activeProfile;
    bool clockFormat12h;

    char recentCmdIds[4][32];
    uint32_t crc32;
};

namespace RtcState {

constexpr uint32_t kMagic = 0x45535034UL;  // "ESP4"
constexpr uint16_t kVersion = 1U;

uint32_t computeCrc32(const RtcStateData& state);
void stamp(RtcStateData& state);
bool validate(const RtcStateData& state);
void resetToDefaults(RtcStateData& state, PowerProfile defaultProfile, bool default12h);

}  // namespace RtcState
