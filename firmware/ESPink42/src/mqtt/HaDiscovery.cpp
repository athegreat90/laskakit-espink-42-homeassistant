#include "HaDiscovery.h"
#include <stdio.h>

namespace HaDiscovery {

namespace {

void addEntity(const HaDiscoveryConfig& cfg,
               HaDiscoveryEntity* out,
               size_t maxCount,
               size_t& idx,
               const char* component,
               const char* objectId,
               const char* name,
               const char* stateTopic,
               const char* extraFields) {
    if (idx >= maxCount) return;
    HaDiscoveryEntity& e = out[idx++];

    snprintf(e.topic, sizeof(e.topic), "%s/%s/%s/%s/config",
             cfg.discoveryPrefix, component, cfg.deviceId, objectId);

    char statePart[160] = {0};
    if (stateTopic && stateTopic[0] != '\0') {
        snprintf(statePart, sizeof(statePart), "\"stat_t\":\"%s\",", stateTopic);
    }

    snprintf(
        e.payload, sizeof(e.payload),
        "{\"name\":\"%s\",\"uniq_id\":\"%s_%s\",%s%s"
        "\"dev\":{\"ids\":[\"%s\"],\"name\":\"%s\","
        "\"mf\":\"LaskaKit\",\"mdl\":\"ESPink-4.2 (GDEM042F52)\",\"sw\":\"%s\"}}",
        name, cfg.deviceId, objectId,
        statePart, extraFields ? extraFields : "",
        cfg.deviceId, cfg.deviceName, cfg.firmwareVersion);
}

}  // namespace

size_t buildEntities(const HaDiscoveryConfig& cfg, HaDiscoveryEntity* outEntities, size_t maxCount) {
    if (!outEntities || maxCount == 0) return 0;

    char stateTopic[128];
    char diagTopic[128];
    char cmdBase[128];
    snprintf(stateTopic, sizeof(stateTopic), "%s/%s/state", cfg.topicPrefix, cfg.deviceId);
    snprintf(diagTopic, sizeof(diagTopic), "%s/%s/diagnostics", cfg.topicPrefix, cfg.deviceId);
    snprintf(cmdBase, sizeof(cmdBase), "%s/%s/command", cfg.topicPrefix, cfg.deviceId);

    size_t idx = 0;

    // Primary Sensors
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "temperature", "Temperature", stateTopic,
              "\"dev_cla\":\"temperature\",\"stat_cla\":\"measurement\",\"unit_of_meas\":\"°C\",\"val_tpl\":\"{{ value_json.temperature }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "humidity", "Humidity", stateTopic,
              "\"dev_cla\":\"humidity\",\"stat_cla\":\"measurement\",\"unit_of_meas\":\"%\",\"val_tpl\":\"{{ value_json.humidity }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "battery_percentage", "Battery", stateTopic,
              "\"dev_cla\":\"battery\",\"stat_cla\":\"measurement\",\"unit_of_meas\":\"%\",\"val_tpl\":\"{{ value_json.battery_percentage }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "battery_voltage", "Battery Voltage", stateTopic,
              "\"dev_cla\":\"voltage\",\"stat_cla\":\"measurement\",\"unit_of_meas\":\"V\",\"sug_dsp_prc\":2,\"val_tpl\":\"{{ value_json.battery_voltage }}\",");

