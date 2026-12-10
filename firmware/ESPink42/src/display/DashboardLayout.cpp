#include "DashboardLayout.h"

namespace DashboardLayout {

bool hasAnyCritical(const DashboardViewModel& vm) {
    return !vm.timeValid ||
           vm.batteryLevel == AlertLevel::Critical ||
           vm.tempLevel == AlertLevel::Critical ||
           vm.humLevel == AlertLevel::Critical ||
           vm.mqttLevel == AlertLevel::Critical;
}

bool fitsWithinBox(int16_t contentW, int16_t contentH, const LayoutBox& box) {
    return contentW <= box.w && contentH <= (box.h + 4);
}

size_t utf8ToLatin1(const char* utf8, char* out, size_t outCap) {
    if (out == nullptr || outCap == 0) {
        return 0;
    }
    if (utf8 == nullptr) {
        out[0] = '\0';
        return 0;
    }

    size_t j = 0;
    for (size_t i = 0; utf8[i] != '\0' && (j + 1) < outCap; ++i) {
        const uint8_t b0 = static_cast<uint8_t>(utf8[i]);
        if (b0 < 0x80U) {
            out[j++] = static_cast<char>(b0);
        } else if ((b0 == 0xC2U || b0 == 0xC3U) && utf8[i + 1] != '\0') {
            const uint8_t b1 = static_cast<uint8_t>(utf8[++i]);
            if ((b1 & 0xC0U) == 0x80U) {
                const uint8_t latin1 = static_cast<uint8_t>(((b0 & 0x03U) << 6) | (b1 & 0x3FU));
                out[j++] = static_cast<char>(latin1);
            } else {
                out[j++] = '?';
            }
        } else {
            // Skip multi-byte continuation bytes cleanly
            while ((static_cast<uint8_t>(utf8[i + 1]) & 0xC0U) == 0x80U) {
                ++i;
            }
            out[j++] = '?';
        }
    }
    out[j] = '\0';
    return j;
}

}  // namespace DashboardLayout
