#pragma once

#include <stdint.h>

struct NtpSyncResult {
    bool ok;
    int64_t epochUtcSec;
    int32_t offsetSec;
    float measuredDriftPpm;
    bool driftMeasured;
};

class TimeManager {
public:
    static constexpr int64_t kValidEpochMin = 1700000000LL;  // 2023-11-14T22:13:20Z

    static bool isSystemTimeValid();
    static int64_t nowUtcSec();
    static void applyTimezone(const char* posixTz);

    /**
     * Synchronizes via SNTP using primary & secondary servers with bounded timeout.
     * Requires an active Wi-Fi connection; does not block indefinitely on failure.
     * Updates drift estimate when a previous valid sync epoch is supplied.
     */
    static NtpSyncResult syncNtp(const char* primaryServer,
                                 const char* secondaryServer,
                                 const char* posixTz,
                                 int64_t previousSyncUtcSec,
                                 uint32_t timeoutMs = 8000);

    /**
     * Computes adaptive NTP sync interval based on measured RTC drift (ppm).
     */
    static uint32_t adaptiveSyncIntervalSec(uint32_t baseIntervalSec, float driftPpm, bool driftValid);
};
