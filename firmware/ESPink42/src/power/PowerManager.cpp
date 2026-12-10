#include "PowerManager.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/gpio.h>
#include "../../espink_pins.h"

namespace {
constexpr const char* kNvsNamespace = "espink42";
}  // namespace

void PowerManager::isolatePeripheralsBeforeSleep() {
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);

    // Ensure SPI & I2C lines cannot back-power peripherals when GPIO47 turns OFF
    pinMode(PIN_EPD_MOSI, OUTPUT);
    digitalWrite(PIN_EPD_MOSI, LOW);
    pinMode(PIN_EPD_SCK, OUTPUT);
    digitalWrite(PIN_EPD_SCK, LOW);
    pinMode(PIN_EPD_CS, OUTPUT);
    digitalWrite(PIN_EPD_CS, LOW);
    pinMode(PIN_EPD_DC, OUTPUT);
    digitalWrite(PIN_EPD_DC, LOW);
    pinMode(PIN_EPD_RST, OUTPUT);
    digitalWrite(PIN_EPD_RST, LOW);
    pinMode(PIN_EPD_BUSY, INPUT);

    pinMode(PIN_I2C_SDA, INPUT);
    pinMode(PIN_I2C_SCL, INPUT);

    pinMode(PIN_PERIPHERAL_POWER, OUTPUT);
    digitalWrite(PIN_PERIPHERAL_POWER, PERIPHERAL_POWER_ACTIVE_HIGH ? LOW : HIGH);

    // Hold peripheral power pin OFF across deep sleep
    gpio_hold_en(static_cast<gpio_num_t>(PIN_PERIPHERAL_POWER));
    gpio_deep_sleep_hold_en();
}

void PowerManager::enterDeepSleep(uint32_t sleepSeconds, int64_t& monotonicBaseSec) {
    const uint32_t safeSleepSec = (sleepSeconds < 5U) ? 5U : sleepSeconds;
    monotonicBaseSec += static_cast<int64_t>(safeSleepSec) + static_cast<int64_t>(millis() / 1000UL);

    isolatePeripheralsBeforeSleep();

    if (PIN_EXT_WAKE_BUTTON >= 0 && PIN_EXT_WAKE_BUTTON <= 21) {
        esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(PIN_EXT_WAKE_BUTTON), 0);
    }

    const uint64_t sleepUs = static_cast<uint64_t>(safeSleepSec) * 1000000ULL;
    esp_sleep_enable_timer_wakeup(sleepUs);

    Serial.flush();
    esp_deep_sleep_start();
}

PersistentSettings PowerManager::loadNvsSettings(PowerProfile defaultProfile, bool default12h) {
    PersistentSettings s{OperatingProfiles::sanitize(defaultProfile), default12h, 0, false};
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, true)) {
        return s;
    }
    const uint8_t profVal = prefs.getUChar("profile", static_cast<uint8_t>(s.profile));
    s.profile = OperatingProfiles::sanitize(static_cast<PowerProfile>(profVal));
    s.clockFormat12h = prefs.getBool("clk12h", default12h);
    s.lastRefreshUtcSec = prefs.getLong64("last_ref", 0);
    s.valid = true;
    prefs.end();
    return s;
}

void PowerManager::saveNvsPreferencesIfChanged(PowerProfile profile, bool clockFormat12h, const PersistentSettings& prev) {
    const PowerProfile sanitized = OperatingProfiles::sanitize(profile);
    if (prev.valid && prev.profile == sanitized && prev.clockFormat12h == clockFormat12h) {
        return;  // Avoid unnecessary flash writes
    }
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) {
        return;
    }
    prefs.putUChar("profile", static_cast<uint8_t>(sanitized));
    prefs.putBool("clk12h", clockFormat12h);
    prefs.end();
}

void PowerManager::saveLastRefreshUtc(int64_t utcSec) {
    if (utcSec <= 0) return;
    Preferences prefs;
    if (!prefs.begin(kNvsNamespace, false)) {
        return;
    }
    prefs.putLong64("last_ref", utcSec);
    prefs.end();
}
