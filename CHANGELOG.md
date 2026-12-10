# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.1.0] - 2026-12-10

### Added
- Native Good Display `GDEM042F52` (`JD79668`) 4-colour SPI driver and 30,000-byte 2bpp `Canvas4C` `Adafruit_GFX` framebuffer.
- 400×300 four-colour landscape dashboard layout with SIL-OFL fonts (Spanish accents + degree symbol) and 16 verified PNG previews (`scripts/generate-preview.py`).
- 12-hour AM/PM clock (optional 24h), EN/ES full calendar with dynamic 4-digit year, leap years, `Europe/Madrid` POSIX DST, SNTP sync with RTC drift tracking, predictive boundary scheduler, and unbypassable `RefreshSafetyGate`.
- Sensirion SHT40 single-shot CRC-validated telemetry with hysteresis/thresholds and `BatteryManager` (GPIO9 trimmed-mean ADC, 12-point LiPo SoC LUT, voltage cutoff protection, `BatteryCalibration` target, and `scripts/calibrate-battery.ps1`).
- UniFi-optimized Wi-Fi manager (RTC BSSID/channel/IP cache + backoff), genuine ESP-IDF `esp_mqtt_client` QoS 1 (`PUBACK` verified) with Home Assistant Discovery, TTL-bounded commands, and `homeassistant/{dashboard,automations}.yaml`.
- Event-coalesced deep-sleep `PowerManager`, CRC32-validated `RtcState`, and theoretical battery autonomy CSV calculator (`scripts/calculate-autonomy.py`).
- Complete PowerShell 7 toolchain (`setup-arduino.ps1`, `configure-firmware.ps1`, `build-firmware.ps1`, `deploy-firmware.ps1`, `diagnose-environment.ps1`, `monitor-firmware.ps1`), Pester/PowerShell tests, host C++17 unit tests, OSV inventory checker, and GitHub Actions CI/CD.
