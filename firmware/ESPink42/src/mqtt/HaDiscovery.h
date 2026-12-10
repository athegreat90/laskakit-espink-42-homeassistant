#pragma once

#include <stdint.h>
#include <stddef.h>

struct HaDiscoveryConfig {
    const char* discoveryPrefix;  // e.g. "homeassistant"
    const char* topicPrefix;      // e.g. "homelab/espink42"
    const char* deviceId;         // e.g. "espink42_a1b2c3"
    const char* deviceName;       // e.g. "ESPink-4.2 Smart Clock"
    const char* firmwareVersion;
    bool includeAutonomyEntity;   // true only when BATTERY_CAPACITY_MAH > 0
};

struct HaDiscoveryEntity {
    char topic[160];
    char payload[768];
};

namespace HaDiscovery {

constexpr size_t kMaxEntities = 24;

/**
 * Populates Home Assistant MQTT Discovery topics & payloads for a single device.
 * Returns the number of entities written into `outEntities` (up to `maxCount`).
 */
size_t buildEntities(const HaDiscoveryConfig& cfg, HaDiscoveryEntity* outEntities, size_t maxCount);

}  // namespace HaDiscovery
