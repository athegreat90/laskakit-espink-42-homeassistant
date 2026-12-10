#pragma once

#include <stdint.h>
#include "../core/OperatingProfiles.h"

struct PersistentSettings {
    PowerProfile profile;
    bool clockFormat12h;
    int64_t lastRefreshUtcSec;
    bool valid;
};

class PowerManager {
public:
    static void isolatePeripheralsBeforeSleep();
    static void enterDeepSleep(uint32_t sleepSeconds, int64_t& monotonicBaseSec);

    static PersistentSettings loadNvsSettings(PowerProfile defaultProfile, bool default12h);
    static void saveNvsPreferencesIfChanged(PowerProfile profile, bool clockFormat12h, const PersistentSettings& prev);
    static void saveLastRefreshUtc(int64_t utcSec);
};
