#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/OperatingProfiles.h"
#include "core/RtcState.h"
#include "display/DashboardLayout.h"
#include "power/EventScheduler.h"
#include "power/RefreshSafetyGate.h"
#include "sensors/EnvEvaluator.h"
#include "battery/BatteryEstimator.h"
#include "network/BackoffPolicy.h"
#include "mqtt/CommandQueue.h"
#include "mqtt/MqttPayloadBuilder.h"
#include "mqtt/HaDiscovery.h"
#include "time/CalendarFormatter.h"
#include "time/PredictiveScheduler.h"

static constexpr const char* kMadridTz = "CET-1CEST,M3.5.0,M10.5.0/3";

static void testClockAndCalendar() {
    // 12h AM/PM, midnight, noon, no leading zero, 2-digit minute
    const int64_t midnightUtc = CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 0, 0, 0);
    CivilDateTime dtMid = CalendarFormatter::utcEpochToCivil(midnightUtc);
    char mBuf[16], aBuf[8];
    CalendarFormatter::formatClockTime(dtMid, true, mBuf, sizeof(mBuf), aBuf, sizeof(aBuf));
    assert(std::string(mBuf) == "12:00" && std::string(aBuf) == "AM");

    const int64_t noonUtc = CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 12, 0, 0);
    CivilDateTime dtNoon = CalendarFormatter::utcEpochToCivil(noonUtc);
    CalendarFormatter::formatClockTime(dtNoon, true, mBuf, sizeof(mBuf), aBuf, sizeof(aBuf));
    assert(std::string(mBuf) == "12:00" && std::string(aBuf) == "PM");

    // 11:59 AM -> 12:00 PM & 11:59 PM -> 12:00 AM transitions
    CivilDateTime dt1159am = CalendarFormatter::utcEpochToCivil(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 11, 59, 0));
    CalendarFormatter::formatClockTime(dt1159am, true, mBuf, sizeof(mBuf), aBuf, sizeof(aBuf));
    assert(std::string(mBuf) == "11:59" && std::string(aBuf) == "AM");

    CivilDateTime dt0905 = CalendarFormatter::utcEpochToCivil(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 9, 5, 0));
    CalendarFormatter::formatClockTime(dt0905, true, mBuf, sizeof(mBuf), aBuf, sizeof(aBuf));
    assert(std::string(mBuf) == "9:05" && std::string(aBuf) == "AM");

    // 24h optional format
    CalendarFormatter::formatClockTime(dt0905, false, mBuf, sizeof(mBuf), aBuf, sizeof(aBuf));
    assert(std::string(mBuf) == "09:05" && std::string(aBuf).empty());

    // Year rollover: 2026-12-31 23:30 UTC -> 2027-01-01 00:30 CET
    const int64_t nyeUtc = CalendarFormatter::civilToUtcEpoch(2026, 12, 31, 23, 30, 0);
    FormattedClockDate nyeLocal = CalendarFormatter::formatDashboardDateTime(
        nyeUtc, kMadridTz, true, DisplayLanguage::English, true);
    assert(nyeLocal.valid);
    assert(std::string(nyeLocal.fullDate) == "1 JANUARY 2027");
    assert(std::string(nyeLocal.weekday) == "FRIDAY");
    assert(std::string(nyeLocal.clockMain) == "12:30" && std::string(nyeLocal.clockAmPm) == "AM");

    // Leap years & Feb 29
    assert(CalendarFormatter::isLeapYear(2024));
    assert(!CalendarFormatter::isLeapYear(2026));
    assert(CalendarFormatter::isLeapYear(2028));
    assert(!CalendarFormatter::isLeapYear(2100));
    assert(CalendarFormatter::isLeapYear(2000));
    assert(CalendarFormatter::daysInMonth(2028, 2) == 29);
    assert(CalendarFormatter::daysInMonth(2026, 2) == 28);

    const int64_t feb29Utc = CalendarFormatter::civilToUtcEpoch(2028, 2, 29, 12, 0, 0);
    FormattedClockDate feb29 = CalendarFormatter::formatDashboardDateTime(
        feb29Utc, kMadridTz, true, DisplayLanguage::Spanish, true);
    assert(std::string(feb29.fullDate) == "29 FEBRERO 2028");
    assert(std::string(feb29.weekday) == "MARTES");

    // DST spring forward 2026-03-29 (last Sunday of March): 00:59 UTC = 01:59 CET; 01:00 UTC = 03:00 CEST
    CivilDateTime beforeSpring = CalendarFormatter::utcToLocal(
        CalendarFormatter::civilToUtcEpoch(2026, 3, 29, 0, 59, 0), kMadridTz);
    assert(!beforeSpring.isDst && beforeSpring.hour == 1 && beforeSpring.minute == 59);
    CivilDateTime atSpring = CalendarFormatter::utcToLocal(
        CalendarFormatter::civilToUtcEpoch(2026, 3, 29, 1, 0, 0), kMadridTz);
    assert(atSpring.isDst && atSpring.hour == 3 && atSpring.minute == 0);

    // DST fall back 2026-10-25 (last Sunday of October): 00:59 UTC = 02:59 CEST; 01:00 UTC = 02:00 CET
    CivilDateTime beforeFall = CalendarFormatter::utcToLocal(
        CalendarFormatter::civilToUtcEpoch(2026, 10, 25, 0, 59, 0), kMadridTz);
    assert(beforeFall.isDst && beforeFall.hour == 2 && beforeFall.minute == 59);
    CivilDateTime atFall = CalendarFormatter::utcToLocal(
        CalendarFormatter::civilToUtcEpoch(2026, 10, 25, 1, 0, 0), kMadridTz);
    assert(!atFall.isDst && atFall.hour == 2 && atFall.minute == 0);

    // Unsynchronized invalid time
    FormattedClockDate unsync = CalendarFormatter::formatDashboardDateTime(0, kMadridTz, true, DisplayLanguage::English, false);
    assert(!unsync.valid && std::string(unsync.clockMain) == "--:--");

    // Local-hour fast-refresh window [06:00, 22:00) across CET (UTC+1), CEST (UTC+2), wrap-around, and invalid time
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 4, 59, 59), kMadridTz, true, 6, 22));
    assert(CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 5, 0, 0), kMadridTz, true, 6, 22));
    assert(CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 20, 59, 59), kMadridTz, true, 6, 22));
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 21, 0, 0), kMadridTz, true, 6, 22));
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 23, 0, 0), kMadridTz, true, 6, 22));

    // Summer CEST (UTC+2): 03:59 UTC = 05:59 local, 04:00 UTC = 06:00 local, 20:00 UTC = 22:00 local
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 7, 15, 3, 59, 0), kMadridTz, true, 6, 22));
    assert(CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 7, 15, 4, 0, 0), kMadridTz, true, 6, 22));
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 7, 15, 20, 0, 0), kMadridTz, true, 6, 22));

    // Invalid time, wrap-around, all-day, and out-of-range hour
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 12, 0, 0), kMadridTz, false, 6, 22));
    assert(CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 21, 30, 0), kMadridTz, true, 22, 6));
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 12, 0, 0), kMadridTz, true, 22, 6));
    assert(CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 12, 0, 0), kMadridTz, true, 6, 6));
    assert(!CalendarFormatter::isWithinLocalHourWindow(CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 12, 0, 0), kMadridTz, true, 6, 24));
}

