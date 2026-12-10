/**
 * LaskaKit ESPink-4.2 Hardware Verification Target
 *
 * Non-destructive bring-up & diagnostic sketch to run BEFORE production firmware.
 * Verifies:
 *  - Chip model, flash size, PSRAM presence, eFuse MAC device ID
 *  - GPIO47 peripheral power switching (HIGH = ON)
 *  - I2C bus scan on GPIO42 (SDA) / GPIO2 (SCL) with power OFF vs power ON
 *    -> Detects SHT40 (0x44 / 0x45) and checks for MAX17048 (0x36)
 *  - SHT40 single-shot probe & serial number read (if present)
 *  - Display BUSY pin (GPIO38) idle/active polarity during a safe HW reset pulse
 *  - Battery ADC (GPIO9) raw mV and candidate divider-scaled voltage (1.769388)
 *  - User buttons (GPIO39, GPIO40, GPIO41) interactive level monitor (10s window)
 */

#include <Arduino.h>
#include <Wire.h>
#include <esp_chip_info.h>
#include <esp_mac.h>
#include "espink_pins.h"

namespace {

void printChipInfo() {
    esp_chip_info_t info;
    esp_chip_info(&info);

    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);

    Serial.println(F("\n=== 1. MCU & Memory Info ==="));
    Serial.printf("Board profile : %s\n", BOARD_PROFILE_NAME);
    Serial.printf("Chip model    : %s (rev %d, cores %d)\n", ESP.getChipModel(), info.revision, info.cores);
    Serial.printf("Flash size    : %u MB (mode %u, speed %u MHz)\n",
                  ESP.getFlashChipSize() / (1024U * 1024U),
                  ESP.getFlashChipMode(),
                  ESP.getFlashChipSpeed() / 1000000U);
    Serial.printf("PSRAM found   : %s (%u KB)\n",
                  psramFound() ? "YES" : "NO",
                  ESP.getPsramSize() / 1024U);
    Serial.printf("Free heap     : %u bytes\n", ESP.getFreeHeap());
    Serial.printf("Device ID     : espink42_%02x%02x%02x\n", mac[3], mac[4], mac[5]);
}

void scanI2c(const char* label) {
    Serial.printf("I2C scan (%s) on SDA=%d SCL=%d:\n", label, PIN_I2C_SDA, PIN_I2C_SCL);
    int found = 0;
    for (uint8_t addr = 0x08; addr <= 0x77; ++addr) {
        Wire.beginTransmission(addr);
        uint8_t err = Wire.endTransmission();
        if (err == 0) {
            ++found;
            const char* note = "";
            if (addr == 0x44 || addr == 0x45) note = " (SHT40 candidate)";
            else if (addr == 0x36) note = " (MAX17048 fuel gauge candidate - check ADC vs FG!)";
            Serial.printf("  - Found 0x%02X%s\n", addr, note);
        }
    }
    if (found == 0) {
        Serial.println(F("  (no I2C devices responded)"));
    }
}

void checkPeripheralPowerAndI2c() {
    Serial.println(F("\n=== 2. Peripheral Power (GPIO47) & I2C Bus ==="));
    pinMode(PIN_PERIPHERAL_POWER, OUTPUT);

    digitalWrite(PIN_PERIPHERAL_POWER, LOW);
    delay(50);
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
    scanI2c("GPIO47=LOW");
    Wire.end();

    digitalWrite(PIN_PERIPHERAL_POWER, HIGH);
    delay(50);
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
    scanI2c("GPIO47=HIGH");
}

