#pragma once

#include <stdint.h>

enum class RefreshStrategy : uint8_t {
    Conservative = 0,
    Predictive = 1
};

struct RefreshTimingPlan {
    int64_t targetDisplayUtcSec;
    int64_t wakeToRefreshUtcSec;
    uint32_t estimatedLatencyMs;
    RefreshStrategy strategyUsed;
};

/**
 * Computes when to start a display refresh so completion lands as close as physically
 * possible to the intended clock boundary without cumulative drift or catch-up bursts.
 */
class PredictiveScheduler {
public:
    static constexpr uint32_t kDefaultStandardLatencyMs = 21500;  // Wake + init + render + 20s refresh
    static constexpr uint32_t kDefaultFastLatencyMs = 13500;
    static constexpr uint32_t kMinClampLatencyMs = 5000;
    static constexpr uint32_t kMaxClampLatencyMs = 35000;

    PredictiveScheduler() = default;

    explicit PredictiveScheduler(uint32_t initialLatencyMs)
        : ewmaLatencyMs_(clampLatency(initialLatencyMs)) {}

    /**
     * Temperature-aware EWMA update after an actual refresh completes.
     * Ignores timed-out or invalid measurements.
     */
    void recordObservation(uint32_t measuredEndToEndMs, float ambientTempC, bool ok);

    uint32_t estimatedLatencyMs(float ambientTempC, bool hasTemp) const;

    /**
     * Plans the next absolute boundary >= now and calculates predictive wake/start epoch.
     * Handles missed deadlines without ever issuing multiple catch-up refreshes.
     */
    RefreshTimingPlan planNext(int64_t nowUtcSec,
                               uint32_t intervalSec,
                               RefreshStrategy strategy,
                               float ambientTempC,
                               bool hasTemp) const;

    /**
     * Returns the wall-clock time that should be rendered on the screen when starting a refresh.
     * In Predictive mode, renders the target boundary minute; in Conservative mode, renders now.
     */
    static int64_t chooseRenderedEpoch(int64_t nowUtcSec, const RefreshTimingPlan& plan);

    /**
     * Signed timing error in seconds after completion: actualCompletion - targetBoundary.
     */
    static int32_t computeTimingErrorSec(int64_t completionUtcSec, int64_t targetBoundaryUtcSec);

private:
    static uint32_t clampLatency(uint32_t ms);
    uint32_t ewmaLatencyMs_ = kDefaultStandardLatencyMs;
    bool hasObservation_ = false;
};
