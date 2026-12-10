/**
 * LaskaKit ESPink-4.2 Battery Calibration & Load-Sag Diagnostic Target
 *
 * Designed to avoid USB charger interference when measuring resting LiPo voltage:
 * 1. Flash this target, then UNPLUG USB-C so the charger does not elevate VBAT.
 * 2. Tap RESET on battery power alone.
 * 3. Firmware samples GPIO9 ADC (24-sample trimmed mean) BEFORE enabling peripherals,
 *    then renders the exact resting ADC mV and uncalibrated Vbat onto the e-paper.
 * 4. Measure true battery voltage with a multimeter, reconnect USB, and run:
 *      pwsh -File scripts/calibrate-battery.ps1
 */

#include <Arduino.h>
#include "espink_pins.h"
#include "src/battery/BatteryEstimator.h"
#include "src/battery/BatteryManager.h"
#include "src/display/Canvas4C.h"
#include "src/display/Jd79668Driver.h"

namespace {
Canvas4C gCanvas;
Jd79668Driver gDisplay;
}  // namespace

void setup() {
    Serial.begin(115200);
    uint32_t waitStart = millis();
    while (!Serial && (millis() - waitStart < 1500)) {
        delay(20);
    }

    // Measure resting ADC first, before e-paper refresh load
    const float restingMv = BatteryManager::sampleTrimmedMeanMv();
    const float rawV = BatteryEstimator::adcMillivoltsToVoltage(
        restingMv, BATTERY_DIVIDER_RATIO_DEFAULT, 1.0f, 0.0f);

    Serial.println(F("\n=== Battery Calibration Mode ==="));
    Serial.printf("CAL_RESTING: adc_mv=%.2f divider=%.6f raw_v=%.4f\n",
                  restingMv, BATTERY_DIVIDER_RATIO_DEFAULT, rawV);

    // Render resting readout onto e-paper so user can read it with USB unplugged
    gCanvas.fillScreen(EPD_COLOR_WHITE);
    gCanvas.fillRect(0, 0, 400, 36, EPD_COLOR_YELLOW);
    gCanvas.setTextColor(EPD_COLOR_BLACK);
    gCanvas.setTextSize(2);
    gCanvas.setCursor(14, 10);
    gCanvas.print(F("BATTERY CALIBRATION MODE"));

    gCanvas.setTextSize(2);
    gCanvas.setCursor(16, 58);
    gCanvas.printf("ADC GPIO%d : %.2f mV", PIN_BATTERY_ADC, restingMv);

    gCanvas.setCursor(16, 92);
    gCanvas.printf("Divider    : %.6f", BATTERY_DIVIDER_RATIO_DEFAULT);

    gCanvas.setTextSize(3);
    gCanvas.setCursor(16, 134);
    gCanvas.printf("RAW VBAT: %.3f V", rawV);

    gCanvas.setTextSize(1);
    gCanvas.setTextColor(EPD_COLOR_RED);
    gCanvas.setCursor(16, 186);
    gCanvas.print(F("NOTE: Unplug USB-C before pressing RESET for true resting voltage."));
    gCanvas.setTextColor(EPD_COLOR_BLACK);
    gCanvas.setCursor(16, 206);
    gCanvas.print(F("Measure cell with multimeter, then run:"));
    gCanvas.setCursor(16, 224);
    gCanvas.print(F("  pwsh -File scripts/calibrate-battery.ps1"));

    const Jd79668Driver::RefreshResult res = gDisplay.displayFrame(gCanvas.buffer(), gCanvas.bufferSize(), false);

    // Measure recovery after refresh load
    delay(250);
    const float recoveryMv = BatteryManager::sampleTrimmedMeanMv();
    const float recoveryV = BatteryEstimator::adcMillivoltsToVoltage(
        recoveryMv, BATTERY_DIVIDER_RATIO_DEFAULT, 1.0f, 0.0f);

    Serial.printf("CAL_POST_REFRESH: ok=%s adc_mv=%.2f recovery_v=%.4f delta_mv=%.2f\n",
                  res.ok ? "true" : "false", recoveryMv, recoveryV, restingMv - recoveryMv);
    Serial.println(F("Entering deep sleep. Re-run after >=180s rest if taking another point."));
    Serial.flush();
    esp_deep_sleep_start();
}

void loop() {
}
