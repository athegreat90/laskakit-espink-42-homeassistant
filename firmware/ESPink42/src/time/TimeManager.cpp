#include "TimeManager.h"
#include <Arduino.h>
#include <esp_sntp.h>
#include <time.h>
#include <stdlib.h>
#include <math.h>

bool TimeManager::isSystemTimeValid() {
    return nowUtcSec() >= kValidEpochMin;
}

int64_t TimeManager::nowUtcSec() {
    return static_cast<int64_t>(time(nullptr));
}

void TimeManager::applyTimezone(const char* posixTz) {
    if (posixTz != nullptr && posixTz[0] != '\0') {
        setenv("TZ", posixTz, 1);
        tzset();
    }
}

NtpSyncResult TimeManager::syncNtp(const char* primaryServer,
                                   const char* secondaryServer,
                                   const char* posixTz,
                                   int64_t previousSyncUtcSec,
                                   uint32_t timeoutMs) {
    NtpSyncResult res{false, nowUtcSec(), 0, 0.0f, false};
    const int64_t rtcBeforeSync = res.epochUtcSec;
    const bool hadValidBefore = (rtcBeforeSync >= kValidEpochMin);

    if (esp_sntp_enabled()) {
        esp_sntp_stop();
    }
    esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
    esp_sntp_set_sync_mode(SNTP_SYNC_MODE_IMMED);
    if (primaryServer != nullptr && primaryServer[0] != '\0') {
        esp_sntp_setservername(0, primaryServer);
    }
    if (secondaryServer != nullptr && secondaryServer[0] != '\0') {
        esp_sntp_setservername(1, secondaryServer);
    }
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    esp_sntp_init();

    sntp_sync_status_t status = SNTP_SYNC_STATUS_RESET;
    const uint32_t startMs = millis();
    while ((status = sntp_get_sync_status()) == SNTP_SYNC_STATUS_RESET) {
        if ((millis() - startMs) >= timeoutMs) {
            break;
        }
        delay(50);
    }

    esp_sntp_stop();
    applyTimezone(posixTz);

    const int64_t afterSync = nowUtcSec();
    res.epochUtcSec = afterSync;
    if (status == SNTP_SYNC_STATUS_COMPLETED && afterSync >= kValidEpochMin) {
        res.ok = true;
        if (hadValidBefore) {
            res.offsetSec = static_cast<int32_t>(afterSync - rtcBeforeSync);
            if (previousSyncUtcSec >= kValidEpochMin && afterSync > previousSyncUtcSec) {
                const int64_t elapsed = afterSync - previousSyncUtcSec;
                if (elapsed >= 3600) {
                    res.measuredDriftPpm = (static_cast<float>(rtcBeforeSync - afterSync) / static_cast<float>(elapsed)) * 1000000.0f;
                    res.driftMeasured = true;
                }
            }
        }
    }
    return res;
}

uint32_t TimeManager::adaptiveSyncIntervalSec(uint32_t baseIntervalSec, float driftPpm, bool driftValid) {
    if (!driftValid) {
        return baseIntervalSec;
    }
    const float absPpm = fabsf(driftPpm);
    // If RTC crystal drifts > 150 ppm (~13s/day), tighten NTP sync to max 2h so predictive refresh stays accurate.
    if (absPpm > 150.0f && baseIntervalSec > 7200U) {
        return 7200U;
    }
    // If drift is > 80 ppm (~7s/day), cap at 4h.
    if (absPpm > 80.0f && baseIntervalSec > 14400U) {
        return 14400U;
    }
    return baseIntervalSec;
}
