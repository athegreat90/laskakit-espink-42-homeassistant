#pragma once

#include <stdint.h>

struct WakeDeadlines {
    int64_t nextDisplayMonoSec;
    int64_t nextSensorMonoSec;
    int64_t nextBatteryMonoSec;
    int64_t nextMqttMonoSec;
    int64_t nextNtpMonoSec;
    int64_t nextRetryMonoSec;  // <= 0 if no active retry pending
    bool discoveryNeeded;
    bool manualPending;
};

struct WakeActions {
    bool runBattery;
    bool runSensor;
    bool runWifi;
    bool runNtp;
    bool runMqtt;
    bool runDiscovery;
    bool runDisplay;
    uint32_t sleepDurationSec;
};

/**
 * Coalesces independent deadlines into minimal wake cycles and selects the next
 * deep-sleep duration.
 */
class EventScheduler {
public:
    static constexpr uint32_t kCoalesceWindowSec = 15U;
    static constexpr uint32_t kMinSleepSec = 5U;
    static constexpr uint32_t kMaxSleepSec = 21600U;  // 6h protective / max cap

    static WakeActions evaluateWake(int64_t nowMonoSec,
                                    const WakeDeadlines& d,
                                    bool timeValid,
                                    bool protectiveLowBattery);

    static uint32_t computeNextSleepSec(int64_t nowMonoSec,
                                        const WakeDeadlines& d,
                                        bool protectiveLowBattery);
};