    // Diagnostic Sensors
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "rssi", "Wi-Fi Signal", stateTopic,
              "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"signal_strength\",\"stat_cla\":\"measurement\",\"unit_of_meas\":\"dBm\",\"val_tpl\":\"{{ value_json.rssi }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "last_measurement", "Last Measurement", stateTopic,
              "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"timestamp\",\"val_tpl\":\"{{ value_json.last_measurement }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "last_mqtt_publish", "Last MQTT Publish", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"timestamp\",\"val_tpl\":\"{{ value_json.last_mqtt_publish }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "last_ntp_sync", "Last NTP Sync", stateTopic,
              "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"timestamp\",\"val_tpl\":\"{{ value_json.last_ntp_sync }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "last_display_update", "Last Display Update", stateTopic,
              "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"timestamp\",\"val_tpl\":\"{{ value_json.last_display_update }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "next_display_update", "Next Display Update", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"timestamp\",\"val_tpl\":\"{{ value_json.next_display_update }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "refresh_duration", "Refresh Duration", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"duration\",\"stat_cla\":\"measurement\",\"unit_of_meas\":\"s\",\"val_tpl\":\"{{ value_json.refresh_duration }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "refresh_timing_error", "Refresh Timing Error", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"stat_cla\":\"measurement\",\"unit_of_meas\":\"s\",\"val_tpl\":\"{{ value_json.refresh_timing_error }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "refresh_mode", "Refresh Mode", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"val_tpl\":\"{{ value_json.refresh_mode }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "binary_sensor", "pending_refresh", "Pending Refresh", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"pl_on\":\"true\",\"pl_off\":\"false\",\"val_tpl\":\"{{ 'true' if value_json.pending_refresh else 'false' }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "power_profile_diag", "Active Power Profile", stateTopic,
              "\"ent_cat\":\"diagnostic\",\"val_tpl\":\"{{ value_json.power_profile }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "binary_sensor", "battery_calibrated", "Battery Calibrated", stateTopic,
              "\"ent_cat\":\"diagnostic\",\"pl_on\":\"true\",\"pl_off\":\"false\",\"val_tpl\":\"{{ 'true' if value_json.battery_calibrated else 'false' }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "firmware_version", "Firmware Version", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"val_tpl\":\"{{ value_json.firmware_version }}\",");
    addEntity(cfg, outEntities, maxCount, idx, "sensor", "charging_status", "Charging Status", diagTopic,
              "\"ent_cat\":\"diagnostic\",\"val_tpl\":\"{{ value_json.charging_status }}\",");

    if (cfg.includeAutonomyEntity) {
        addEntity(cfg, outEntities, maxCount, idx, "sensor", "estimated_battery_autonomy", "Estimated Battery Autonomy", diagTopic,
                  "\"ent_cat\":\"diagnostic\",\"dev_cla\":\"duration\",\"unit_of_meas\":\"d\",\"val_tpl\":\"{{ value_json.estimated_battery_autonomy }}\",");
    }

    // Controls
    char extra[256];
    snprintf(extra, sizeof(extra), "\"cmd_t\":\"%s/refresh\",\"pl_prs\":\"PRESS\",", cmdBase);
    addEntity(cfg, outEntities, maxCount, idx, "button", "refresh", "Refresh Display", nullptr, extra);

    snprintf(extra, sizeof(extra), "\"cmd_t\":\"%s/sync_time\",\"pl_prs\":\"PRESS\",", cmdBase);
    addEntity(cfg, outEntities, maxCount, idx, "button", "sync_time", "Synchronize Time", nullptr, extra);

    snprintf(extra, sizeof(extra), "\"cmd_t\":\"%s/measure\",\"pl_prs\":\"PRESS\",", cmdBase);
    addEntity(cfg, outEntities, maxCount, idx, "button", "measure", "Measure Sensors", nullptr, extra);

    snprintf(extra, sizeof(extra),
             "\"cmd_t\":\"%s/power_profile\",\"ops\":[\"clock_priority\",\"performance\",\"balanced\",\"maximum_battery\"],\"val_tpl\":\"{{ value_json.power_profile }}\",",
             cmdBase);
    addEntity(cfg, outEntities, maxCount, idx, "select", "power_profile", "Power Profile", stateTopic, extra);

    snprintf(extra, sizeof(extra),
             "\"cmd_t\":\"%s/clock_format\",\"ops\":[\"12h\",\"24h\"],\"val_tpl\":\"{{ value_json.clock_format }}\",",
             cmdBase);
    addEntity(cfg, outEntities, maxCount, idx, "select", "clock_format", "Clock Format", stateTopic, extra);

    return idx;
}

}  // namespace HaDiscovery
