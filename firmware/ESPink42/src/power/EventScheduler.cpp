#include "EventScheduler.h"

namespace {

bool isDueWithin(int64_t nowSec, int64_t deadlineSec, uint32_t windowSec) {
    return deadlineSec <= (nowSec + static_cast<int64_t>(windowSec));
}

int64_t minDeadline(int64_t a, int64_t b) {
    return (a < b) ? a : b;
}

}  // namespace

WakeActions EventScheduler::evaluateWake(int64_t nowMonoSec,
                                         const WakeDeadlines& d,
                                         bool timeValid,
                                         bool protectiveLowBattery) {
    WakeActions a{};

    if (protectiveLowBattery) {
        // Protective mode: only check battery occasionally; skip routine display/MQTT
        a.runBattery = true;
        a.sleepDurationSec = kMaxSleepSec;
        return a;
    }

    a.runBattery = isDueWithin(nowMonoSec, d.nextBatteryMonoSec, kCoalesceWindowSec);
    a.runSensor = isDueWithin(nowMonoSec, d.nextSensorMonoSec, kCoalesceWindowSec);
    a.runDisplay = d.manualPending || isDueWithin(nowMonoSec, d.nextDisplayMonoSec, kCoalesceWindowSec);
    a.runNtp = (!timeValid) || isDueWithin(nowMonoSec, d.nextNtpMonoSec, kCoalesceWindowSec);

    const bool retryDue = (d.nextRetryMonoSec > 0) && isDueWithin(nowMonoSec, d.nextRetryMonoSec, kCoalesceWindowSec);
    a.runMqtt = isDueWithin(nowMonoSec, d.nextMqttMonoSec, kCoalesceWindowSec) || retryDue || d.discoveryNeeded;
    a.runDiscovery = d.discoveryNeeded;
    a.runWifi = a.runNtp || a.runMqtt;

    // If we are about to refresh the display and don't yet have a fresh sensor reading, grab one first
    if (a.runDisplay) {
        a.runSensor = true;
        a.runBattery = true;
    }
    if (a.runMqtt) {
        a.runBattery = true;
        a.runSensor = true;
    }

    return a;
}

uint32_t EventScheduler::computeNextSleepSec(int64_t nowMonoSec,
                                             const WakeDeadlines& d,
                                             bool protectiveLowBattery) {
    if (protectiveLowBattery) {
        return kMaxSleepSec;
    }

    int64_t earliest = minDeadline(d.nextDisplayMonoSec, d.nextSensorMonoSec);
    earliest = minDeadline(earliest, d.nextBatteryMonoSec);
    earliest = minDeadline(earliest, d.nextMqttMonoSec);
    earliest = minDeadline(earliest, d.nextNtpMonoSec);
    if (d.nextRetryMonoSec > 0) {
        earliest = minDeadline(earliest, d.nextRetryMonoSec);
    }

    int64_t delta = earliest - nowMonoSec;
    if (delta < static_cast<int64_t>(kMinSleepSec)) {
        delta = static_cast<int64_t>(kMinSleepSec);
    }
    if (delta > static_cast<int64_t>(kMaxSleepSec)) {
        delta = static_cast<int64_t>(kMaxSleepSec);
    }
    return static_cast<uint32_t>(delta);
}
