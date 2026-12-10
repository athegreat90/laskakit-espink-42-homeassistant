#include "MqttManager.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <mqtt_client.h>
#include <esp_crt_bundle.h>
#include <stdio.h>
#include <string.h>

namespace {

constexpr EventBits_t kBitConnected = (1U << 0);
constexpr EventBits_t kBitError     = (1U << 1);
constexpr EventBits_t kBitPublished = (1U << 2);

struct MqttRuntimeCtx {
    EventGroupHandle_t events = nullptr;
    volatile int lastPublishedMsgId = -1;
    char cmdBaseTopic[128] = {0};
    char haStatusTopic[96] = {0};
    CommandQueue* cmdQueue = nullptr;
    int64_t nowUtcSec = 0;
    bool timeValid = false;
    MqttSessionResult* result = nullptr;
};

void mqttEventHandler(void* handlerArgs, esp_event_base_t base, int32_t eventId, void* eventData) {
    (void)base;
    auto* ctx = static_cast<MqttRuntimeCtx*>(handlerArgs);
    auto* event = static_cast<esp_mqtt_event_handle_t>(eventData);
    if (!ctx || !event) return;

    switch (static_cast<esp_mqtt_event_id_t>(eventId)) {
        case MQTT_EVENT_CONNECTED:
            xEventGroupSetBits(ctx->events, kBitConnected);
            break;

        case MQTT_EVENT_PUBLISHED:
            ctx->lastPublishedMsgId = event->msg_id;
            xEventGroupSetBits(ctx->events, kBitPublished);
            break;

        case MQTT_EVENT_ERROR:
            xEventGroupSetBits(ctx->events, kBitError);
            break;

        case MQTT_EVENT_DATA: {
            if (event->topic == nullptr || event->data == nullptr || event->topic_len <= 0) {
                break;
            }
            char topicBuf[160];
            const int tLen = (event->topic_len < static_cast<int>(sizeof(topicBuf) - 1))
                                 ? event->topic_len
                                 : static_cast<int>(sizeof(topicBuf) - 1);
            memcpy(topicBuf, event->topic, static_cast<size_t>(tLen));
            topicBuf[tLen] = '\0';

            char dataBuf[256];
            const int dLen = (event->data_len < static_cast<int>(sizeof(dataBuf) - 1))
                                 ? event->data_len
                                 : static_cast<int>(sizeof(dataBuf) - 1);
            memcpy(dataBuf, event->data, static_cast<size_t>(dLen));
            dataBuf[dLen] = '\0';

            if (strcmp(topicBuf, ctx->haStatusTopic) == 0 && strcmp(dataBuf, "online") == 0) {
                if (ctx->result) {
                    ctx->result->haBirthReceived = true;
                }
                break;
            }

            const size_t baseLen = strlen(ctx->cmdBaseTopic);
            if (strncmp(topicBuf, ctx->cmdBaseTopic, baseLen) == 0 && ctx->cmdQueue && ctx->result) {
                const char* suffix = topicBuf + baseLen;
                ParsedCommand parsed = ctx->cmdQueue->accept(suffix, dataBuf, ctx->nowUtcSec, ctx->timeValid);
                if (parsed.valid && ctx->result->receivedCommandCount < 4) {
                    ctx->result->receivedCommands[ctx->result->receivedCommandCount++] = parsed;
                }
            }
            break;
        }

        default:
            break;
    }
}

bool publishQos1AndWaitAck(esp_mqtt_client_handle_t client,
                           MqttRuntimeCtx& ctx,
                           const char* topic,
                           const char* payload,
                           int retain,
                           uint32_t timeoutMs = 5000) {
    if (!client || !topic || !payload) return false;
    xEventGroupClearBits(ctx.events, kBitPublished);
    ctx.lastPublishedMsgId = -1;

    const int msgId = esp_mqtt_client_publish(client, topic, payload, static_cast<int>(strlen(payload)), 1, retain);
    if (msgId < 0) {
        return false;
    }
    if (msgId == 0) {
        // Note: esp_mqtt_client returns >0 msg_id for QoS 1; 0 indicates immediate/non-tracked
        return false;
    }

    const uint32_t startMs = millis();
    while ((millis() - startMs) < timeoutMs) {
        const EventBits_t bits = xEventGroupWaitBits(ctx.events, kBitPublished | kBitError, pdTRUE, pdFALSE, pdMS_TO_TICKS(250));
        if ((bits & kBitPublished) && ctx.lastPublishedMsgId == msgId) {
            return true;
        }
        if (bits & kBitError) {
            return false;
        }
    }
    return false;
}

}  // namespace

