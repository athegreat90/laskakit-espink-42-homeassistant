#include "RefreshSafetyGate.h"

RefreshSafetyDecision RefreshSafetyGate::evaluate(const RefreshSafetyInput& in) {
    if (in.refreshInProgress) {
        return {false, RefreshBlockReason::RefreshAlreadyActive, 30U};
    }
    if (!in.displayStateValid) {
        return {false, RefreshBlockReason::DisplayInvalidState, kMinRestAfterCompletionSec};
    }

    if (in.lastRefreshCompleteMonoSec >= 0) {
        const int64_t restElapsed = in.nowMonotonicSec - in.lastRefreshCompleteMonoSec;
        if (restElapsed < static_cast<int64_t>(kMinRestAfterCompletionSec)) {
            const uint32_t rem = static_cast<uint32_t>(static_cast<int64_t>(kMinRestAfterCompletionSec) - restElapsed);
            return {false, RefreshBlockReason::CooldownRestAfterCompletion, rem};
        }
    }

    if (in.lastRefreshStartMonoSec >= 0) {
        const int64_t startElapsed = in.nowMonotonicSec - in.lastRefreshStartMonoSec;
        if (startElapsed < static_cast<int64_t>(kMinStartToStartSec)) {
            const uint32_t rem = static_cast<uint32_t>(static_cast<int64_t>(kMinStartToStartSec) - startElapsed);
            return {false, RefreshBlockReason::CooldownStartToStart, rem};
        }
    }

    if (!in.hasTemperature) {
        // Without a temperature reading we cannot verify the 0-40C panel safety window.
        // Allow initial/critical warning only if explicitly safe? Conservative policy blocks unknown temp
        // except final critical battery screen if needed? No: sub-zero refresh damages microcapsules.
        return {false, RefreshBlockReason::TemperatureUnknown, 60U};
    }
    if (in.temperatureC < kMinSafeTempC || in.temperatureC > kMaxSafeTempC) {
        return {false, RefreshBlockReason::TemperatureOutOfRange, 300U};
    }

    if (in.hasBatteryVoltage) {
        const float minV = (in.kind == RefreshKind::LowBatteryWarning)
                               ? kMinCriticalWarningVoltageV
                               : kMinNormalRefreshVoltageV;
        if (in.batteryVoltageV < minV) {
            return {false, RefreshBlockReason::BatteryTooLow, 1800U};
        }
    }

    return {true, RefreshBlockReason::Allowed, 0U};
}

void RefreshSafetyGate::enqueueRequest(RefreshKind kind) {
    if (!hasPending_) {
        hasPending_ = true;
        pendingKind_ = kind;
        return;
    }
    // Coalesce at most one pending request; keep higher-priority reason
    if (kind == RefreshKind::LowBatteryWarning || kind == RefreshKind::ConfigChange) {
        pendingKind_ = kind;
    }
}

const char* RefreshSafetyGate::reasonToString(RefreshBlockReason reason) {
    switch (reason) {
        case RefreshBlockReason::Allowed:                     return "allowed";
        case RefreshBlockReason::RefreshAlreadyActive:        return "refresh_active";
        case RefreshBlockReason::DisplayInvalidState:         return "display_invalid";
        case RefreshBlockReason::CooldownStartToStart:        return "cooldown_start_to_start";
        case RefreshBlockReason::CooldownRestAfterCompletion: return "cooldown_rest";
        case RefreshBlockReason::TemperatureOutOfRange:       return "temperature_out_of_range";
        case RefreshBlockReason::TemperatureUnknown:          return "temperature_unknown";
        case RefreshBlockReason::BatteryTooLow:               return "battery_too_low";
        case RefreshBlockReason::NoPendingRequest:            return "no_pending_request";
    }
    return "unknown";
}
