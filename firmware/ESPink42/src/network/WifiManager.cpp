#include "WifiManager.h"
#include <Arduino.h>
#include <WiFi.h>
#include <IPAddress.h>
#include <string.h>

namespace {

bool waitForWifi(uint32_t timeoutMs) {
    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if ((millis() - start) >= timeoutMs) {
            return false;
        }
        delay(50);
    }
    return true;
}

}  // namespace

WifiConnectResult WifiManager::connect(const WifiConnectConfig& cfg, const WifiCachedLink& cached) {
    WifiConnectResult res{};
    if (!cfg.ssid || cfg.ssid[0] == '\0') {
        return res;
    }

    const uint32_t startMs = millis();
    WiFi.persistent(false);  // Protect flash from unnecessary writes
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true);

    if (cfg.txPowerQtrDbm > 0) {
        WiFi.setTxPower(static_cast<wifi_power_t>(cfg.txPowerQtrDbm));
    }

    bool linked = false;

    if (cfg.useStaticIp && cfg.staticIp && cfg.staticIp[0] != '\0') {
        IPAddress ip, gw, sn, dns;
        if (ip.fromString(cfg.staticIp) && gw.fromString(cfg.gateway) &&
            sn.fromString(cfg.subnet) && dns.fromString(cfg.dns)) {
            WiFi.config(ip, gw, sn, dns);
        }
    } else if (cached.valid && cached.ip != 0) {
        WiFi.config(IPAddress(cached.ip), IPAddress(cached.gateway),
                    IPAddress(cached.subnet), IPAddress(cached.dns));
    }

    // Fast path: cached BSSID + channel (~400-800ms on UniFi APs)
    if (cached.valid && cached.channel > 0) {
        WiFi.begin(cfg.ssid, cfg.password, cached.channel, cached.bssid, true);
        linked = waitForWifi(cfg.timeoutMs / 2U > 3500U ? cfg.timeoutMs / 2U : 3500U);
    }

    // Fallback: full network scan + DHCP
    if (!linked) {
        WiFi.disconnect(true, false);
        delay(50);
        if (!cfg.useStaticIp) {
            WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE, INADDR_NONE);
        }
        WiFi.begin(cfg.ssid, cfg.password);
        linked = waitForWifi(cfg.timeoutMs);
    }

    res.connectDurationMs = millis() - startMs;
    res.connected = linked;
    if (linked) {
        res.rssiDbm = WiFi.RSSI();
        res.updatedCache.valid = true;
        const uint8_t* bssid = WiFi.BSSID();
        if (bssid) {
            memcpy(res.updatedCache.bssid, bssid, 6);
        }
        res.updatedCache.channel = WiFi.channel();
        res.updatedCache.ip = static_cast<uint32_t>(WiFi.localIP());
        res.updatedCache.gateway = static_cast<uint32_t>(WiFi.gatewayIP());
        res.updatedCache.subnet = static_cast<uint32_t>(WiFi.subnetMask());
        res.updatedCache.dns = static_cast<uint32_t>(WiFi.dnsIP());
    }
    return res;
}

void WifiManager::disconnectAndOff() {
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
}
