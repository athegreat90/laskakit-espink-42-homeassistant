#pragma once

#include <stdint.h>

class BackoffPolicy {
public:
    static constexpr uint32_t kInitialBackoffSec = 900;   // 15 min
    static constexpr uint32_t kMaxBackoffSec = 3600;      // 60 min cap
    static constexpr uint8_t kMaxRetriesBeforeLongWait = 5;

    static uint32_t nextDelaySec(uint8_t consecutiveFailures, uint32_t baseIntervalSec = kInitialBackoffSec);
};
