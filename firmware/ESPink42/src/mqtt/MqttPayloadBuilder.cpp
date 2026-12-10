#include "MqttPayloadBuilder.h"
#include "../time/CalendarFormatter.h"
#include <stdio.h>

namespace MqttPayloadBuilder {

namespace {

void formatIsoOrNull(int64_t utcSec, char* buf, size_t cap) {
    if (utcSec <= 0) {
        snprintf(buf, cap, "null");
        return;
    }
    char iso[28];
    CalendarFormatter::formatIso8601Utc(utcSec, iso, sizeof(iso));
    if (iso[0] == '\0') {
        snprintf(buf, cap, "null");
    } else {
        snprintf(buf, cap, "\"%s\"", iso);
    }
}

}  // namespace

size_t buildStateJson(const TelemetryStatePayload& s, char* out, size_t outCap) {
    if (!out || outCap == 0) return 0;

    char tempBuf[16], humBuf[16], voltBuf[16], pctBuf[8];
    if (s.hasEnv) {
        snprintf(tempBuf, sizeof(tempBuf), "%.2f", s.temperatureC);
        snprintf(humBuf, sizeof(humBuf), "%.1f", s.humidityPct);
    } else {
        snprintf(tempBuf, sizeof(tempBuf), "null");
        snprintf(humBuf, sizeof(humBuf), "null");
    }

    if (s.hasBattery) {
        snprintf(voltBuf, sizeof(voltBuf), "%.3f", s.batteryVoltageV);
        snprintf(pctBuf, sizeof(pctBuf), "%u", static_cast<unsigned>(s.batteryPercentage));
    } else {
        snprintf(voltBuf, sizeof(voltBuf), "null");
        snprintf(pctBuf, sizeof(pctBuf), "null");
    }

    char tsNow[32], tsMeas[32], tsDisp[32], tsNtp[32];
    formatIsoOrNull(s.timestampUtcSec, tsNow, sizeof(tsNow));
    formatIsoOrNull(s.lastMeasurementUtcSec, tsMeas, sizeof(tsMeas));
    formatIsoOrNull(s.lastDisplayUpdateUtcSec, tsDisp, sizeof(tsDisp));
    formatIsoOrNull(s.lastNtpSyncUtcSec, tsNtp, sizeof(tsNtp));

    const int n = snprintf(
        out, outCap,
        "{\"temperature\":%s,\"humidity\":%s,\"battery_voltage\":%s,"
        "\"battery_percentage\":%s,\"battery_percentage_estimated\":%s,"
        "\"battery_calibrated\":%s,\"rssi\":%ld,\"power_profile\":\"%s\","
        "\"clock_format\":\"%s\",\"timestamp\":%s,\"last_measurement\":%s,"
        "\"last_display_update\":%s,\"last_ntp_sync\":%s}",
        tempBuf, humBuf, voltBuf, pctBuf,
        s.batteryPercentageEstimated ? "true" : "false",
        s.batteryCalibrated ? "true" : "false",
        static_cast<long>(s.rssiDbm),
        s.powerProfile ? s.powerProfile : "clock_priority",
        s.clockFormat ? s.clockFormat : "12h",
        tsNow, tsMeas, tsDisp, tsNtp);

    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    return static_cast<size_t>(n < static_cast<int>(outCap) ? n : static_cast<int>(outCap - 1));
}

size_t buildDiagnosticsJson(const DiagnosticsPayload& d, char* out, size_t outCap) {
    if (!out || outCap == 0) return 0;

    char tsPub[32], tsNext[32], autBuf[16];
    formatIsoOrNull(d.lastMqttPublishUtcSec, tsPub, sizeof(tsPub));
    formatIsoOrNull(d.nextDisplayUpdateUtcSec, tsNext, sizeof(tsNext));
    if (d.hasAutonomyEstimate) {
        snprintf(autBuf, sizeof(autBuf), "%.1f", d.estimatedAutonomyDays);
    } else {
        snprintf(autBuf, sizeof(autBuf), "null");
    }

    const int n = snprintf(
        out, outCap,
        "{\"firmware_version\":\"%s\",\"refresh_mode\":\"%s\","
        "\"charging_status\":\"%s\",\"last_mqtt_publish\":%s,"
        "\"next_display_update\":%s,\"refresh_duration\":%.2f,"
        "\"refresh_timing_error\":%ld,\"pending_refresh\":%s,"
        "\"battery_capacity_mah\":%ld,\"estimated_battery_autonomy\":%s,"
        "\"free_heap\":%lu,\"wake_reason\":%ld}",
        d.firmwareVersion ? d.firmwareVersion : "0.0.0",
        d.refreshMode ? d.refreshMode : "standard",
        d.chargingStatus ? d.chargingStatus : "unknown",
        tsPub, tsNext,
        d.refreshDurationSec,
        static_cast<long>(d.refreshTimingErrorSec),
        d.pendingRefresh ? "true" : "false",
        static_cast<long>(d.batteryCapacityMah),
        autBuf,
        static_cast<unsigned long>(d.freeHeapBytes),
        static_cast<long>(d.wakeReasonCode));

    if (n < 0) {
        out[0] = '\0';
        return 0;
    }
    return static_cast<size_t>(n < static_cast<int>(outCap) ? n : static_cast<int>(outCap - 1));
}

}  // namespace MqttPayloadBuilder
