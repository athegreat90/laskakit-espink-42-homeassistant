#include "OperatingProfiles.h"
#include <string.h>

namespace OperatingProfiles {

namespace {

constexpr ProfileCadence kProfiles[] = {
    {PowerProfile::ClockPriority,        "clock_priority",        kApprovedClockPriorityScreenSec, 180,  900,  1800, 21600, false},
    {PowerProfile::Performance,          "performance",           300,                             60,   300,  900,  21600, false},
    {PowerProfile::Balanced,             "balanced",              900,                             300,  900,  1800, 43200, false},
    {PowerProfile::MaximumBattery,       "maximum_battery",       3600,                            900,  1800, 3600, 86400, false},
    {PowerProfile::RealtimeExperimental, "realtime_experimental", 60,                              60,   300,  900,  21600, true},
};

}  // namespace

const ProfileCadence& get(PowerProfile profile) {
    const uint8_t idx = static_cast<uint8_t>(profile);
    if (idx < (sizeof(kProfiles) / sizeof(kProfiles[0]))) {
        return kProfiles[idx];
    }
    return kProfiles[0];
}

bool isAllowed(PowerProfile profile) {
    if (profile == PowerProfile::RealtimeExperimental) {
        return ALLOW_EXPERIMENTAL_1MIN_REFRESH != 0;
    }
    return static_cast<uint8_t>(profile) <= static_cast<uint8_t>(PowerProfile::MaximumBattery);
}

PowerProfile sanitize(PowerProfile requested) {
    return isAllowed(requested) ? requested : PowerProfile::ClockPriority;
}

PowerProfile parseOrDefault(const char* name, PowerProfile fallback) {
    if (name == nullptr) {
        return sanitize(fallback);
    }
    for (const auto& entry : kProfiles) {
        if (strcmp(name, entry.id) == 0) {
            return sanitize(entry.profile);
        }
    }
    return sanitize(fallback);
}

const char* toString(PowerProfile profile) {
    return get(profile).id;
}

}  // namespace OperatingProfiles
