#include "Canvas4C.h"
#include <string.h>

Canvas4C::Canvas4C() : Adafruit_GFX(kWidth, kHeight) {
    fillScreen(EPD_COLOR_WHITE);
}

void Canvas4C::fillScreen(uint16_t color) {
    const uint8_t code = static_cast<uint8_t>(color & 0x03U);
    const uint8_t packed = static_cast<uint8_t>((code << 6) | (code << 4) | (code << 2) | code);
    memset(buffer_, packed, kBufferBytes);
}

void Canvas4C::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || y < 0 || x >= _width || y >= _height) {
        return;
    }

    int16_t rx = x;
    int16_t ry = y;
    switch (getRotation()) {
        case 1:
            rx = kWidth - 1 - y;
            ry = x;
            break;
        case 2:
            rx = kWidth - 1 - x;
            ry = kHeight - 1 - y;
            break;
        case 3:
            rx = y;
            ry = kHeight - 1 - x;
            break;
        default:
            break;
    }

    const uint32_t idx = static_cast<uint32_t>(ry) * static_cast<uint32_t>(kWidth) + static_cast<uint32_t>(rx);
    const size_t byteIndex = idx >> 2;
    const uint8_t shift = static_cast<uint8_t>((3U - (idx & 0x03U)) * 2U);
    const uint8_t code = static_cast<uint8_t>(color & 0x03U);

    buffer_[byteIndex] = static_cast<uint8_t>((buffer_[byteIndex] & ~(0x03U << shift)) | (code << shift));
}

uint8_t Canvas4C::getPixel2bpp(int16_t x, int16_t y) const {
    if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) {
        return static_cast<uint8_t>(EPD_COLOR_WHITE);
    }
    const uint32_t idx = static_cast<uint32_t>(y) * static_cast<uint32_t>(kWidth) + static_cast<uint32_t>(x);
    const size_t byteIndex = idx >> 2;
    const uint8_t shift = static_cast<uint8_t>((3U - (idx & 0x03U)) * 2U);
    return static_cast<uint8_t>((buffer_[byteIndex] >> shift) & 0x03U);
}
