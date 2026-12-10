#pragma once

#include <stdint.h>

#ifndef ALLOW_EXPERIMENTAL_1MIN_REFRESH
#define ALLOW_EXPERIMENTAL_1MIN_REFRESH 0
#endif

enum class PowerProfile : uint8_t {
    ClockPriority = 0,
    Performance = 1,
    Balanced = 2,
    MaximumBattery = 3,
    RealtimeExperimental = 4
};

struct ProfileCadence {
    PowerProfile profile;
    const char* id;
    uint32_t screenIntervalSec;
    uint32_t sensorIntervalSec;
    uint32_t mqttIntervalSec;
    uint32_t batteryIntervalSec;
    uint32_t ntpIntervalSec;
    bool requiresExperimentalApproval;
};

namespace OperatingProfiles {

constexpr uint32_t kApprovedClockPriorityScreenSec = 300;  // Conservative 5-min default until shorter interval physically validated

const ProfileCadence& get(PowerProfile profile);
PowerProfile parseOrDefault(const char* name, PowerProfile fallback = PowerProfile::ClockPriority);
const char* toString(PowerProfile profile);
bool isAllowed(PowerProfile profile);
PowerProfile sanitize(PowerProfile requested);

}  // namespace OperatingProfiles
