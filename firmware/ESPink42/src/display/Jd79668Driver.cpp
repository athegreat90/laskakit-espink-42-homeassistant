#include "Jd79668Driver.h"
#include <Arduino.h>
#include <SPI.h>
#include <esp_task_wdt.h>
#include "../../espink_pins.h"

namespace {
SPISettings kEpdSpiSettings(4000000, MSBFIRST, SPI_MODE0);
}  // namespace

bool Jd79668Driver::beginBusAndPower() {
    pinMode(PIN_PERIPHERAL_POWER, OUTPUT);
    digitalWrite(PIN_PERIPHERAL_POWER, PERIPHERAL_POWER_ACTIVE_HIGH ? HIGH : LOW);
    delay(20);  // Allow display power rail and decoupling capacitors to stabilize

    pinMode(PIN_EPD_CS, OUTPUT);
    digitalWrite(PIN_EPD_CS, HIGH);
    pinMode(PIN_EPD_DC, OUTPUT);
    digitalWrite(PIN_EPD_DC, HIGH);
    pinMode(PIN_EPD_RST, OUTPUT);
    digitalWrite(PIN_EPD_RST, HIGH);
    pinMode(PIN_EPD_BUSY, INPUT);

    SPI.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);
    return true;
}

void Jd79668Driver::endBusAndPower() {
    SPI.end();

    // Drive display signal lines LOW before removing high-side power to prevent
    // ESD-diode back-powering into the JD79668 during deep sleep.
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

    delay(5);
    digitalWrite(PIN_PERIPHERAL_POWER, PERIPHERAL_POWER_ACTIVE_HIGH ? LOW : HIGH);
}

void Jd79668Driver::hardwareReset() {
    digitalWrite(PIN_EPD_RST, HIGH);
    delay(20);
    digitalWrite(PIN_EPD_RST, LOW);
    delay(20);
    digitalWrite(PIN_EPD_RST, HIGH);
    delay(20);
}

void Jd79668Driver::writeCmd(uint8_t cmd) {
    SPI.beginTransaction(kEpdSpiSettings);
    digitalWrite(PIN_EPD_DC, LOW);
    digitalWrite(PIN_EPD_CS, LOW);
    SPI.transfer(cmd);
    digitalWrite(PIN_EPD_CS, HIGH);
    SPI.endTransaction();
}

void Jd79668Driver::writeData(uint8_t data) {
    SPI.beginTransaction(kEpdSpiSettings);
    digitalWrite(PIN_EPD_DC, HIGH);
    digitalWrite(PIN_EPD_CS, LOW);
    SPI.transfer(data);
    digitalWrite(PIN_EPD_CS, HIGH);
    SPI.endTransaction();
}

void Jd79668Driver::writeDataBulk(const uint8_t* data, size_t len) {
    SPI.beginTransaction(kEpdSpiSettings);
    digitalWrite(PIN_EPD_DC, HIGH);
    digitalWrite(PIN_EPD_CS, LOW);
    // Stream in 1 KB chunks to keep SPI transfer crisp without large stack buffers
    constexpr size_t kChunk = 1024;
    for (size_t offset = 0; offset < len; offset += kChunk) {
        size_t n = (len - offset < kChunk) ? (len - offset) : kChunk;
        SPI.transferBytes(data + offset, nullptr, n);
    }
    digitalWrite(PIN_EPD_CS, HIGH);
    SPI.endTransaction();
}

bool Jd79668Driver::waitBusyIdle(uint32_t timeoutMs, uint32_t* elapsedOut) {
    const uint32_t startMs = millis();
    while (digitalRead(PIN_EPD_BUSY) == kBusyActiveLevel) {
        const uint32_t elapsed = millis() - startMs;
        if (elapsed >= timeoutMs) {
            if (elapsedOut) *elapsedOut = elapsed;
            return false;
        }
        if (esp_task_wdt_status(nullptr) == ESP_OK) {
            esp_task_wdt_reset();
        }
        delay(20);
    }
    if (elapsedOut) *elapsedOut = millis() - startMs;
    return true;
}

