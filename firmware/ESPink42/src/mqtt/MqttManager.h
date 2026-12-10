#pragma once

#include <stdint.h>
#include <stddef.h>
#include "CommandQueue.h"
#include "HaDiscovery.h"

struct MqttConnectConfig {
    const char* host;
    uint16_t port;
    const char* username;
    const char* password;
    bool tlsEnabled;
    const char* customCaPem;  // nullptr to use built-in ESP x509 cert bundle
    const char* deviceId;
    const char* topicPrefix;
    const char* discoveryPrefix;
};

struct MqttSessionResult {
    bool connected;
    bool statePublishedQos1;
    bool diagnosticsPublishedQos1;
    bool discoveryPublished;
    bool haBirthReceived;
    uint8_t receivedCommandCount;
    ParsedCommand receivedCommands[4];
};

class MqttManager {
public:
    /**
     * Connects to the MQTT broker (with optional TLS verification), publishes retained QoS 1
     * state & diagnostics (waiting for MQTT_EVENT_PUBLISHED PUBACK for each message),
     * optionally publishes Home Assistant Discovery configs (retained, QoS 1),
     * listens for a bounded window for deferred commands and HA birth status, then disconnects cleanly.
     */
    static MqttSessionResult runSession(const MqttConnectConfig& cfg,
                                        const char* stateJson,
                                        const char* diagJson,
                                        bool publishDiscoveryNow,
                                        const HaDiscoveryConfig& discoveryCfg,
                                        CommandQueue& cmdQueue,
                                        int64_t nowUtcSec,
                                        bool timeValid,
                                        uint32_t receiveWindowMs = 1200);
};
