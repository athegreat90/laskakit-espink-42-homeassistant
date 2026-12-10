# Deployment & Network Guide

## Standard Commands

```powershell
# 1. Install pinned ESP32 core (3.3.13) and libraries
pwsh -File scripts/setup-arduino.ps1

# 2. Inspect environment, dependencies, and USB COM ports
pwsh -File scripts/diagnose-environment.ps1

# 3. Generate local gitignored firmware/ESPink42/config.h
pwsh -File scripts/configure-firmware.ps1

# 4. Dry-run build verification (no flashing)
pwsh -File scripts/deploy-firmware.ps1 -AutoDetect -DryRun

# 5. Build and flash production Dashboard
pwsh -File scripts/deploy-firmware.ps1 -AutoDetect
```

## Non-Interactive Configuration (CI / Automation)

`configure-firmware.ps1 -NonInteractive` reads secrets from environment variables (`ESPINK_WIFI_SSID`, `ESPINK_WIFI_PASSWORD`, `ESPINK_MQTT_HOST`, `ESPINK_MQTT_PORT`, `ESPINK_MQTT_USERNAME`, `ESPINK_MQTT_PASSWORD`) so passwords never appear on the command line or in shell history.

## UniFi IoT VLAN Requirements

- **Band:** Connect to a **2.4 GHz** SSID (ESP32-S3 does not support 5 GHz). Disable band steering / Minimum RSSI kicks if association retries occur.
- **Local Services Only:** No internet access is required for MQTT. If internet is isolated on your IoT VLAN:
  - Allow **UDP 53** (local DNS) if using hostnames for MQTT/NTP.
  - Allow **UDP 123** to a local gateway/router NTP server (set `NTP_SERVER_PRIMARY` to your local NTP IP) or upstream NTP.
  - Allow **TCP 1883** (or **8883** for TLS) from the ESPink-4.2 IP to your Mosquitto broker.

## Flash & Bootloader Recovery

- Routine uploads preserve NVS settings (`EraseFlash=none`). Full flash erasure requires explicit `-EraseAll` confirmation.
- If upload fails to sync, hold **BOOT**, tap **RESET**, release **BOOT**, and re-run `deploy-firmware.ps1`.
