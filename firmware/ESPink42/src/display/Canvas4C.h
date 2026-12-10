#pragma once

#include <stdint.h>
#include <Adafruit_GFX.h>

/**
 * 2-bit-per-pixel framebuffer (400 x 300 = 30,000 bytes) for GDEM042F52 / JD79668.
 *
 * Native 2-bit pixel codes (verify exact pigment polarity with HelloDisplay on hardware):
 *   0b00 (0) = Black
 *   0b01 (1) = White
 *   0b10 (2) = Yellow
 *   0b11 (3) = Red
 */
enum Color4C : uint16_t {
    EPD_COLOR_BLACK  = 0x00,
    EPD_COLOR_WHITE  = 0x01,
    EPD_COLOR_YELLOW = 0x02,
    EPD_COLOR_RED    = 0x03,
};

class Canvas4C : public Adafruit_GFX {
public:
    static constexpr int16_t kWidth = 400;
    static constexpr int16_t kHeight = 300;
    static constexpr size_t kBufferBytes = (static_cast<size_t>(kWidth) * static_cast<size_t>(kHeight)) / 4U;  // 30,000 B

    Canvas4C();

    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void fillScreen(uint16_t color) override;

    const uint8_t* buffer() const { return buffer_; }
    size_t bufferSize() const { return kBufferBytes; }
    uint8_t getPixel2bpp(int16_t x, int16_t y) const;

private:
    uint8_t buffer_[kBufferBytes];
};