static void testPredictiveAndSafetyGate() {
    PredictiveScheduler sched(20000);
    // Target boundary for 10:15:00 with 20s latency should start at 10:14:40
    const int64_t t101400 = CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 10, 14, 0);
    RefreshTimingPlan plan = sched.planNext(t101400, 300, RefreshStrategy::Predictive, 22.0f, true);
    assert(plan.targetDisplayUtcSec == t101400 + 60);
    assert(plan.wakeToRefreshUtcSec == plan.targetDisplayUtcSec - 20);

    // Conservative strategy starts right on boundary
    RefreshTimingPlan cons = sched.planNext(t101400, 300, RefreshStrategy::Conservative, 22.0f, true);
    assert(cons.wakeToRefreshUtcSec == cons.targetDisplayUtcSec);

    // Missed deadline advances cleanly without catch-up burst
    const int64_t t101455 = t101400 + 55;
    RefreshTimingPlan missed = sched.planNext(t101455, 300, RefreshStrategy::Predictive, 22.0f, true);
    assert(missed.targetDisplayUtcSec > t101455 + 60);

    // Variable latency EWMA + cold temperature compensation + timeout rejection
    sched.recordObservation(12000, 22.0f, true);
    sched.recordObservation(99999, 22.0f, false);  // Timed out -> ignored
    assert(sched.estimatedLatencyMs(22.0f, true) == 12000);
    assert(sched.estimatedLatencyMs(8.0f, true) > 12000);  // Cold compensation

    // Safety gate cooldown, temperature, voltage, concurrency, coalescing
    RefreshSafetyInput okIn{1000, 600, 620, false, true, true, 22.0f, true, 3.85f, RefreshKind::Scheduled};
    assert(RefreshSafetyGate::evaluate(okIn).allowed);

    RefreshSafetyInput restBlocked = okIn;
    restBlocked.nowMonotonicSec = 790;  // 170s after completion (< 180s)
    auto decRest = RefreshSafetyGate::evaluate(restBlocked);
    assert(!decRest.allowed && decRest.reason == RefreshBlockReason::CooldownRestAfterCompletion);

    RefreshSafetyInput startBlocked = okIn;
    startBlocked.nowMonotonicSec = 850;  // 230s after completion (>=180s), 250s after start (<300s)
    auto decStart = RefreshSafetyGate::evaluate(startBlocked);
    assert(!decStart.allowed && decStart.reason == RefreshBlockReason::CooldownStartToStart);

    RefreshSafetyInput coldBlocked = okIn;
    coldBlocked.temperatureC = -1.5f;
    assert(RefreshSafetyGate::evaluate(coldBlocked).reason == RefreshBlockReason::TemperatureOutOfRange);

    RefreshSafetyInput lowBatBlocked = okIn;
    lowBatBlocked.batteryVoltageV = 3.40f;
    assert(RefreshSafetyGate::evaluate(lowBatBlocked).reason == RefreshBlockReason::BatteryTooLow);

    RefreshSafetyInput activeBlocked = okIn;
    activeBlocked.refreshInProgress = true;
    assert(RefreshSafetyGate::evaluate(activeBlocked).reason == RefreshBlockReason::RefreshAlreadyActive);

    RefreshSafetyGate gate;
    gate.enqueueRequest(RefreshKind::ManualButton);
    gate.enqueueRequest(RefreshKind::LowBatteryWarning);
    assert(gate.hasPending() && gate.pendingKind() == RefreshKind::LowBatteryWarning);

    // Operating profile blocks realtime_experimental
    assert(OperatingProfiles::parseOrDefault("realtime_experimental") == PowerProfile::ClockPriority);
    assert(!OperatingProfiles::isAllowed(PowerProfile::RealtimeExperimental));
}

