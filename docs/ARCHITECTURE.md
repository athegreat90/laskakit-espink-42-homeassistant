# Firmware Architecture

## High-Level Wake Cycle

```mermaid
flowchart TD
    Wake["Deep-Sleep Wake (Timer / Reset)"] --> RTC["RtcState (Magic + Version + CRC32)"]
    RTC --> Sched["EventScheduler (Coalesced Deadlines)"]
    Sched --> Bat["1. BatteryManager (GPIO9 Trimmed Mean)"]
    Bat --> Sht["2. Sht40Sensor (GPIO47 HIGH, Single-Shot + CRC)"]
    Sht --> Net["3. WifiManager (BSSID/Ch Cache) -> TimeManager (SNTP) -> MqttManager (QoS 1 PUBACK)"]
    Net --> Gate["4. RefreshSafetyGate + PredictiveScheduler"]
    Gate --> Disp["DashboardRenderer -> Canvas4C (30 KB) -> Jd79668Driver"]
    Disp --> Sleep["5. PowerManager (GPIO47 LOW + Hold + Deep Sleep)"]
```

## Module Separation (Host-Testable Core vs ESP32 HAL)

All deterministic logic has **zero `<Arduino.h>` dependencies** so it compiles and executes directly under host `g++ -std=c++17`:
- `src/core/`: `OperatingProfiles`, `RtcState` (CRC32 integrity).
- `src/time/`: `CalendarFormatter` (Gregorian + POSIX TZ/DST), `PredictiveScheduler` (temperature-aware EWMA).
- `src/power/`: `RefreshSafetyGate` (180 s rest / 300 s default / 0–40 °C / Vbat), `EventScheduler` (15 s coalescing).
- `src/sensors/`: `EnvEvaluator` (hysteresis + significant change).
- `src/battery/`: `BatteryEstimator` (12-point LiPo LUT + hysteresis + cutoff).
- `src/network/`: `BackoffPolicy` (exponential retry cap 60 min).
- `src/mqtt/`: `MqttPayloadBuilder`, `HaDiscovery`, `CommandQueue` (TTL + dedup).
- `src/display/`: `DashboardLayout` (geometry bounds + UTF-8 -> Latin-1).

Hardware adapters (`Jd79668Driver`, `Sht40Sensor`, `BatteryManager`, `WifiManager`, `MqttManager`, `TimeManager`, `PowerManager`) wrap ESP-IDF / Arduino APIs cleanly.

## RTC Memory vs NVS Flash

- **RTC (`RTC_DATA_ATTR`):** Frequently changing state (readings, timestamps, Wi-Fi BSSID/channel/IP cache, EWMA latency, pending flags, retry counter) validated on every wake via magic + version + CRC32. Zero flash wear.
- **NVS (`Preferences`):** Only persistent user preferences (`activeProfile`, `clockFormat12h`) written **only when changed**, plus `last_ref` UTC timestamp for conservative reset cooldown protection.
- **PSRAM:** Never assumed to retain contents across deep sleep; framebuffer is a static 30,000-byte internal SRAM array (`Canvas4C`).
