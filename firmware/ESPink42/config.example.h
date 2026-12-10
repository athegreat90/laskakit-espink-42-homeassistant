#pragma once

/**
 * Public Configuration Template for LaskaKit ESPink-4.2 Smart Clock
 *
 * Copy/generate local firmware/ESPink42/config.h using:
 *   pwsh -File scripts/configure-firmware.ps1
 *
 * SECURITY WARNING:
 * - Never commit firmware/ESPink42/config.h to Git.
 * - Credentials configured here are compiled into the resulting firmware binary.
 * - config.h cannot override compiled display safety limits (RefreshSafetyGate).
 */

// --- Wi-Fi (2.4 GHz UniFi IoT recommended) ---
#define WIFI_SSID "YOUR_2_4_GHZ_WIFI"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define WIFI_CONNECT_TIMEOUT_MS 10000
// TX power in 0.25 dBm steps or Arduino wifi_power_t enum value; 78 = 19.5 dBm (WIFI_POWER_19_5dBm)
#define WIFI_TX_POWER_DBM_QTR 78
#define WIFI_USE_STATIC_IP false
#define WIFI_STATIC_IP "192.168.1.50"
#define WIFI_STATIC_GATEWAY "192.168.1.1"
#define WIFI_STATIC_SUBNET "255.255.255.0"
#define WIFI_STATIC_DNS "192.168.1.1"

// --- MQTT Broker & Home Assistant ---
#define MQTT_HOST "YOUR_MQTT_BROKER"
#define MQTT_PORT 1883
#define MQTT_USERNAME "YOUR_MQTT_USERNAME"
#define MQTT_PASSWORD "YOUR_MQTT_PASSWORD"
#define MQTT_TLS_ENABLED false
// Optional: define MQTT_TLS_USE_CUSTOM_CA true and provide firmware/ESPink42/ca_cert.h (gitignored)
#define MQTT_TLS_USE_CUSTOM_CA false

#define DEVICE_FRIENDLY_NAME "ESPink-4.2 Smart Clock"
#define MQTT_DISCOVERY_PREFIX "homeassistant"
#define MQTT_TOPIC_PREFIX "homelab/espink42"

// --- NTP & Localization ---
#define NTP_SERVER_PRIMARY "pool.ntp.org"
#define NTP_SERVER_SECONDARY "time.cloudflare.com"
#define TIMEZONE_POSIX "CET-1CEST,M3.5.0,M10.5.0/3"
#define CLOCK_FORMAT_12H true
#define DISPLAY_LANGUAGE "en"

// --- Power & Display Scheduling ---
// Valid options: "clock_priority", "performance", "balanced", "maximum_battery"
// ("realtime_experimental" is compile-time blocked unless explicitly proven safe for panel + waveform)
#define DEFAULT_POWER_PROFILE "clock_priority"
#define PREDICTIVE_REFRESH_ENABLED true
// Keep false until GDEM042F52 fast-refresh (~12s) is physically validated on your panel revision
#define FAST_REFRESH_ENABLED false
// Local-time hour window [start, end) for fast refresh (0..23). Outside this window, standard refresh runs.
#define FAST_REFRESH_START_HOUR 6
#define FAST_REFRESH_END_HOUR 22
// Always false in battery deployments; only enable if permanently USB-powered & desired
#define CONNECTED_MODE_ENABLED false

// --- Battery Monitoring & Calibration ---
// Use 0 for unknown capacity (runtime autonomy estimates disabled until configured)
#define BATTERY_CAPACITY_MAH 0
#define BATTERY_DIVIDER_RATIO 1.769388f
#define BATTERY_CALIBRATION_GAIN 1.0f
#define BATTERY_CALIBRATION_OFFSET 0.0f

// --- SHT40 Calibration Offsets ---
#define TEMPERATURE_OFFSET 0.0f
#define HUMIDITY_OFFSET 0.0f

// --- Diagnostic Logging ---
#define PRODUCTION_VERBOSE_SERIAL false