static void testBatteryAndSensors() {
    // ADC conversion, divider, gain, offset
    const float rawV = BatteryEstimator::adcMillivoltsToVoltage(2200.0f, 1.769388f, 1.0f, 0.0f);
    assert(std::fabs(rawV - 3.89265f) < 0.01f);

    const float calV = BatteryEstimator::adcMillivoltsToVoltage(2200.0f, 1.769388f, 1.015f, -0.02f);
    assert(std::fabs(calV - (rawV * 1.015f - 0.02f)) < 0.001f);

    // SoC LUT interpolation & clamping
    assert(BatteryEstimator::estimateSocPercent(4.25f) == 100);
    assert(BatteryEstimator::estimateSocPercent(3.20f) == 0);
    const uint8_t midSoc = BatteryEstimator::estimateSocPercent(3.80f);
    assert(midSoc == 50);

    // Hysteresis & protective cutoff
    assert(BatteryEstimator::classifyLevel(3.59f, 15, true, BatteryLevelState::Normal) == BatteryLevelState::Low);
    assert(BatteryEstimator::classifyLevel(3.61f, 21, true, BatteryLevelState::Low) == BatteryLevelState::Low);  // Hysteresis holds
    assert(BatteryEstimator::classifyLevel(3.68f, 25, true, BatteryLevelState::Low) == BatteryLevelState::Normal);
    assert(BatteryEstimator::classifyLevel(3.34f, 2, true, BatteryLevelState::VeryLow) == BatteryLevelState::ProtectiveCutoff);

    // Env thresholds, hysteresis, significant change & colour selection
    EnvThresholds cfg;
    assert(EnvEvaluator::classifyTemperature(22.4f, true, EnvBand::Comfortable, cfg) == EnvBand::Comfortable);
    assert(EnvEvaluator::classifyTemperature(31.0f, true, EnvBand::Comfortable, cfg) == EnvBand::CriticalHigh);
    assert(EnvEvaluator::classifyTemperature(29.8f, true, EnvBand::CriticalHigh, cfg) == EnvBand::CriticalHigh);  // Hysteresis 0.5C
    assert(EnvEvaluator::classifyHumidity(68.0f, true, EnvBand::Comfortable, cfg) == EnvBand::CriticalHigh);
    assert(EnvEvaluator::bandToAlertLevel(EnvBand::CriticalHigh) == AlertLevel::Critical);
    assert(EnvEvaluator::bandToAlertLevel(EnvBand::ModerateHigh) == AlertLevel::Warning);
    assert(EnvEvaluator::isSignificantChange(22.0f, 22.6f, 50.0f, 50.5f, true, true, cfg));
    assert(!EnvEvaluator::isSignificantChange(22.0f, 22.2f, 50.0f, 51.0f, true, true, cfg));
}