MqttSessionResult MqttManager::runSession(const MqttConnectConfig& cfg,
                                          const char* stateJson,
                                          const char* diagJson,
                                          bool publishDiscoveryNow,
                                          const HaDiscoveryConfig& discoveryCfg,
                                          CommandQueue& cmdQueue,
                                          int64_t nowUtcSec,
                                          bool timeValid,
                                          uint32_t receiveWindowMs) {
    MqttSessionResult result{};
    if (!cfg.host || cfg.host[0] == '\0') {
        return result;
    }

    MqttRuntimeCtx ctx;
    ctx.events = xEventGroupCreate();
    if (!ctx.events) {
        return result;
    }
    ctx.cmdQueue = &cmdQueue;
    ctx.nowUtcSec = nowUtcSec;
    ctx.timeValid = timeValid;
    ctx.result = &result;
    snprintf(ctx.cmdBaseTopic, sizeof(ctx.cmdBaseTopic), "%s/%s/command/", cfg.topicPrefix, cfg.deviceId);
    snprintf(ctx.haStatusTopic, sizeof(ctx.haStatusTopic), "%s/status", cfg.discoveryPrefix);

    esp_mqtt_client_config_t mqttCfg = {};
    mqttCfg.broker.address.hostname = cfg.host;
    mqttCfg.broker.address.port = cfg.port;
    mqttCfg.broker.address.transport = cfg.tlsEnabled ? MQTT_TRANSPORT_OVER_SSL : MQTT_TRANSPORT_OVER_TCP;

    if (cfg.tlsEnabled) {
        if (cfg.customCaPem && cfg.customCaPem[0] != '\0') {
            mqttCfg.broker.verification.certificate = cfg.customCaPem;
        } else {
            mqttCfg.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
        }
    }

    mqttCfg.credentials.client_id = cfg.deviceId;
    if (cfg.username && cfg.username[0] != '\0') {
        mqttCfg.credentials.username = cfg.username;
        mqttCfg.credentials.authentication.password = cfg.password;
    }
    // Deliberately NO sleep LWT "offline" payload: battery device sleeps normally.
    mqttCfg.session.disable_clean_session = false;
    mqttCfg.session.keepalive = 60;
    mqttCfg.network.timeout_ms = 5000;

    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&mqttCfg);
    if (!client) {
        vEventGroupDelete(ctx.events);
        return result;
    }

    esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, mqttEventHandler, &ctx);
    if (esp_mqtt_client_start(client) != ESP_OK) {
        esp_mqtt_client_destroy(client);
        vEventGroupDelete(ctx.events);
        return result;
    }

    const EventBits_t connBits = xEventGroupWaitBits(ctx.events, kBitConnected | kBitError, pdFALSE, pdFALSE, pdMS_TO_TICKS(6000));
    if (!(connBits & kBitConnected)) {
        esp_mqtt_client_stop(client);
        esp_mqtt_client_destroy(client);
        vEventGroupDelete(ctx.events);
        return result;
    }
    result.connected = true;

    // Subscribe to deferred commands and HA birth status
    char subCmd[140];
    snprintf(subCmd, sizeof(subCmd), "%s#", ctx.cmdBaseTopic);
    esp_mqtt_client_subscribe(client, subCmd, 1);
    esp_mqtt_client_subscribe(client, ctx.haStatusTopic, 0);

    // Publish Home Assistant Discovery entities when needed
    if (publishDiscoveryNow) {
        static HaDiscoveryEntity entities[HaDiscovery::kMaxEntities];
        const size_t count = HaDiscovery::buildEntities(discoveryCfg, entities, HaDiscovery::kMaxEntities);
        bool allDiscOk = true;
        for (size_t i = 0; i < count; ++i) {
            if (!publishQos1AndWaitAck(client, ctx, entities[i].topic, entities[i].payload, 1, 4000)) {
                allDiscOk = false;
            }
        }
        result.discoveryPublished = allDiscOk;
    }

    char stateTopic[128], diagTopic[128];
    snprintf(stateTopic, sizeof(stateTopic), "%s/%s/state", cfg.topicPrefix, cfg.deviceId);
    snprintf(diagTopic, sizeof(diagTopic), "%s/%s/diagnostics", cfg.topicPrefix, cfg.deviceId);

    if (stateJson && stateJson[0] != '\0') {
        result.statePublishedQos1 = publishQos1AndWaitAck(client, ctx, stateTopic, stateJson, 1, 5000);
    }
    if (diagJson && diagJson[0] != '\0') {
        result.diagnosticsPublishedQos1 = publishQos1AndWaitAck(client, ctx, diagTopic, diagJson, 1, 5000);
    }

    // Bounded window to drain incoming deferred commands or HA birth message
    if (receiveWindowMs > 0) {
        delay(receiveWindowMs);
    }

    esp_mqtt_client_disconnect(client);
    esp_mqtt_client_stop(client);
    esp_mqtt_client_destroy(client);
    vEventGroupDelete(ctx.events);
    return result;
}
