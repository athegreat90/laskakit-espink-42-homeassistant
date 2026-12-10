# LaskaKit ESPink-4.2 Four-Colour Smart Clock & Home Assistant Dashboard
Branch: `feature/espink42-smart-clock` | Delivery: `ask-on-risk` | Test runners: `g++ -std=c++17` (host C++), `Pester v5` (PowerShell), `arduino-cli` (`esp32:esp32@3.3.13`), `generate-preview.py --check`

## Specs
- S1: Repository at `C:\Users\alexa\Documents\GitRepo\laskakit-espink-42-homeassistant`, base on `main`, all implementation on `feature/espink42-smart-clock`. Never push/merge/create remotes or flash physical hardware without explicit authorization.
- S2: Pin-verified hardware profile (`firmware/ESPink42/pin_config.h`) for LaskaKit ESPink-4.2 v3.1 candidate GPIOs (MOSI=11, SCK=12, CS=10, DC=48, RST=45, BUSY=38, PWR_EN=47 active HIGH, SDA=42, SCL=2, BAT_ADC=9 ratio 1.769388, buttons 39/40/41, EXT_WAKE=-1), plus `VerifyHardware` & `HelloDisplay` diagnostic targets.
- S3: Toolchain & PowerShell 7 automation (`dependencies.psd1`, `common.ps1`, `setup-arduino.ps1`, `configure-firmware.ps1`, `build-firmware.ps1`, `deploy-firmware.ps1`, `diagnose-environment.ps1`, `monitor-firmware.ps1`) + Pester v5 tests; secrets gitignored, atomic `config.h` generation, `git check-ignore` verified, dummy-config offline preview builds.
- S4: Native `GDEM042F52` / `JD79668` 4-colour driver (`Jd79668Driver` + 30,000-byte 2bpp `Canvas4C`, NO `GxEPD2` HX8717 substitution), local Roboto fonts (`assets/fonts/` + LICENSE), shared `layout_spec.json`, `DashboardRenderer`, and `generate-preview.py` producing all 16 required 400x300 PNG previews with clipping checks.
- S5: Clock & Calendar (`h:mm AM/PM` default, 24h optional, `12:00 AM`/`12:00 PM`, EN/ES localization, dynamic 4-digit year, leap years, Feb 29, Dec 31->Jan 1, `Europe/Madrid` `CET-1CEST,M3.5.0,M10.5.0/3`), SNTP sync + RTC drift tracking, predictive & conservative refresh scheduling, `OperatingProfiles`, and unbypassable `RefreshSafetyGate` (`MIN_REST_AFTER_COMPLETION_S=180`, conservative default `300s`, `0-40C` window, `ALLOW_EXPERIMENTAL_1MIN_REFRESH=0`, `FAST_REFRESH_ENABLED=false`).
- S6: SHT40 single-shot CRC-validated sensor + hysteresis/thresholds + `BatteryManager` (`GPIO9` `analogReadMilliVolts`, settle, discard 4, 24-sample trimmed mean, pre-Wi-Fi/display, LiPo LUT + hysteresis + voltage protection, `charging=unknown`) + `BatteryCalibration` target + `calibrate-battery.ps1`.
- S7: UniFi-optimized 2.4 GHz `WifiManager` (RTC BSSID/ch cache, fallback, backoff), native `esp_mqtt_client` QoS 1 with `PUBACK` wait & optional TLS CA check, HA MQTT Discovery (sensors, diagnostics, buttons, selects, ISO 8601 UTC timestamps, no sleep LWT offline), TTL-bounded `CommandQueue`, `homeassistant/{dashboard,automations}.yaml`.
- S8: `PowerManager` (deep sleep, `GPIO47` + pin isolation, RTC CRC32 state, `EventScheduler` coalescing), `ESPink42.ino` orchestration, `calculate-autonomy.py` + `docs/battery-autonomy.csv`.
- S9: Host C++17 unit tests (`tests/cpp/`), CI/CD workflows (`.github/workflows/{ci,release}.yml`, `dependabot.yml`), `security/firmware_inventory.py`, `release/prepare-release.py`, and all 12 documentation files (`README.md`, `MEMORY.md`, `CHANGELOG.md`, `docs/*.md`), with all 4 firmware targets compiling cleanly.

## Tasks
- T1 [S1,S2] (inline): Initialize repository on `main`, branch `feature/espink42-smart-clock`, create `pin_config.h` — `in_progress`
- T2 [S2,S3] (inline): Toolchain manifest `dependencies.psd1`, `common.ps1`, `setup-arduino.ps1`, `diagnose-environment.ps1`, `VerifyHardware`, `HelloDisplay` — `pending`
- T3 [S3] (inline): `config.example.h`, `configure-firmware.ps1`, `build-firmware.ps1`, `deploy-firmware.ps1`, `monitor-firmware.ps1`, Pester v5 tests — `pending`
- T4 [S4] (inline): Native `Jd79668Driver`, `Canvas4C`, local Roboto fonts, `layout_spec.json`, `DashboardLayout`/`DashboardRenderer`, `generate-preview.py` + 16 PNGs — `pending`
- T5 [S5] (inline): `CalendarFormatter`, `TimeManager`, `PredictiveScheduler`, `RefreshSafetyGate`, `OperatingProfiles` — `pending`
- T6 [S6] (inline): `EnvEvaluator`, `Sht40Sensor`, `BatteryEstimator`, `BatteryManager`, `BatteryCalibration`, `calibrate-battery.ps1` — `pending`
- T7 [S7] (inline): `BackoffPolicy`, `WifiManager`, `MqttPayloadBuilder`, `HaDiscovery`, `CommandQueue`, `MqttManager`, `homeassistant/*.yaml` — `pending`
- T8 [S8] (inline): `RtcState`, `EventScheduler`, `PowerManager`, `ESPink42.ino`, `calculate-autonomy.py` + CSV — `pending`
- T9 [S9] (inline): Host C++17 tests, CI/CD, security/release scripts, 12 documentation files, full build & test sweep — `pending`

## Log
- L1 (2026-12-10): User approved the 25-section implementation plan for LaskaKit ESPink-4.2 Four-Colour Smart Clock and Home Assistant Environmental Dashboard (Phases 1-9 only; stop before Phase 10 physical flashing).
- L2 (2026-12-10): Repo initialized at `C:\Users\alexa\Documents\GitRepo\laskakit-espink-42-homeassistant` on `main` (commit `9b830ef`), branched `feature/espink42-smart-clock`. Note: `pwsh.exe` is WindowsApps AppX (blocked in sandbox, must run with `BypassSandbox: true`); local Python lacks Pillow; no local `g++`/`cmake` on PATH.
