#include "PredictiveScheduler.h"

uint32_t PredictiveScheduler::clampLatency(uint32_t ms) {
    if (ms < kMinClampLatencyMs) return kMinClampLatencyMs;
    if (ms > kMaxClampLatencyMs) return kMaxClampLatencyMs;
    return ms;
}

void PredictiveScheduler::recordObservation(uint32_t measuredEndToEndMs, float ambientTempC, bool ok) {
    (void)ambientTempC;
    if (!ok) {
        return;
    }
    const uint32_t sample = clampLatency(measuredEndToEndMs);
    if (!hasObservation_) {
        ewmaLatencyMs_ = sample;
        hasObservation_ = true;
        return;
    }
    // Robust EWMA (alpha = 0.25) with spike guard (+/- 6s max step per sample)
    int32_t delta = static_cast<int32_t>(sample) - static_cast<int32_t>(ewmaLatencyMs_);
    if (delta > 6000) delta = 6000;
    if (delta < -6000) delta = -6000;
    const int32_t updated = static_cast<int32_t>(ewmaLatencyMs_) + (delta / 4);
    ewmaLatencyMs_ = clampLatency(static_cast<uint32_t>(updated));
}

uint32_t PredictiveScheduler::estimatedLatencyMs(float ambientTempC, bool hasTemp) const {
    int32_t est = static_cast<int32_t>(ewmaLatencyMs_);
    if (hasTemp && ambientTempC < 18.0f) {
        // E-paper viscosity increases at cooler room temperatures (~180 ms/C below 18C)
        const float coldDelta = 18.0f - ambientTempC;
        est += static_cast<int32_t>(coldDelta * 180.0f);
    }
    return clampLatency(static_cast<uint32_t>(est));
}

RefreshTimingPlan PredictiveScheduler::planNext(int64_t nowUtcSec,
                                                uint32_t intervalSec,
                                                RefreshStrategy strategy,
                                                float ambientTempC,
                                                bool hasTemp) const {
    const uint32_t safeInterval = (intervalSec == 0U) ? 300U : intervalSec;
    const uint32_t estMs = estimatedLatencyMs(ambientTempC, hasTemp);
    const int64_t leadSec = (strategy == RefreshStrategy::Predictive)
                                ? static_cast<int64_t>((estMs + 500U) / 1000U)
                                : 0;

    // Absolute alignment prevents accumulated wake/refresh drift across sleep cycles.
    const int64_t step = static_cast<int64_t>(safeInterval);
    int64_t targetBoundary = ((nowUtcSec / step) + 1) * step;
    int64_t startEpoch = targetBoundary - leadSec;

    // If start time is already in the past (missed deadline / NTP jump), advance to the
    // following boundary so we never burst consecutive catch-up refreshes.
    if (startEpoch <= nowUtcSec) {
        // Allow small 2-second grace window for current boundary before skipping to next
        if ((nowUtcSec - startEpoch) <= 2) {
            startEpoch = nowUtcSec;
        } else {
            targetBoundary += step;
            startEpoch = targetBoundary - leadSec;
        }
    }

    return {targetBoundary, startEpoch, estMs, strategy};
}

int64_t PredictiveScheduler::chooseRenderedEpoch(int64_t nowUtcSec, const RefreshTimingPlan& plan) {
    if (plan.strategyUsed == RefreshStrategy::Predictive) {
        // Render target boundary if we are within the predictive pre-refresh window
        const int64_t diff = plan.targetDisplayUtcSec - nowUtcSec;
        if (diff >= -5 && diff <= static_cast<int64_t>((kMaxClampLatencyMs / 1000U) + 2U)) {
            return plan.targetDisplayUtcSec;
        }
    }
    return nowUtcSec;
}

int32_t PredictiveScheduler::computeTimingErrorSec(int64_t completionUtcSec, int64_t targetBoundaryUtcSec) {
    return static_cast<int32_t>(completionUtcSec - targetBoundaryUtcSec);
}
