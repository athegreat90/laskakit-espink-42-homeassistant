#include "DashboardRenderer.h"
#include "fonts/FontClock88.h"
#include "fonts/FontBold24.h"
#include "fonts/FontBold28.h"
#include "fonts/FontBold17.h"
#include "fonts/FontRegular14.h"
#include "fonts/FontBold12.h"

namespace {

enum class Align { Left, Center, Right };

void fillBox(Canvas4C& canvas, const LayoutBox& box, uint16_t color) {
    canvas.fillRect(box.x, box.y, box.w, box.h, color);
}

void drawBoxOutline(Canvas4C& canvas, const LayoutBox& box, uint16_t color) {
    canvas.drawRect(box.x, box.y, box.w, box.h, color);
}

void drawTextInBox(Canvas4C& canvas,
                   const char* utf8Text,
                   const GFXfont* font,
                   const LayoutBox& box,
                   uint16_t color,
                   Align align) {
    if (utf8Text == nullptr || utf8Text[0] == '\0') {
        return;
    }
    char latin1[64];
    DashboardLayout::utf8ToLatin1(utf8Text, latin1, sizeof(latin1));

    canvas.setFont(font);
    canvas.setTextWrap(false);
    canvas.setTextColor(color);

    int16_t x1 = 0, y1 = 0;
    uint16_t tw = 0, th = 0;
    canvas.getTextBounds(latin1, 0, 0, &x1, &y1, &tw, &th);

    int16_t tx = box.x - x1;
    if (align == Align::Center) {
        tx = box.x + (box.w - static_cast<int16_t>(tw)) / 2 - x1;
    } else if (align == Align::Right) {
        tx = box.x + box.w - static_cast<int16_t>(tw) - x1;
    }
    const int16_t ty = box.y + (box.h - static_cast<int16_t>(th)) / 2 - y1;

    canvas.setCursor(tx, ty);
    canvas.print(latin1);
}

void renderMetricPane(Canvas4C& canvas,
                      const LayoutBox& bannerBox,
                      const LayoutBox& valBox,
                      const LayoutBox& statusBox,
                      const char* bannerText,
                      const char* valText,
                      const char* statusText,
                      AlertLevel level,
                      bool valueValid) {
    fillBox(canvas, bannerBox, EPD_COLOR_YELLOW);
    drawTextInBox(canvas, bannerText, &FontBold12, bannerBox, EPD_COLOR_BLACK, Align::Center);

    drawTextInBox(canvas, valText, &FontBold28, valBox,
                  valueValid ? EPD_COLOR_BLACK : EPD_COLOR_RED, Align::Center);

    uint16_t statusFg = EPD_COLOR_BLACK;
    if (level == AlertLevel::Critical) {
        fillBox(canvas, statusBox, EPD_COLOR_RED);
        statusFg = EPD_COLOR_WHITE;
    } else if (level == AlertLevel::Warning) {
        fillBox(canvas, statusBox, EPD_COLOR_YELLOW);
        statusFg = EPD_COLOR_BLACK;
    }
    drawTextInBox(canvas, statusText, &FontBold12, statusBox, statusFg, Align::Center);
}

}  // namespace

