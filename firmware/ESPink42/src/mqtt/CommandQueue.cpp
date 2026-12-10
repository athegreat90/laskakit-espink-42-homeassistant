#include "CommandQueue.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

namespace {

bool extractJsonString(const char* json, const char* key, char* out, size_t outCap) {
    char pattern[40];
    size_t klen = strlen(key);
    if (klen + 4 >= sizeof(pattern)) return false;
    pattern[0] = '"';
    memcpy(pattern + 1, key, klen);
    pattern[1 + klen] = '"';
    pattern[2 + klen] = '\0';

    const char* p = strstr(json, pattern);
    if (!p) return false;
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t') ++p;
    if (*p != ':') return false;
    ++p;
    while (*p == ' ' || *p == '\t') ++p;
    if (*p != '"') return false;
    ++p;
    size_t j = 0;
    while (*p != '\0' && *p != '"' && (j + 1) < outCap) {
        if (*p == '\\' && *(p + 1) != '\0') ++p;
        out[j++] = *p++;
    }
    out[j] = '\0';
    return true;
}

bool extractJsonInt64(const char* json, const char* key, int64_t& valOut) {
    char pattern[40];
    size_t klen = strlen(key);
    if (klen + 4 >= sizeof(pattern)) return false;
    pattern[0] = '"';
    memcpy(pattern + 1, key, klen);
    pattern[1 + klen] = '"';
    pattern[2 + klen] = '\0';

    const char* p = strstr(json, pattern);
    if (!p) return false;
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t') ++p;
    if (*p != ':') return false;
    ++p;
    while (*p == ' ' || *p == '\t') ++p;
    if (*p != '-' && !isdigit(static_cast<unsigned char>(*p))) return false;
    valOut = strtoll(p, nullptr, 10);
    return true;
}

void trimCopy(const char* src, char* dst, size_t dstCap) {
    if (!src || dstCap == 0) return;
    while (*src == ' ' || *src == '\t' || *src == '\r' || *src == '\n') ++src;
    size_t len = strlen(src);
    while (len > 0 && (src[len - 1] == ' ' || src[len - 1] == '\t' || src[len - 1] == '\r' || src[len - 1] == '\n')) {
        --len;
    }
    if (len >= dstCap) len = dstCap - 1;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

}  // namespace

void CommandQueue::seedRecentId(const char* commandId) {
    if (commandId && commandId[0] != '\0' && !isDuplicateId(commandId)) {
        recordId(commandId);
    }
}

bool CommandQueue::isDuplicateId(const char* id) const {
    if (!id || id[0] == '\0') return false;
    for (size_t i = 0; i < kDedupRingSize; ++i) {
        if (recentIds_[i][0] != '\0' && strcmp(recentIds_[i], id) == 0) {
            return true;
        }
    }
    return false;
}

void CommandQueue::recordId(const char* id) {
    if (!id || id[0] == '\0') return;
    const size_t maxLen = sizeof(recentIds_[nextSlot_]) - 1;
    const size_t rawLen = strlen(id);
    const size_t n = (rawLen < maxLen) ? rawLen : maxLen;
    memcpy(recentIds_[nextSlot_], id, n);
    recentIds_[nextSlot_][n] = '\0';
    nextSlot_ = static_cast<uint8_t>((nextSlot_ + 1U) % kDedupRingSize);
}

ParsedCommand CommandQueue::accept(const char* topicSuffix,
                                   const char* payload,
                                   int64_t nowUtcSec,
                                   bool timeValid) {
    ParsedCommand cmd{};
    if (!topicSuffix || !payload) {
        return cmd;
    }

    if (strcmp(topicSuffix, "refresh") == 0) cmd.type = CommandType::RefreshDisplay;
    else if (strcmp(topicSuffix, "sync_time") == 0) cmd.type = CommandType::SyncTime;
    else if (strcmp(topicSuffix, "measure") == 0) cmd.type = CommandType::MeasureSensors;
    else if (strcmp(topicSuffix, "power_profile") == 0) cmd.type = CommandType::SetPowerProfile;
    else if (strcmp(topicSuffix, "clock_format") == 0) cmd.type = CommandType::SetClockFormat;
    else return cmd;

    char trimmed[192];
    trimCopy(payload, trimmed, sizeof(trimmed));
    if (trimmed[0] == '\0') {
        return cmd;
    }

    if (trimmed[0] == '{') {
        (void)extractJsonString(trimmed, "id", cmd.commandId, sizeof(cmd.commandId));
        if (!extractJsonString(trimmed, "value", cmd.value, sizeof(cmd.value))) {
            trimCopy("PRESS", cmd.value, sizeof(cmd.value));
        }
        int64_t ts = 0;
        if (extractJsonInt64(trimmed, "ts", ts)) {
            cmd.issuedUtcSec = ts;
            cmd.hasTimestamp = true;
        }
        int64_t ttl = 0;
        if (extractJsonInt64(trimmed, "ttl_s", ttl) && ttl > 0) {
            cmd.ttlSec = static_cast<uint32_t>(ttl);
        } else {
            cmd.ttlSec = kDefaultTtlSec;
        }
    } else {
        trimCopy(trimmed, cmd.value, sizeof(cmd.value));
        cmd.ttlSec = kDefaultTtlSec;
    }

    // Check TTL expiration if command carries an epoch timestamp and device clock is synced
    if (cmd.hasTimestamp && timeValid) {
        if ((nowUtcSec - cmd.issuedUtcSec) > static_cast<int64_t>(cmd.ttlSec)) {
            cmd.expired = true;
            return cmd;
        }
    }

    // Check deduplication for ID-bearing commands
    if (cmd.commandId[0] != '\0') {
        if (isDuplicateId(cmd.commandId)) {
            cmd.duplicate = true;
            return cmd;
        }
        recordId(cmd.commandId);
    }

    cmd.valid = true;
    return cmd;
}
