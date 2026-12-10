# Home Assistant Integration

## MQTT Topic Structure

Device identifier is derived deterministically from the ESP32-S3 STA eFuse MAC (`espink42_<last6hex>`):

- `homelab/espink42/<device_id>/state` *(retained, QoS 1)*
- `homelab/espink42/<device_id>/diagnostics` *(retained, QoS 1)*
- `homelab/espink42/<device_id>/command/{refresh,sync_time,measure,power_profile,clock_format}`
- `homeassistant/<component>/<device_id>/<object_id>/config` *(retained Discovery, QoS 1)*

## Availability & QoS 1 Policy

- Every telemetry publication uses native ESP-IDF `esp_mqtt_client_publish(..., qos=1, retain=1)` and waits for `MQTT_EVENT_PUBLISHED` (`PUBACK`) before sleeping.
- **No LWT `offline` payload:** Deep-sleeping battery devices are expected to disconnect between cycles; marking them `unavailable` creates false alerts. Freshness is tracked via ISO 8601 UTC timestamp entities and the stale-telemetry automation.
- Discovery is published on cold boot, firmware version change, or when `homeassistant/status` emits `"online"`.

## Deferred Commands

Commands received while awake (or queued with a non-retained/broker-buffered session) accept plain strings (`PRESS`, `12h`, `balanced`) or TTL-bounded JSON envelopes:

```json
{"id":"cmd-101","ts":1796894100,"ttl_s":900,"value":"PRESS"}
```

Expired commands (`now - ts > ttl_s`) and duplicate `id`s are discarded. Never publish retained `PRESS` messages to one-shot action topics.

## Dashboard & Automations

Copy [homeassistant/dashboard.yaml](../homeassistant/dashboard.yaml) and [homeassistant/automations.yaml](../homeassistant/automations.yaml) manually into your Home Assistant instance and replace `notify.YOUR_NOTIFY_SERVICE` with your real notification entity.