void DashboardRenderer::render(Canvas4C& canvas, const DashboardViewModel& vm) {
    canvas.fillScreen(EPD_COLOR_WHITE);

    const bool critical = DashboardLayout::hasAnyCritical(vm);
    fillBox(canvas, DashboardLayout::kTopBar, critical ? EPD_COLOR_RED : EPD_COLOR_YELLOW);
    fillBox(canvas, DashboardLayout::kDividerHeader, EPD_COLOR_BLACK);
    fillBox(canvas, DashboardLayout::kDividerEnv, EPD_COLOR_BLACK);
    fillBox(canvas, DashboardLayout::kDividerMid, EPD_COLOR_BLACK);
    fillBox(canvas, DashboardLayout::kDividerFooter, EPD_COLOR_BLACK);

    // Header Left
    drawTextInBox(canvas, vm.weekday, &FontBold17, DashboardLayout::kWeekday,
                  vm.timeValid ? EPD_COLOR_BLACK : EPD_COLOR_RED, Align::Left);
    drawTextInBox(canvas, vm.fullDate, &FontRegular14, DashboardLayout::kFullDate,
                  EPD_COLOR_BLACK, Align::Left);

    // Header Right (Battery)
    uint16_t battFg = EPD_COLOR_BLACK;
    if (vm.batteryLevel == AlertLevel::Critical) {
        fillBox(canvas, DashboardLayout::kBatteryPill, EPD_COLOR_RED);
        battFg = EPD_COLOR_WHITE;
    } else if (vm.batteryLevel == AlertLevel::Warning) {
        fillBox(canvas, DashboardLayout::kBatteryPill, EPD_COLOR_YELLOW);
        drawBoxOutline(canvas, DashboardLayout::kBatteryPill, EPD_COLOR_BLACK);
    } else {
        fillBox(canvas, DashboardLayout::kBatteryPill, EPD_COLOR_WHITE);
        drawBoxOutline(canvas, DashboardLayout::kBatteryPill, EPD_COLOR_BLACK);
    }
    drawTextInBox(canvas, vm.batteryText, &FontBold12, DashboardLayout::kBatteryPill, battFg, Align::Center);
    drawTextInBox(canvas, vm.batteryVoltageText, &FontRegular14, DashboardLayout::kBatteryVolt,
                  EPD_COLOR_BLACK, Align::Right);

    // Clock Zone (Large digits + AM/PM)
    char digitsLatin[16];
    char ampmLatin[12];
    DashboardLayout::utf8ToLatin1(vm.clockMain, digitsLatin, sizeof(digitsLatin));
    DashboardLayout::utf8ToLatin1(vm.clockAmPm, ampmLatin, sizeof(ampmLatin));

    int16_t dx = 0, dy = 0, ax = 0, ay = 0;
    uint16_t dw = 0, dh = 0, aw = 0, ah = 0;
    canvas.setFont(&FontClock88);
    canvas.getTextBounds(digitsLatin, 0, 0, &dx, &dy, &dw, &dh);

    if (ampmLatin[0] != '\0') {
        canvas.setFont(&FontBold24);
        canvas.getTextBounds(ampmLatin, 0, 0, &ax, &ay, &aw, &ah);
        aw += 10;
    }

    const LayoutBox& cz = DashboardLayout::kClockZone;
    const int16_t totalW = static_cast<int16_t>(dw + aw);
    const int16_t startX = cz.x + (cz.w - totalW) / 2;
    const uint16_t clkCol = vm.timeValid ? EPD_COLOR_BLACK : EPD_COLOR_RED;

    LayoutBox digitsBox{startX, static_cast<int16_t>(cz.y + 8), static_cast<int16_t>(dw + 6), static_cast<int16_t>(cz.h - 24)};
    drawTextInBox(canvas, vm.clockMain, &FontClock88, digitsBox, clkCol, Align::Left);

    if (ampmLatin[0] != '\0') {
        LayoutBox ampmBox{static_cast<int16_t>(startX + dw + 10), static_cast<int16_t>(cz.y + 28), static_cast<int16_t>(aw), 40};
        drawTextInBox(canvas, vm.clockAmPm, &FontBold24, ampmBox, clkCol, Align::Left);
    }

    if (vm.isSnapshot && vm.snapshotLabel[0] != '\0') {
        fillBox(canvas, DashboardLayout::kSnapshotBadge, EPD_COLOR_YELLOW);
        drawTextInBox(canvas, vm.snapshotLabel, &FontBold12, DashboardLayout::kSnapshotBadge, EPD_COLOR_BLACK, Align::Center);
    }

    // Environmental Panes
    renderMetricPane(canvas,
                     DashboardLayout::kTempBanner, DashboardLayout::kTempValue, DashboardLayout::kTempStatus,
                     vm.tempBanner, vm.tempValue, vm.tempStatus, vm.tempLevel, vm.tempValid);
    renderMetricPane(canvas,
                     DashboardLayout::kHumBanner, DashboardLayout::kHumValue, DashboardLayout::kHumStatus,
                     vm.humBanner, vm.humValue, vm.humStatus, vm.humLevel, vm.humValid);

    // Footer
    uint16_t mqttFg = EPD_COLOR_BLACK;
    Align mqttAlign = Align::Left;
    if (vm.mqttLevel == AlertLevel::Critical) {
        fillBox(canvas, DashboardLayout::kFooterLeft, EPD_COLOR_RED);
        mqttFg = EPD_COLOR_WHITE;
        mqttAlign = Align::Center;
    } else if (vm.mqttLevel == AlertLevel::Warning) {
        fillBox(canvas, DashboardLayout::kFooterLeft, EPD_COLOR_YELLOW);
        mqttAlign = Align::Center;
    }
    drawTextInBox(canvas, vm.mqttStatus, &FontBold12, DashboardLayout::kFooterLeft, mqttFg, mqttAlign);
    drawTextInBox(canvas, vm.updatedText, &FontBold12, DashboardLayout::kFooterRight, EPD_COLOR_BLACK, Align::Right);
}
