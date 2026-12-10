#pragma once

#include <stdint.h>
#include <stddef.h>

struct WifiConnectConfig {
    const char* ssid;
    const char* password;
    uint32_t timeoutMs;
    int8_t txPowerQtrDbm;  // e.g. 78 = 19.5 dBm
    bool useStaticIp;
    const char* staticIp;
    const char* gateway;
    const char* subnet;
    const char* dns;
};

struct WifiCachedLink {
    bool valid;
    uint8_t bssid[6];
    int32_t channel;
    uint32_t ip;
    uint32_t gateway;
    uint32_t subnet;
    uint32_t dns;
};

struct WifiConnectResult {
    bool connected;
    int32_t rssiDbm;
    uint32_t connectDurationMs;
    WifiCachedLink updatedCache;
};

class WifiManager {
public:
    /**
     * Connects in 2.4 GHz STA mode without flash persistence (WiFi.persistent(false)).
     * Attempts fast reconnect using RTC-cached BSSID/channel/IP first, then falls back
     * cleanly to full scan + DHCP on failure.
     */
    static WifiConnectResult connect(const WifiConnectConfig& cfg, const WifiCachedLink& cached);
    static void disconnectAndOff();
};