static void testLayoutAndMqttAndRtc() {
    // Layout bounds & UTF-8 -> Latin-1 Spanish accents + degree symbol
    assert(DashboardLayout::fitsWithinBox(260, 20, DashboardLayout::kWeekday));
    assert(!DashboardLayout::fitsWithinBox(280, 20, DashboardLayout::kWeekday));
    char latin[32];
    DashboardLayout::utf8ToLatin1("MIÉRCOLES 22.4°C", latin, sizeof(latin));
    assert(static_cast<uint8_t>(latin[2]) == 0xC9);   // É
    assert(static_cast<uint8_t>(latin[14]) == 0xB0);  // °

    DashboardViewModel vm{};
    vm.timeValid = true;
    vm.humLevel = AlertLevel::Critical;
    assert(DashboardLayout::hasAnyCritical(vm));

    // MQTT payloads (including null on invalid env)
    char jsonBuf[512];
    TelemetryStatePayload tp{false, 0, 0, true, 3.92f, 76, true, false, -52, "clock_priority", "12h",
                             CalendarFormatter::civilToUtcEpoch(2026, 12, 10, 9, 15, 0), 0, 0, 0};
    MqttPayloadBuilder::buildStateJson(tp, jsonBuf, sizeof(jsonBuf));
    std::string sj(jsonBuf);
    assert(sj.find("\"temperature\":null") != std::string::npos);
    assert(sj.find("\"battery_percentage\":76") != std::string::npos);
    assert(sj.find("\"timestamp\":\"2026-12-10T09:15:00Z\"") != std::string::npos);

    // HA Discovery
    HaDiscoveryConfig dcfg{"homeassistant", "homelab/espink42", "espink42_a1b2c3", "ESPink-4.2", "0.1.0", false};
    HaDiscoveryEntity entities[HaDiscovery::kMaxEntities];
    size_t countNoAut = HaDiscovery::buildEntities(dcfg, entities, HaDiscovery::kMaxEntities);
    assert(countNoAut == 23);
    dcfg.includeAutonomyEntity = true;
    size_t countWithAut = HaDiscovery::buildEntities(dcfg, entities, HaDiscovery::kMaxEntities);
    assert(countWithAut == 24);

    // Command TTL expiration & deduplication
    CommandQueue cq;
    const int64_t now = 1796894100LL;
    auto expired = cq.accept("refresh", "{\"id\":\"c1\",\"ts\":1796890000,\"ttl_s\":900}", now, true);
    assert(!expired.valid && expired.expired);

    auto fresh = cq.accept("refresh", "{\"id\":\"c2\",\"ts\":1796894000,\"ttl_s\":900}", now, true);
    assert(fresh.valid && fresh.type == CommandType::RefreshDisplay);

    auto dup = cq.accept("refresh", "{\"id\":\"c2\",\"ts\":1796894000,\"ttl_s\":900}", now, true);
    assert(!dup.valid && dup.duplicate);

    // Backoff & EventScheduler coalescing
    assert(BackoffPolicy::nextDelaySec(1, 900) == 900);
    assert(BackoffPolicy::nextDelaySec(2, 900) == 1800);
    assert(BackoffPolicy::nextDelaySec(5, 900) == 3600);

    WakeDeadlines wd{1010, 1005, 1300, 1900, 21600, 0, false, false};
    WakeActions wa = EventScheduler::evaluateWake(1000, wd, true, false);
    assert(wa.runDisplay && wa.runSensor && wa.runBattery && !wa.runMqtt);

    // RTC CRC32 validation
    RtcStateData rtc{};
    RtcState::resetToDefaults(rtc, PowerProfile::ClockPriority, true);
    assert(RtcState::validate(rtc));
    rtc.bootCount += 1;
    assert(!RtcState::validate(rtc));  // Corrupted without re-stamp
    RtcState::stamp(rtc);
    assert(RtcState::validate(rtc));

    // Updating monotonicEpochBaseSec after stamp invalidates CRC; updating before stamp keeps it valid
    rtc.monotonicEpochBaseSec += 300;
    assert(!RtcState::validate(rtc));
    RtcState::stamp(rtc);
    assert(RtcState::validate(rtc));
}

int main() {
    testClockAndCalendar();
    testPredictiveAndSafetyGate();
    testBatteryAndSensors();
    testLayoutAndMqttAndRtc();
    std::printf("All C++17 host unit tests PASSED.\n");
    return 0;
}
