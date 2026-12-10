/**
 * LaskaKit ESPink-4.2 — Four-Colour Smart Clock & Home Assistant Environmental Dashboard
 *
 * Priorities:
 * 1. Hardware safety (unbypassable RefreshSafetyGate, 180s min rest / 300s default, 0-40C window)
 * 2. Accurate NTP + RTC timekeeping & predictive boundary refresh
 * 3. Deep-sleep battery autonomy with coalesced wake cycles
 * 4. Offline resilience & genuine MQTT QoS 1 Home Assistant integration
 */

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_mac.h>
#include <esp_sleep.h>
#include <stdio.h>
#include <string.h>

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#ifndef ESPINK_OFFLINE_PREVIEW
#define ESPINK_OFFLINE_PREVIEW 1
#endif
#endif

#if __has_include("ca_cert.h") && MQTT_TLS_USE_CUSTOM_CA
#include "ca_cert.h"
#define HAVE_CUSTOM_CA_CERT 1
#else
#define HAVE_CUSTOM_CA_CERT 0
#endif

#ifndef FAST_REFRESH_START_HOUR
#define FAST_REFRESH_START_HOUR 6
#endif
#ifndef FAST_REFRESH_END_HOUR
#define FAST_REFRESH_END_HOUR 22
#endif

#include "pin_config.h"
#include "src/core/OperatingProfiles.h"
#include "src/core/RtcState.h"
#include "src/display/Canvas4C.h"
#include "src/display/DashboardLayout.h"
#include "src/display/DashboardRenderer.h"
#include "src/display/Jd79668Driver.h"
#include "src/sensors/EnvEvaluator.h"
#include "src/sensors/Sht40Sensor.h"
#include "src/battery/BatteryEstimator.h"
#include "src/battery/BatteryManager.h"
#include "src/network/BackoffPolicy.h"
#include "src/network/WifiManager.h"
#include "src/mqtt/CommandQueue.h"
#include "src/mqtt/HaDiscovery.h"
#include "src/mqtt/MqttManager.h"
#include "src/mqtt/MqttPayloadBuilder.h"
#include "src/time/CalendarFormatter.h"
#include "src/time/PredictiveScheduler.h"
#include "src/time/TimeManager.h"
#include "src/power/EventScheduler.h"
#include "src/power/PowerManager.h"
#include "src/power/RefreshSafetyGate.h"

// Compiled safety invariants (cannot be bypassed by config.h)
static_assert(ALLOW_EXPERIMENTAL_1MIN_REFRESH == 0, "1-minute experimental refresh must stay compile-time disabled.");
static_assert(RefreshSafetyGate::kMinRestAfterCompletionSec >= 180U, "Panel rest floor must be >= 180s.");
static_assert(RefreshSafetyGate::kMinStartToStartSec >= 180U, "Panel start-to-start floor must be >= 180s.");

#define FW_STR_HELPER(x) #x
#define FW_STR(x) FW_STR_HELPER(x)
#ifndef FW_VERSION_RAW
#define FW_VERSION_RAW 0.1.0
#endif
static constexpr const char* kFirmwareVersion = FW_STR(FW_VERSION_RAW);

RTC_DATA_ATTR static RtcStateData gRtc;

