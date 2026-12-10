#pragma once

#include <stdint.h>
#include <stddef.h>

struct TelemetryStatePayload {
    bool hasEnv;
    float temperatureC;
    float humidityPct;
    bool hasBattery;
    float batteryVoltageV;
    uint8_t batteryPercentage;
    bool batteryPercentageEstimated;
    bool batteryCalibrated;
    int32_t rssiDbm;
    const char* powerProfile;
    const char* clockFormat;
    int64_t timestampUtcSec;
    int64_t lastMeasurementUtcSec;
    int64_t lastDisplayUpdateUtcSec;
    int64_t lastNtpSyncUtcSec;
};

struct DiagnosticsPayload {
    const char* firmwareVersion;
    const char* refreshMode;
    const char* chargingStatus;
    int64_t lastMqttPublishUtcSec;
    int64_t nextDisplayUpdateUtcSec;
    float refreshDurationSec;
    int32_t refreshTimingErrorSec;
    bool pendingRefresh;
    int32_t batteryCapacityMah;
    float estimatedAutonomyDays;
    bool hasAutonomyEstimate;
    uint32_t freeHeapBytes;
    int32_t wakeReasonCode;
};

namespace MqttPayloadBuilder {

/**
 * Builds compact JSON state payload into `out`. Invalid sensor/battery/timestamp fields
 * are serialized as JSON null rather than fabricated values.
 */
size_t buildStateJson(const TelemetryStatePayload& state, char* out, size_t outCap);

/**
 * Builds compact JSON diagnostics payload into `out`.
 */
size_t buildDiagnosticsJson(const DiagnosticsPayload& diag, char* out, size_t outCap);

}  // namespace MqttPayloadBuilder
