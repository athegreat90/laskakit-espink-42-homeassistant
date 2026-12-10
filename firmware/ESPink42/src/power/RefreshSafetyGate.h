#pragma once

#include <stdint.h>

enum class RefreshBlockReason : uint8_t {
    Allowed = 0,
    RefreshAlreadyActive,
    DisplayInvalidState,
    CooldownStartToStart,
    CooldownRestAfterCompletion,
    TemperatureOutOfRange,
    TemperatureUnknown,
    BatteryTooLow,
    NoPendingRequest
};

enum class RefreshKind : uint8_t {
    Scheduled = 0,
    ManualButton,
    MqttCommand,
    ConfigChange,
    SignificantEnvChange,
    LowBatteryWarning,
    Maintenance24h
};

struct RefreshSafetyInput {
    int64_t nowMonotonicSec;
    int64_t lastRefreshStartMonoSec;     // < 0 if none recorded in current/retained window
    int64_t lastRefreshCompleteMonoSec;  // < 0 if none recorded
    bool refreshInProgress;
    bool displayStateValid;
    bool hasTemperature;
    float temperatureC;
    bool hasBatteryVoltage;
    float batteryVoltageV;
    RefreshKind kind;
};

struct RefreshSafetyDecision {
    bool allowed;
    RefreshBlockReason reason;
    uint32_t retryAfterSec;
};

/**
 * Unbypassable compiled display safety gate for GDEM042F52 / JD79668.
 * Enforces:
 * - Good Display minimum rest after completion (>= 180s)
 * - Conservative minimum start-to-start interval (>= 300s pending physical validation)
 * - Safe operating temperature (1.0C .. 39.0C inside 0..40C datasheet range)
 * - Safe battery voltage (>= 3.45V normal; >= 3.30V for one final critical-battery warning)
 * - Coalesces at most 1 pending request across blocked intervals
 */
class RefreshSafetyGate {
public:
    static constexpr uint32_t kMinRestAfterCompletionSec = 180U;
    static constexpr uint32_t kMinStartToStartSec = 300U;
    static constexpr uint32_t kMaintenanceMaxAgeSec = 86400U;
    static constexpr float kMinSafeTempC = 1.0f;
    static constexpr float kMaxSafeTempC = 39.0f;
    static constexpr float kMinNormalRefreshVoltageV = 3.45f;
    static constexpr float kMinCriticalWarningVoltageV = 3.30f;

    RefreshSafetyGate() = default;

    static RefreshSafetyDecision evaluate(const RefreshSafetyInput& in);
    static const char* reasonToString(RefreshBlockReason reason);

    void enqueueRequest(RefreshKind kind);
    bool hasPending() const { return hasPending_; }
    RefreshKind pendingKind() const { return pendingKind_; }
    void clearPending() { hasPending_ = false; }

private:
    bool hasPending_ = false;
    RefreshKind pendingKind_ = RefreshKind::Scheduled;
};
