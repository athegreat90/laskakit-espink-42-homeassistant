#include "RtcState.h"
#include <string.h>

namespace RtcState {

namespace {

uint32_t crc32Bytes(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFUL;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const uint32_t mask = static_cast<uint32_t>(-(static_cast<int32_t>(crc & 1U)));
            crc = (crc >> 1) ^ (0xEDB88320UL & mask);
        }
    }
    return ~crc;
}

}  // namespace

uint32_t computeCrc32(const RtcStateData& state) {
    // Compute CRC over all bytes prior to the trailing crc32 field
    return crc32Bytes(reinterpret_cast<const uint8_t*>(&state), offsetof(RtcStateData, crc32));
}

void stamp(RtcStateData& state) {
    state.magic = kMagic;
    state.version = kVersion;
    state.crc32 = computeCrc32(state);
}

bool validate(const RtcStateData& state) {
    if (state.magic != kMagic || state.version != kVersion) {
        return false;
    }
    return state.crc32 == computeCrc32(state);
}

void resetToDefaults(RtcStateData& state, PowerProfile defaultProfile, bool default12h) {
    memset(&state, 0, sizeof(state));
    state.magic = kMagic;
    state.version = kVersion;
    state.lastRefreshStartMonoSec = -1000;
    state.lastRefreshCompleteMonoSec = -1000;
    state.ewmaLatencyMs = 21500;
    state.activeProfile = static_cast<uint8_t>(OperatingProfiles::sanitize(defaultProfile));
    state.clockFormat12h = default12h;
    stamp(state);
}

}  // namespace RtcState
