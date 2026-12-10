#pragma once

#include <stdint.h>
#include <stddef.h>

/**
 * Native Driver for Good Display GDEM042F52 (4.2", 400x300, 4-colour, JD79668 controller).
 *
 * Safety & Hardware Guarantees:
 * - Never uses GxEPD2 HX8717 substitution.
 * - Enforces bounded BUSY timeouts (35s standard, 22s fast) and never hangs indefinitely.
 * - Never disconnects GPIO47 peripheral power while BUSY is active.
 * - Executes full power-off (0x02) + deep-sleep (0x07 0xA5) and isolates SPI pins
 *   before cutting GPIO47 power to prevent back-powering during ESP32 deep sleep.
 */
class Jd79668Driver {
public:
    static constexpr uint16_t kWidth = 400;
    static constexpr uint16_t kHeight = 300;
    static constexpr size_t kFrameBytes = (static_cast<size_t>(kWidth) * static_cast<size_t>(kHeight)) / 4U;

    // JD79668 BUSY_N pin is active LOW while internal waveform executes.
    static constexpr int kBusyActiveLevel = 0;

    static constexpr uint32_t kStandardBusyTimeoutMs = 35000;
    static constexpr uint32_t kFastBusyTimeoutMs = 22000;
    static constexpr uint32_t kPowerTransitionTimeoutMs = 5000;

    struct RefreshResult {
        bool ok;
        bool timedOut;
        uint32_t totalDurationMs;
        uint32_t busyWaitMs;
        bool usedFastMode;
    };

    /**
     * Powers on GPIO47 rail, initializes SPI and JD79668 registers, streams the 30,000-byte
     * 2bpp buffer, triggers refresh (standard 20s or gated fast 12s), powers off panel,
     * puts controller into deep sleep, isolates SPI pins, and turns GPIO47 OFF.
     */
    RefreshResult displayFrame(const uint8_t* buffer2bpp, size_t len, bool fastModeAllowed = false);

private:
    bool beginBusAndPower();
    void endBusAndPower();
    void hardwareReset();
    void writeCmd(uint8_t cmd);
    void writeData(uint8_t data);
    void writeDataBulk(const uint8_t* data, size_t len);
    bool waitBusyIdle(uint32_t timeoutMs, uint32_t* elapsedOut = nullptr);
    void initPanel(bool fastMode);
    bool powerOffAndSleep();
};