namespace {

Canvas4C gCanvas;
Jd79668Driver gDisplay;

bool shouldUseFastRefresh(int64_t refUtc, bool isTimeValid) {
    return FAST_REFRESH_ENABLED && CalendarFormatter::isWithinLocalHourWindow(
        refUtc, TIMEZONE_POSIX, isTimeValid,
        static_cast<uint8_t>(FAST_REFRESH_START_HOUR),
        static_cast<uint8_t>(FAST_REFRESH_END_HOUR));
}

void buildDeviceId(char* out, size_t cap) {
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(out, cap, "espink42_%02x%02x%02x", mac[3], mac[4], mac[5]);
}

uint32_t simpleHash(const char* s) {
    uint32_t h = 2166136261UL;
    if (!s) return h;
    while (*s) {
        h ^= static_cast<uint8_t>(*s++);
        h *= 16777619UL;
    }
    return h;
}

void logInfo(const char* fmt, ...) {
#if PRODUCTION_VERBOSE_SERIAL
    va_list args;
    va_start(args, fmt);
    char buf[224];
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    Serial.println(buf);
#else
    (void)fmt;
#endif
}

DashboardViewModel buildViewModel(const RtcStateData& rtc,
                                  int64_t renderEpochUtc,
                                  bool timeValid,
                                  DisplayLanguage lang,
                                  const ProfileCadence& cadence,
                                  const EnvThresholds& envCfg,
                                  bool networkOffline) {
    DashboardViewModel vm{};
    const FormattedClockDate dt = CalendarFormatter::formatDashboardDateTime(
        renderEpochUtc, TIMEZONE_POSIX, rtc.clockFormat12h, lang, timeValid);

    snprintf(vm.weekday, sizeof(vm.weekday), "%s", dt.weekday);
    snprintf(vm.fullDate, sizeof(vm.fullDate), "%s", dt.fullDate);
    snprintf(vm.clockMain, sizeof(vm.clockMain), "%s", dt.clockMain);
    snprintf(vm.clockAmPm, sizeof(vm.clockAmPm), "%s", dt.clockAmPm);
    vm.timeValid = dt.valid;
    vm.isSnapshot = dt.valid && (cadence.screenIntervalSec > 60U);
    snprintf(vm.snapshotLabel, sizeof(vm.snapshotLabel), "%s",
             (lang == DisplayLanguage::Spanish) ? "INSTANTÁNEA" : "SNAPSHOT");

    // Battery
    if (rtc.hasBattery) {
        const BatteryLevelState bState = static_cast<BatteryLevelState>(rtc.prevBatteryState);
        vm.batteryLevel = BatteryEstimator::toAlertLevel(bState);
        if (bState == BatteryLevelState::VeryLow || bState == BatteryLevelState::ProtectiveCutoff) {
            snprintf(vm.batteryText, sizeof(vm.batteryText), "CRIT %u%%", static_cast<unsigned>(rtc.lastBatteryPct));
        } else if (bState == BatteryLevelState::Low) {
            snprintf(vm.batteryText, sizeof(vm.batteryText), "LOW %u%%", static_cast<unsigned>(rtc.lastBatteryPct));
        } else {
            snprintf(vm.batteryText, sizeof(vm.batteryText), "%u%%", static_cast<unsigned>(rtc.lastBatteryPct));
        }
        snprintf(vm.batteryVoltageText, sizeof(vm.batteryVoltageText), "%.2f V", rtc.lastBatteryV);
    } else {
        vm.batteryLevel = AlertLevel::Critical;
        snprintf(vm.batteryText, sizeof(vm.batteryText), "--%%");
        snprintf(vm.batteryVoltageText, sizeof(vm.batteryVoltageText), "--- V");
    }

    // Environment
    const bool es = (lang == DisplayLanguage::Spanish);
    snprintf(vm.tempBanner, sizeof(vm.tempBanner), "%s", es ? "TEMPERATURA" : "TEMPERATURE");
    snprintf(vm.humBanner, sizeof(vm.humBanner), "%s", es ? "HUMEDAD" : "HUMIDITY");

    if (rtc.hasEnv) {
        const EnvBand tBand = static_cast<EnvBand>(rtc.prevTempBand);
        const EnvBand hBand = static_cast<EnvBand>(rtc.prevHumBand);
        vm.tempValid = true;
        vm.humValid = true;
        snprintf(vm.tempValue, sizeof(vm.tempValue), "%.1f°C", rtc.lastTempC);
        snprintf(vm.humValue, sizeof(vm.humValue), "%.0f%%", rtc.lastHumPct);
        snprintf(vm.tempStatus, sizeof(vm.tempStatus), "%s", EnvEvaluator::temperatureLabel(tBand, lang));
        snprintf(vm.humStatus, sizeof(vm.humStatus), "%s", EnvEvaluator::humidityLabel(hBand, lang));
        vm.tempLevel = EnvEvaluator::bandToAlertLevel(tBand);
        vm.humLevel = EnvEvaluator::bandToAlertLevel(hBand);
        (void)envCfg;
    } else {
        vm.tempValid = false;
        vm.humValid = false;
        snprintf(vm.tempValue, sizeof(vm.tempValue), "--.-°C");
        snprintf(vm.humValue, sizeof(vm.humValue), "--%%");
        snprintf(vm.tempStatus, sizeof(vm.tempStatus), "%s", es ? "ERROR SENSOR" : "SENSOR ERR");
        snprintf(vm.humStatus, sizeof(vm.humStatus), "%s", es ? "ERROR SENSOR" : "SENSOR ERR");
        vm.tempLevel = AlertLevel::Critical;
        vm.humLevel = AlertLevel::Critical;
    }

    // Footer
    if (networkOffline || rtc.consecutiveNetFailures >= 2U) {
        snprintf(vm.mqttStatus, sizeof(vm.mqttStatus), "%s", es ? "MQTT SIN CONEX." : "MQTT OFFLINE");
        vm.mqttLevel = AlertLevel::Critical;
    } else if (rtc.pendingTelemetry || rtc.consecutiveNetFailures == 1U) {
        snprintf(vm.mqttStatus, sizeof(vm.mqttStatus), "%s", es ? "MQTT REINTENTO" : "MQTT RETRY");
        vm.mqttLevel = AlertLevel::Warning;
    } else {
        snprintf(vm.mqttStatus, sizeof(vm.mqttStatus), "MQTT OK");
        vm.mqttLevel = AlertLevel::Normal;
    }

    if (dt.valid) {
        snprintf(vm.updatedText, sizeof(vm.updatedText), "%s %s%s%s",
                 es ? "ACT." : "UPDATED",
                 dt.clockMain,
                 dt.clockAmPm[0] ? " " : "",
                 dt.clockAmPm);
    } else {
        snprintf(vm.updatedText, sizeof(vm.updatedText), "%s", es ? "SIN SINCR." : "NO SYNC");
    }

    return vm;
}

}  // namespace

