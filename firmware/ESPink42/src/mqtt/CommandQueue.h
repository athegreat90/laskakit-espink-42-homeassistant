#pragma once

#include <stdint.h>
#include <stddef.h>

enum class CommandType : uint8_t {
    None = 0,
    RefreshDisplay,
    SyncTime,
    MeasureSensors,
    SetPowerProfile,
    SetClockFormat
};

struct ParsedCommand {
    CommandType type = CommandType::None;
    char commandId[32] = {0};
    char value[32] = {0};
    int64_t issuedUtcSec = 0;
    uint32_t ttlSec = 900;
    bool hasTimestamp = false;
    bool valid = false;
    bool expired = false;
    bool duplicate = false;
};

class CommandQueue {
public:
    static constexpr uint32_t kDefaultTtlSec = 900U;  // 15 min default expiration
    static constexpr size_t kDedupRingSize = 8U;

    /**
     * Parses an incoming command topic + payload (supports plain text or JSON
     * {"id":"...","ts":1700000000,"ttl_s":900,"value":"..."}), validates TTL expiration
     * against nowUtcSec, and checks deduplication ring buffer.
     */
    ParsedCommand accept(const char* topicSuffix,
                         const char* payload,
                         int64_t nowUtcSec,
                         bool timeValid);

    void seedRecentId(const char* commandId);

private:
    bool isDuplicateId(const char* id) const;
    void recordId(const char* id);

    char recentIds_[kDedupRingSize][32] = {{0}};
    uint8_t nextSlot_ = 0;
};