void Jd79668Driver::initPanel(bool fastMode) {
    hardwareReset();
    (void)waitBusyIdle(kPowerTransitionTimeoutMs);

    // Good Display GDEM042F52 / JD79668AA standard initialization sequence
    writeCmd(0x4D);
    writeData(0x78);

    writeCmd(0x00);  // PSR: Panel Setting
    writeData(0x0F);
    writeData(0x29);

    writeCmd(0x01);  // PWR: Power Setting
    writeData(0x07);
    writeData(0x00);

    writeCmd(0x03);  // POFS: Power Off Sequence Setting
    writeData(0x10);
    writeData(0x54);
    writeData(0x44);

    writeCmd(0x06);  // BTST: Booster Soft Start
    writeData(0x05);
    writeData(0x00);
    writeData(0x3F);
    writeData(0x0A);
    writeData(0x25);
    writeData(0x12);
    writeData(0x1A);

    writeCmd(0x50);  // CDI: VCOM and Data Interval Setting
    writeData(0x37);

    writeCmd(0x60);  // TCON: TCON Setting
    writeData(0x02);
    writeData(0x02);

    writeCmd(0x61);  // TRES: Resolution Setting (400 x 300 -> 0x0190 x 0x012C)
    writeData(0x01);
    writeData(0x90);
    writeData(0x01);
    writeData(0x2C);

    writeCmd(0xE7);
    writeData(0x1C);

    writeCmd(0xE3);  // PWS: Power Saving
    writeData(0x22);

    writeCmd(0xB4);
    writeData(0xD0);

    writeCmd(0xB5);
    writeData(0x03);

    writeCmd(0xE9);
    writeData(0x01);

    writeCmd(0x30);  // PLL Control
    writeData(0x08);

    if (fastMode) {
        // Fast mode is gated by FAST_REFRESH_ENABLED and RefreshSafetyGate.
        // Only engage fast temperature LUT override after physical GDEM042F52 validation.
        writeCmd(0xE0);
        writeData(0x02);
        writeCmd(0xE5);
        writeData(0x5A);
    }

    writeCmd(0x04);  // PON: Power On
    (void)waitBusyIdle(kPowerTransitionTimeoutMs);
}

bool Jd79668Driver::powerOffAndSleep() {
    writeCmd(0x02);  // POF: Power Off
    writeData(0x00);
    const bool pofOk = waitBusyIdle(kPowerTransitionTimeoutMs);

    writeCmd(0x07);  // DSLP: Deep Sleep
    writeData(0xA5);
    delay(5);
    return pofOk;
}

Jd79668Driver::RefreshResult Jd79668Driver::displayFrame(const uint8_t* buffer2bpp, size_t len, bool fastModeAllowed) {
    RefreshResult result{false, false, 0, 0, fastModeAllowed};
    if (buffer2bpp == nullptr || len != kFrameBytes) {
        return result;
    }

    const uint32_t startMs = millis();
    beginBusAndPower();

    initPanel(fastModeAllowed);

    // DTM: Data Start Transmission (400x300 @ 2bpp = 30,000 bytes)
    writeCmd(0x10);
    writeDataBulk(buffer2bpp, len);

    // DRF: Display Refresh
    writeCmd(0x12);
    writeData(0x00);

    const uint32_t timeoutMs = fastModeAllowed ? kFastBusyTimeoutMs : kStandardBusyTimeoutMs;
    uint32_t busyMs = 0;
    const bool idleOk = waitBusyIdle(timeoutMs, &busyMs);

    result.busyWaitMs = busyMs;
    result.timedOut = !idleOk;

    // Only power off & deep-sleep display controller when not mid-BUSY hang; if timed out,
    // still send POF safely before cutting GPIO47 to avoid leaving charge pump energized.
    if (idleOk) {
        (void)powerOffAndSleep();
    } else {
        writeCmd(0x02);
        writeData(0x00);
        delay(50);
        writeCmd(0x07);
        writeData(0xA5);
    }

    endBusAndPower();
    result.totalDurationMs = millis() - startMs;
    result.ok = idleOk;
    return result;
}