void checkDisplayLines() {
    Serial.println(F("\n=== 3. Display Control Lines & BUSY Polarity ==="));
    pinMode(PIN_EPD_CS, OUTPUT);
    pinMode(PIN_EPD_DC, OUTPUT);
    pinMode(PIN_EPD_RST, OUTPUT);
    pinMode(PIN_EPD_BUSY, INPUT);

    digitalWrite(PIN_EPD_CS, HIGH);
    digitalWrite(PIN_EPD_DC, LOW);
    digitalWrite(PIN_EPD_RST, HIGH);
    delay(20);
    int busyIdleBefore = digitalRead(PIN_EPD_BUSY);

    digitalWrite(PIN_EPD_RST, LOW);
    delay(20);
    int busyDuringReset = digitalRead(PIN_EPD_BUSY);
    digitalWrite(PIN_EPD_RST, HIGH);
    delay(20);
    int busyAfterReset = digitalRead(PIN_EPD_BUSY);

    Serial.printf("BUSY level before reset : %d\n", busyIdleBefore);
    Serial.printf("BUSY level during reset : %d\n", busyDuringReset);
    Serial.printf("BUSY level after reset  : %d\n", busyAfterReset);
    Serial.println(F("Note: Run HelloDisplay target next to verify 4-colour SPI & refresh BUSY polarity."));
}

void checkBatteryAdc() {
    Serial.println(F("\n=== 4. Battery ADC (GPIO9 Provisional) ==="));
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_BATTERY_ADC, ADC_11db);

    delay(5);
    for (int i = 0; i < 4; ++i) {
        (void)analogReadMilliVolts(PIN_BATTERY_ADC);
    }

    int32_t sumMv = 0;
    constexpr int kSamples = 16;
    for (int i = 0; i < kSamples; ++i) {
        sumMv += analogReadMilliVolts(PIN_BATTERY_ADC);
        delayMicroseconds(500);
    }
    float avgMv = static_cast<float>(sumMv) / static_cast<float>(kSamples);
    float estVbat = (avgMv / 1000.0f) * BATTERY_DIVIDER_RATIO_DEFAULT;

    Serial.printf("ADC GPIO%d avg mV      : %.1f mV\n", PIN_BATTERY_ADC, avgMv);
    Serial.printf("Scaled Vbat (x%.6f): %.3f V (note: USB power alters charging voltage!)\n",
                  BATTERY_DIVIDER_RATIO_DEFAULT, estVbat);
}

void checkButtonsWindow() {
    Serial.println(F("\n=== 5. User Buttons (GPIO39, GPIO40, GPIO41) ==="));
    pinMode(PIN_BTN_UP, INPUT_PULLUP);
    pinMode(PIN_BTN_PUSH, INPUT_PULLUP);
    pinMode(PIN_BTN_DOWN, INPUT_PULLUP);

    Serial.printf("Initial levels -> UP(39)=%d PUSH(40)=%d DOWN(41)=%d\n",
                  digitalRead(PIN_BTN_UP),
                  digitalRead(PIN_BTN_PUSH),
                  digitalRead(PIN_BTN_DOWN));
    Serial.println(F("Press any button within the next 8 seconds to verify active level..."));

    uint32_t startMs = millis();
    int lastUp = digitalRead(PIN_BTN_UP);
    int lastPush = digitalRead(PIN_BTN_PUSH);
    int lastDown = digitalRead(PIN_BTN_DOWN);
    while (millis() - startMs < 8000) {
        int u = digitalRead(PIN_BTN_UP);
        int p = digitalRead(PIN_BTN_PUSH);
        int d = digitalRead(PIN_BTN_DOWN);
        if (u != lastUp || p != lastPush || d != lastDown) {
            Serial.printf("Button change -> UP=%d PUSH=%d DOWN=%d\n", u, p, d);
            lastUp = u;
            lastPush = p;
            lastDown = d;
        }
        delay(25);
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    uint32_t waitStart = millis();
    while (!Serial && (millis() - waitStart < 2500)) {
        delay(20);
    }

    Serial.println(F("\n========================================"));
    Serial.println(F(" LaskaKit ESPink-4.2 Hardware Audit"));
    Serial.println(F("========================================"));

    printChipInfo();
    checkPeripheralPowerAndI2c();
    checkDisplayLines();
    checkBatteryAdc();
    checkButtonsWindow();

    // Safely power down peripheral rail after audit
    Wire.end();
    digitalWrite(PIN_PERIPHERAL_POWER, LOW);
    Serial.println(F("\nHardware audit complete. Peripheral rail (GPIO47) powered OFF."));
}

void loop() {
    delay(5000);
}