void setup() {
    gpio_deep_sleep_hold_dis();
    gpio_hold_dis(static_cast<gpio_num_t>(PIN_PERIPHERAL_POWER));

    if (PRODUCTION_VERBOSE_SERIAL) {
        Serial.begin(115200);
        uint32_t waitMs = millis();
        while (!Serial && (millis() - waitMs < 400)) {
            delay(10);
        }
    }

    const esp_sleep_wakeup_cause_t wakeCause = esp_sleep_get_wakeup_cause();
    const bool coldBoot = (wakeCause == ESP_SLEEP_WAKEUP_UNDEFINED) || !RtcState::validate(gRtc);
    const PersistentSettings nvs = PowerManager::loadNvsSettings(
        OperatingProfiles::parseOrDefault(DEFAULT_POWER_PROFILE), CLOCK_FORMAT_12H);

    if (coldBoot) {
        RtcState::resetToDefaults(gRtc, nvs.profile, nvs.clockFormat12h);
        if (nvs.lastRefreshUtcSec >= TimeManager::kValidEpochMin) {
            gRtc.lastDisplayUpdateUtcSec = nvs.lastRefreshUtcSec;
        }
        // Conservatively establish cooldown if NVS shows a recent refresh before an unexpected reset
        if (nvs.lastRefreshUtcSec > 0 && TimeManager::isSystemTimeValid()) {
            const int64_t ago = TimeManager::nowUtcSec() - nvs.lastRefreshUtcSec;
            if (ago >= 0 && ago < static_cast<int64_t>(RefreshSafetyGate::kMinStartToStartSec)) {
                gRtc.lastRefreshStartMonoSec = -ago;
                gRtc.lastRefreshCompleteMonoSec = -ago;
            }
        }
    }
    gRtc.bootCount += 1U;

    TimeManager::applyTimezone(TIMEZONE_POSIX);
    const PowerProfile activeProfile = OperatingProfiles::sanitize(static_cast<PowerProfile>(gRtc.activeProfile));
    const ProfileCadence& cadence = OperatingProfiles::get(activeProfile);
    const DisplayLanguage lang = CalendarFormatter::parseLanguage(DISPLAY_LANGUAGE);
    const int64_t nowMono = gRtc.monotonicEpochBaseSec;
    int64_t nowUtc = TimeManager::nowUtcSec();
    bool timeValid = TimeManager::isSystemTimeValid();

    logInfo("Boot #%lu wake=%d ver=%s profile=%s",
            static_cast<unsigned long>(gRtc.bootCount), static_cast<int>(wakeCause),
            kFirmwareVersion, cadence.id);

    // Build deadlines from current RTC timestamps
    WakeDeadlines deadlines{};
    deadlines.nextBatteryMonoSec = (gRtc.hasBattery && gRtc.lastBatteryUtcSec > 0 && timeValid)
                                       ? (nowMono + (static_cast<int64_t>(cadence.batteryIntervalSec) - (nowUtc - gRtc.lastBatteryUtcSec)))
                                       : nowMono;
    deadlines.nextSensorMonoSec = (gRtc.hasEnv && gRtc.lastMeasurementUtcSec > 0 && timeValid)
                                      ? (nowMono + (static_cast<int64_t>(cadence.sensorIntervalSec) - (nowUtc - gRtc.lastMeasurementUtcSec)))
                                      : nowMono;
    deadlines.nextMqttMonoSec = (gRtc.lastMqttPublishUtcSec > 0 && timeValid)
                                    ? (nowMono + (static_cast<int64_t>(cadence.mqttIntervalSec) - (nowUtc - gRtc.lastMqttPublishUtcSec)))
                                    : nowMono;
    const uint32_t ntpInterval = TimeManager::adaptiveSyncIntervalSec(
        cadence.ntpIntervalSec, gRtc.measuredDriftPpm, gRtc.driftValid);
    deadlines.nextNtpMonoSec = (gRtc.lastNtpSyncUtcSec > 0 && timeValid)
                                   ? (nowMono + (static_cast<int64_t>(ntpInterval) - (nowUtc - gRtc.lastNtpSyncUtcSec)))
                                   : nowMono;
    const int64_t predictiveLeadSec = PREDICTIVE_REFRESH_ENABLED
                                          ? static_cast<int64_t>((gRtc.ewmaLatencyMs + 500U) / 1000U)
                                          : 0;
    deadlines.nextDisplayMonoSec = (gRtc.nextPlannedDisplayUtcSec > 0 && timeValid)
                                       ? (nowMono + (gRtc.nextPlannedDisplayUtcSec - predictiveLeadSec - nowUtc))
                                       : nowMono;
    deadlines.nextRetryMonoSec = gRtc.nextNetRetryMonoSec;
    const uint32_t verHash = simpleHash(kFirmwareVersion);
    deadlines.discoveryNeeded = !gRtc.discoveryPublished || (gRtc.discoveryVersionHash != verHash);
    deadlines.manualPending = gRtc.pendingRefresh;

    const bool earlyProtective = gRtc.hasBattery &&
                                 (static_cast<BatteryLevelState>(gRtc.prevBatteryState) == BatteryLevelState::ProtectiveCutoff);
    WakeActions actions = EventScheduler::evaluateWake(nowMono, deadlines, timeValid, earlyProtective);

    // 1. Always measure resting battery voltage FIRST (before Wi-Fi or display refresh)
    if (actions.runBattery || coldBoot) {
        const BatteryConfig batCfg{
            BATTERY_DIVIDER_RATIO,
            BATTERY_CALIBRATION_GAIN,
            BATTERY_CALIBRATION_OFFSET,
            (BATTERY_CALIBRATION_GAIN != 1.0f || BATTERY_CALIBRATION_OFFSET != 0.0f)
        };
        const BatteryReading bat = BatteryManager::measure(
            batCfg, static_cast<BatteryLevelState>(gRtc.prevBatteryState), nowUtc);
        if (bat.valid) {
            gRtc.hasBattery = true;
            gRtc.lastBatteryV = bat.voltageV;
            gRtc.lastBatteryPct = bat.socPercent;
            gRtc.prevBatteryState = static_cast<uint8_t>(bat.levelState);
            gRtc.lastBatteryUtcSec = nowUtc;
            if (bat.levelState == BatteryLevelState::Low || bat.levelState == BatteryLevelState::VeryLow) {
                actions.runDisplay = true;
                actions.runMqtt = true;
                actions.runWifi = true;
            }
        }
    }

    const BatteryLevelState batLevel = static_cast<BatteryLevelState>(gRtc.prevBatteryState);
    const bool protectiveCutoff = gRtc.hasBattery && (batLevel == BatteryLevelState::ProtectiveCutoff);

    // 2. Measure SHT40 before Wi-Fi radio activity to minimize thermal self-heating bias
    const EnvThresholds envCfg{};
    if ((actions.runSensor || coldBoot) && !protectiveCutoff) {
        const EnvReading env = Sht40Sensor::measureOnce(
            TEMPERATURE_OFFSET, HUMIDITY_OFFSET, nowUtc, true);
        if (env.valid) {
            const bool sig = EnvEvaluator::isSignificantChange(
                gRtc.lastTempC, env.temperatureC, gRtc.lastHumPct, env.humidityPct,
                gRtc.hasEnv, true, envCfg);
            gRtc.hasEnv = true;
            gRtc.lastTempC = env.temperatureC;
            gRtc.lastHumPct = env.humidityPct;
            gRtc.lastMeasurementUtcSec = nowUtc;
            gRtc.prevTempBand = static_cast<uint8_t>(
                EnvEvaluator::classifyTemperature(env.temperatureC, true, static_cast<EnvBand>(gRtc.prevTempBand), envCfg));
            gRtc.prevHumBand = static_cast<uint8_t>(
                EnvEvaluator::classifyHumidity(env.humidityPct, true, static_cast<EnvBand>(gRtc.prevHumBand), envCfg));
            if (sig) {
                actions.runMqtt = true;
                actions.runWifi = true;
                gRtc.pendingTelemetry = true;
            }
        } else {
            gRtc.hasEnv = false;
            gRtc.prevTempBand = static_cast<uint8_t>(EnvBand::Invalid);
            gRtc.prevHumBand = static_cast<uint8_t>(EnvBand::Invalid);
        }
    }

    // 3. Wi-Fi, NTP, and MQTT QoS 1 (skipped in offline preview build or protective cutoff after final alert)
    char deviceId[24] = {0};
    buildDeviceId(deviceId, sizeof(deviceId));
    bool networkOffline = false;
    int32_t rssi = 0;

#if !defined(ESPINK_OFFLINE_PREVIEW) || (ESPINK_OFFLINE_PREVIEW == 0)
    const bool allowNet = (!protectiveCutoff) || (!gRtc.criticalAlertSent);
    if ((actions.runWifi || gRtc.pendingTelemetry) && allowNet) {
        const WifiConnectConfig wifiCfg{
            WIFI_SSID, WIFI_PASSWORD, WIFI_CONNECT_TIMEOUT_MS, WIFI_TX_POWER_DBM_QTR,
            WIFI_USE_STATIC_IP, WIFI_STATIC_IP, WIFI_STATIC_GATEWAY, WIFI_STATIC_SUBNET, WIFI_STATIC_DNS
        };
        const WifiConnectResult wres = WifiManager::connect(wifiCfg, gRtc.wifiCache);
        if (wres.connected) {
            gRtc.wifiCache = wres.updatedCache;
            rssi = wres.rssiDbm;

            if (actions.runNtp || !timeValid) {
                const NtpSyncResult nres = TimeManager::syncNtp(
                    NTP_SERVER_PRIMARY, NTP_SERVER_SECONDARY, TIMEZONE_POSIX, gRtc.lastNtpSyncUtcSec);
                if (nres.ok) {
                    nowUtc = nres.epochUtcSec;
                    timeValid = true;
                    gRtc.lastNtpSyncUtcSec = nowUtc;
                    if (gRtc.hasBattery && gRtc.lastBatteryUtcSec < TimeManager::kValidEpochMin) {
                        gRtc.lastBatteryUtcSec = nowUtc;
                    }
                    if (gRtc.hasEnv && gRtc.lastMeasurementUtcSec < TimeManager::kValidEpochMin) {
                        gRtc.lastMeasurementUtcSec = nowUtc;
                    }
                    if (nres.driftMeasured) {
                        gRtc.measuredDriftPpm = nres.measuredDriftPpm;
                        gRtc.driftValid = true;
                    }
                }
            }

            if (actions.runMqtt || gRtc.pendingTelemetry) {
                char stateJson[512];
                char diagJson[512];

                const TelemetryStatePayload sp{
                    gRtc.hasEnv, gRtc.lastTempC, gRtc.lastHumPct,
                    gRtc.hasBattery, gRtc.lastBatteryV, gRtc.lastBatteryPct,
                    true, (BATTERY_CALIBRATION_GAIN != 1.0f || BATTERY_CALIBRATION_OFFSET != 0.0f),
                    rssi, cadence.id, gRtc.clockFormat12h ? "12h" : "24h",
                    timeValid ? nowUtc : 0,
                    gRtc.lastMeasurementUtcSec, gRtc.lastDisplayUpdateUtcSec, gRtc.lastNtpSyncUtcSec
                };
                int64_t diagNextDisplayUtc = gRtc.nextPlannedDisplayUtcSec;
                if (timeValid && diagNextDisplayUtc <= nowUtc) {
                    const RefreshStrategy previewStrat = PREDICTIVE_REFRESH_ENABLED
                                                             ? RefreshStrategy::Predictive
                                                             : RefreshStrategy::Conservative;
                    const RefreshTimingPlan previewPlan = PredictiveScheduler(gRtc.ewmaLatencyMs).planNext(
                        nowUtc, cadence.screenIntervalSec, previewStrat, gRtc.lastTempC, gRtc.hasEnv);
                    diagNextDisplayUtc = previewPlan.targetDisplayUtcSec;
                }

                const DiagnosticsPayload dp{
                    kFirmwareVersion,
                    shouldUseFastRefresh(nowUtc, timeValid) ? "fast" : "standard",
                    BatteryEstimator::chargingToString(ChargingState::Unknown),
                    timeValid ? nowUtc : gRtc.lastMqttPublishUtcSec,
                    diagNextDisplayUtc,
                    static_cast<float>(gRtc.lastRefreshDurationMs) / 1000.0f,
                    gRtc.lastTimingErrorSec,
                    gRtc.pendingRefresh,
                    BATTERY_CAPACITY_MAH,
                    0.0f,
                    false,
                    ESP.getFreeHeap(),
                    static_cast<int32_t>(wakeCause)
                };

                MqttPayloadBuilder::buildStateJson(sp, stateJson, sizeof(stateJson));
                MqttPayloadBuilder::buildDiagnosticsJson(dp, diagJson, sizeof(diagJson));

                CommandQueue cmdQueue;
                for (size_t i = 0; i < 4; ++i) {
                    cmdQueue.seedRecentId(gRtc.recentCmdIds[i]);
                }

                const char* customCa = nullptr;
#if HAVE_CUSTOM_CA_CERT
                customCa = MQTT_CUSTOM_CA_PEM;
#endif
                const MqttConnectConfig mCfg{
                    MQTT_HOST, MQTT_PORT, MQTT_USERNAME, MQTT_PASSWORD,
                    MQTT_TLS_ENABLED, customCa, deviceId, MQTT_TOPIC_PREFIX, MQTT_DISCOVERY_PREFIX
                };
                const HaDiscoveryConfig dCfg{
                    MQTT_DISCOVERY_PREFIX, MQTT_TOPIC_PREFIX, deviceId,
                    DEVICE_FRIENDLY_NAME, kFirmwareVersion, (BATTERY_CAPACITY_MAH > 0)
                };

                const MqttSessionResult mres = MqttManager::runSession(
                    mCfg, stateJson, diagJson, deadlines.discoveryNeeded, dCfg,
                    cmdQueue, nowUtc, timeValid);

                if (mres.connected && mres.statePublishedQos1) {
                    gRtc.consecutiveNetFailures = 0;
                    gRtc.nextNetRetryMonoSec = 0;
                    gRtc.pendingTelemetry = false;
                    gRtc.lastMqttPublishUtcSec = nowUtc;
                    if (deadlines.discoveryNeeded && mres.discoveryPublished) {
                        gRtc.discoveryPublished = true;
                        gRtc.discoveryVersionHash = verHash;
                    }
                    if (mres.haBirthReceived) {
                        gRtc.discoveryPublished = false;  // Re-publish discovery on next cycle after HA restart
                    }
                    if (protectiveCutoff) {
                        gRtc.criticalAlertSent = true;
                    }
                } else {
                    networkOffline = true;
                    gRtc.pendingTelemetry = true;
                    if (gRtc.consecutiveNetFailures < 10U) gRtc.consecutiveNetFailures++;
                    gRtc.nextNetRetryMonoSec = nowMono + static_cast<int64_t>(
                        BackoffPolicy::nextDelaySec(gRtc.consecutiveNetFailures));
                }

                // Process deferred HA commands
                for (uint8_t i = 0; i < mres.receivedCommandCount; ++i) {
                    const ParsedCommand& c = mres.receivedCommands[i];
                    if (c.commandId[0] != '\0') {
                        memmove(&gRtc.recentCmdIds[1], &gRtc.recentCmdIds[0], sizeof(gRtc.recentCmdIds[0]) * 3U);
                        strncpy(gRtc.recentCmdIds[0], c.commandId, sizeof(gRtc.recentCmdIds[0]) - 1);
                    }
                    switch (c.type) {
                        case CommandType::RefreshDisplay:
                            gRtc.pendingRefresh = true;
                            gRtc.pendingRefreshKind = static_cast<uint8_t>(RefreshKind::MqttCommand);
                            actions.runDisplay = true;
                            break;
                        case CommandType::SyncTime: {
                            const NtpSyncResult cmdNtp = TimeManager::syncNtp(
                                NTP_SERVER_PRIMARY, NTP_SERVER_SECONDARY, TIMEZONE_POSIX, gRtc.lastNtpSyncUtcSec);
                            if (cmdNtp.ok) {
                                nowUtc = cmdNtp.epochUtcSec;
                                timeValid = true;
                                gRtc.lastNtpSyncUtcSec = nowUtc;
                                if (cmdNtp.driftMeasured) {
                                    gRtc.measuredDriftPpm = cmdNtp.measuredDriftPpm;
                                    gRtc.driftValid = true;
                                }
                            }
                            break;
                        }
                        case CommandType::MeasureSensors:
                            actions.runSensor = true;
                            break;
                        case CommandType::SetPowerProfile:
                            gRtc.activeProfile = static_cast<uint8_t>(OperatingProfiles::parseOrDefault(c.value, activeProfile));
                            PowerManager::saveNvsPreferencesIfChanged(
                                static_cast<PowerProfile>(gRtc.activeProfile), gRtc.clockFormat12h, nvs);
                            actions.runDisplay = true;
                            break;
                        case CommandType::SetClockFormat:
                            gRtc.clockFormat12h = (strcmp(c.value, "24h") != 0);
                            PowerManager::saveNvsPreferencesIfChanged(
                                static_cast<PowerProfile>(gRtc.activeProfile), gRtc.clockFormat12h, nvs);
                            actions.runDisplay = true;
                            break;
                        default:
                            break;
                    }
                }
            }
        } else {
            networkOffline = true;
            gRtc.pendingTelemetry = true;
            if (gRtc.consecutiveNetFailures < 10U) gRtc.consecutiveNetFailures++;
            gRtc.nextNetRetryMonoSec = nowMono + static_cast<int64_t>(
                BackoffPolicy::nextDelaySec(gRtc.consecutiveNetFailures));
        }
        WifiManager::disconnectAndOff();
    }
#endif

    // 4. Predictive Scheduling & Display Safety Gate
    PredictiveScheduler pred(gRtc.ewmaLatencyMs);
    const RefreshStrategy strat = PREDICTIVE_REFRESH_ENABLED ? RefreshStrategy::Predictive : RefreshStrategy::Conservative;
    const RefreshTimingPlan plan = pred.planNext(
        timeValid ? nowUtc : nowMono, cadence.screenIntervalSec, strat, gRtc.lastTempC, gRtc.hasEnv);

    if (coldBoot || actions.runDisplay || gRtc.pendingRefresh) {
        RefreshKind kind = gRtc.pendingRefresh
                               ? static_cast<RefreshKind>(gRtc.pendingRefreshKind)
                               : RefreshKind::Scheduled;
        if (protectiveCutoff) {
            kind = RefreshKind::LowBatteryWarning;
        } else if (timeValid && gRtc.lastDisplayUpdateUtcSec > 0 &&
                   (nowUtc - gRtc.lastDisplayUpdateUtcSec) >= static_cast<int64_t>(RefreshSafetyGate::kMaintenanceMaxAgeSec)) {
            kind = RefreshKind::Maintenance24h;
        }

        const RefreshSafetyInput safetyIn{
            nowMono,
            gRtc.lastRefreshStartMonoSec,
            gRtc.lastRefreshCompleteMonoSec,
            false,
            true,
            gRtc.hasEnv,
            gRtc.lastTempC,
            gRtc.hasBattery,
            gRtc.lastBatteryV,
            kind
        };
        const RefreshSafetyDecision decision = RefreshSafetyGate::evaluate(safetyIn);
        if (decision.allowed) {
            const int64_t renderUtc = timeValid ? PredictiveScheduler::chooseRenderedEpoch(nowUtc, plan) : 0;
            const DashboardViewModel vm = buildViewModel(
                gRtc, renderUtc, timeValid, lang, cadence, envCfg, networkOffline);
            DashboardRenderer::render(gCanvas, vm);

            gRtc.lastRefreshStartMonoSec = nowMono + static_cast<int64_t>(millis() / 1000UL);
            const bool useFastDisplay = shouldUseFastRefresh(renderUtc > 0 ? renderUtc : nowUtc, timeValid) &&
                                        (kind != RefreshKind::Maintenance24h);
            const Jd79668Driver::RefreshResult r = gDisplay.displayFrame(
                gCanvas.buffer(), gCanvas.bufferSize(), useFastDisplay);
            gRtc.lastRefreshCompleteMonoSec = nowMono + static_cast<int64_t>(millis() / 1000UL);
            gRtc.lastRefreshDurationMs = r.totalDurationMs;

            if (r.ok) {
                pred.recordObservation(r.totalDurationMs, gRtc.lastTempC, true);
                gRtc.ewmaLatencyMs = pred.estimatedLatencyMs(gRtc.lastTempC, gRtc.hasEnv);
                gRtc.pendingRefresh = false;
                if (timeValid) {
                    const int64_t compUtc = TimeManager::nowUtcSec();
                    gRtc.lastDisplayUpdateUtcSec = compUtc;
                    gRtc.lastTimingErrorSec = PredictiveScheduler::computeTimingErrorSec(compUtc, plan.targetDisplayUtcSec);
                    PowerManager::saveLastRefreshUtc(compUtc);
                }
            }
        } else {
            gRtc.pendingRefresh = true;
            gRtc.pendingRefreshKind = static_cast<uint8_t>(kind);
            logInfo("Display refresh blocked: %s (retry in %lus)",
                    RefreshSafetyGate::reasonToString(decision.reason),
                    static_cast<unsigned long>(decision.retryAfterSec));
        }
    }

    // 5. Plan next wake and enter deep sleep
    const int64_t nowEndMono = nowMono + static_cast<int64_t>(millis() / 1000UL);
    const int64_t nowEndUtc = TimeManager::nowUtcSec();
    const RefreshTimingPlan nextPlan = pred.planNext(
        nowEndUtc, cadence.screenIntervalSec, strat, gRtc.lastTempC, gRtc.hasEnv);
    gRtc.nextPlannedDisplayUtcSec = timeValid ? nextPlan.targetDisplayUtcSec : 0;

    WakeDeadlines nextDeadlines{};
    nextDeadlines.nextDisplayMonoSec = timeValid
                                           ? (nowEndMono + (nextPlan.wakeToRefreshUtcSec - nowEndUtc))
                                           : (nowEndMono + static_cast<int64_t>(cadence.screenIntervalSec));
    nextDeadlines.nextSensorMonoSec = (timeValid && gRtc.hasEnv && gRtc.lastMeasurementUtcSec > 0)
                                          ? (nowEndMono + (static_cast<int64_t>(cadence.sensorIntervalSec) - (nowEndUtc - gRtc.lastMeasurementUtcSec)))
                                          : (nowEndMono + static_cast<int64_t>(cadence.sensorIntervalSec));
    nextDeadlines.nextBatteryMonoSec = (timeValid && gRtc.hasBattery && gRtc.lastBatteryUtcSec > 0)
                                           ? (nowEndMono + (static_cast<int64_t>(cadence.batteryIntervalSec) - (nowEndUtc - gRtc.lastBatteryUtcSec)))
                                           : (nowEndMono + static_cast<int64_t>(cadence.batteryIntervalSec));
    nextDeadlines.nextMqttMonoSec = (timeValid && gRtc.lastMqttPublishUtcSec > 0)
                                        ? (nowEndMono + (static_cast<int64_t>(cadence.mqttIntervalSec) - (nowEndUtc - gRtc.lastMqttPublishUtcSec)))
                                        : (nowEndMono + static_cast<int64_t>(cadence.mqttIntervalSec));
    nextDeadlines.nextNtpMonoSec = (timeValid && gRtc.lastNtpSyncUtcSec > 0)
                                       ? (nowEndMono + (static_cast<int64_t>(ntpInterval) - (nowEndUtc - gRtc.lastNtpSyncUtcSec)))
                                       : (nowEndMono + static_cast<int64_t>(ntpInterval));
    nextDeadlines.nextRetryMonoSec = gRtc.nextNetRetryMonoSec;

    uint32_t sleepSec = EventScheduler::computeNextSleepSec(nowEndMono, nextDeadlines, protectiveCutoff);
    if (gRtc.pendingRefresh && sleepSec > RefreshSafetyGate::kMinStartToStartSec) {
        sleepSec = RefreshSafetyGate::kMinStartToStartSec;
    }

    const uint32_t safeSleepSec = (sleepSec < EventScheduler::kMinSleepSec) ? EventScheduler::kMinSleepSec : sleepSec;
    gRtc.monotonicEpochBaseSec = nowEndMono + static_cast<int64_t>(safeSleepSec);
    RtcState::stamp(gRtc);
    PowerManager::enterDeepSleep(safeSleepSec);
}

void loop() {
    // Unreachable under normal deep-sleep operation
    delay(1000);
}
