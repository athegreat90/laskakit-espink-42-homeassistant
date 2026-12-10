/**
 * LaskaKit ESPink-4.2 Four-Colour Bring-Up Target (HelloDisplay)
 *
 * Purpose:
 * - Verifies exact GDEM042F52 / JD79668 SPI communication and BUSY handling
 * - Renders 4 clearly labeled quadrants (BLACK, WHITE, YELLOW, RED) to verify
 *   native 2bpp colour encoding and panel refresh timing at room temperature.
 *
 * Note: Performs ONE refresh per boot and enters deep sleep to respect panel longevity.
 */

#include <Arduino.h>
#include "espink_pins.h"
#include "src/display/Canvas4C.h"
#include "src/display/Jd79668Driver.h"

namespace {
Canvas4C gCanvas;
Jd79668Driver gDisplay;
}  // namespace

void setup() {
    Serial.begin(115200);
    uint32_t waitStart = millis();
    while (!Serial && (millis() - waitStart < 2000)) {
        delay(20);
    }

    Serial.println(F("\n=== HelloDisplay: GDEM042F52 (JD79668) 4-Colour Bring-Up ==="));

    // Draw 4 quadrants: top-left=WHITE, top-right=BLACK, bottom-left=YELLOW, bottom-right=RED
    gCanvas.fillScreen(EPD_COLOR_WHITE);

    gCanvas.fillRect(0, 0, 200, 150, EPD_COLOR_WHITE);
    gCanvas.drawRect(0, 0, 200, 150, EPD_COLOR_BLACK);
    gCanvas.setTextColor(EPD_COLOR_BLACK);
    gCanvas.setTextSize(2);
    gCanvas.setCursor(16, 20);
    gCanvas.print(F("WHITE (01)"));

    gCanvas.fillRect(200, 0, 200, 150, EPD_COLOR_BLACK);
    gCanvas.setTextColor(EPD_COLOR_WHITE);
    gCanvas.setCursor(216, 20);
    gCanvas.print(F("BLACK (00)"));

    gCanvas.fillRect(0, 150, 200, 150, EPD_COLOR_YELLOW);
    gCanvas.setTextColor(EPD_COLOR_BLACK);
    gCanvas.setCursor(16, 170);
    gCanvas.print(F("YELLOW (10)"));

    gCanvas.fillRect(200, 150, 200, 150, EPD_COLOR_RED);
    gCanvas.setTextColor(EPD_COLOR_WHITE);
    gCanvas.setCursor(216, 170);
    gCanvas.print(F("RED (11)"));

    // Center badge with board & resolution info
    gCanvas.fillRect(80, 118, 240, 64, EPD_COLOR_WHITE);
    gCanvas.drawRect(80, 118, 240, 64, EPD_COLOR_BLACK);
    gCanvas.setTextColor(EPD_COLOR_BLACK);
    gCanvas.setTextSize(2);
    gCanvas.setCursor(96, 130);
    gCanvas.print(F("ESPink-4.2 JD79668"));
    gCanvas.setTextSize(1);
    gCanvas.setCursor(118, 158);
    gCanvas.print(F("GDEM042F52 400x300 4-Color"));

    Jd79668Driver::RefreshResult res = gDisplay.displayFrame(gCanvas.buffer(), gCanvas.bufferSize(), false);
    Serial.printf("Refresh result: ok=%s timedOut=%s busyMs=%lu totalMs=%lu\n",
                  res.ok ? "true" : "false",
                  res.timedOut ? "true" : "false",
                  static_cast<unsigned long>(res.busyWaitMs),
                  static_cast<unsigned long>(res.totalDurationMs));

    Serial.println(F("Entering deep sleep (press RESET to run again after >=180s rest)."));
    Serial.flush();
    esp_deep_sleep_start();
}

void loop() {
}
