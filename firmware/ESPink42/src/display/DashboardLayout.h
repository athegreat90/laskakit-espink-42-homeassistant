#pragma once

#include <stdint.h>
#include <stddef.h>

enum class AlertLevel : uint8_t {
    Normal = 0,
    Warning = 1,
    Critical = 2
};

struct LayoutBox {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
};

struct DashboardViewModel {
    char weekday[32];
    char fullDate[40];
    char clockMain[12];
    char clockAmPm[8];
    bool timeValid;
    bool isSnapshot;
    char snapshotLabel[24];

    char batteryText[16];
    char batteryVoltageText[16];
    AlertLevel batteryLevel;

    char tempBanner[20];
    char tempValue[16];
    char tempStatus[24];
    AlertLevel tempLevel;
    bool tempValid;

    char humBanner[20];
    char humValue[16];
    char humStatus[24];
    AlertLevel humLevel;
    bool humValid;

    char mqttStatus[24];
    AlertLevel mqttLevel;
    char updatedText[28];
};

namespace DashboardLayout {

constexpr int16_t kScreenWidth = 400;
constexpr int16_t kScreenHeight = 300;

constexpr LayoutBox kTopBar        = {0,   0,   400, 4};
constexpr LayoutBox kWeekday       = {10,  8,   270, 22};
constexpr LayoutBox kFullDate      = {10,  32,  270, 20};
constexpr LayoutBox kBatteryPill   = {292, 8,   98,  22};
constexpr LayoutBox kBatteryVolt   = {292, 34,  98,  18};
constexpr LayoutBox kDividerHeader = {0,   56,  400, 2};
constexpr LayoutBox kClockZone     = {8,   60,  384, 122};
constexpr LayoutBox kSnapshotBadge = {286, 158, 104, 18};
constexpr LayoutBox kDividerEnv    = {0,   184, 400, 2};
constexpr LayoutBox kDividerMid    = {199, 186, 2,   84};
constexpr LayoutBox kTempBanner    = {14,  190, 172, 18};
constexpr LayoutBox kTempValue     = {8,   212, 184, 34};
constexpr LayoutBox kTempStatus    = {14,  249, 172, 17};
constexpr LayoutBox kHumBanner     = {214, 190, 172, 18};
constexpr LayoutBox kHumValue      = {208, 212, 184, 34};
constexpr LayoutBox kHumStatus     = {214, 249, 172, 17};
constexpr LayoutBox kDividerFooter = {0,   270, 400, 2};
constexpr LayoutBox kFooterLeft    = {10,  275, 176, 20};
constexpr LayoutBox kFooterRight   = {190, 275, 200, 20};

bool hasAnyCritical(const DashboardViewModel& vm);
bool fitsWithinBox(int16_t contentW, int16_t contentH, const LayoutBox& box);

/**
 * Converts UTF-8 input (ASCII + degree symbol + Spanish accents) into ISO-8859-1 single-byte
 * encoding matching the generated GFXfont glyph indices.
 */
size_t utf8ToLatin1(const char* utf8, char* out, size_t outCap);

}  // namespace DashboardLayout
