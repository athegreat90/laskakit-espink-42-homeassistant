#include "BackoffPolicy.h"

uint32_t BackoffPolicy::nextDelaySec(uint8_t consecutiveFailures, uint32_t baseIntervalSec) {
    if (consecutiveFailures == 0) {
        return baseIntervalSec;
    }
    const uint8_t shift = (consecutiveFailures - 1U) > 4U ? 4U : static_cast<uint8_t>(consecutiveFailures - 1U);
    uint64_t delay = static_cast<uint64_t>(baseIntervalSec) << shift;
    if (delay > kMaxBackoffSec) {
        delay = kMaxBackoffSec;
    }
    return static_cast<uint32_t>(delay);
}
