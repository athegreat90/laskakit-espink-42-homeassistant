# Engineering Memory & Architecture Decisions

*(Maintainer reference only — never store Wi-Fi/MQTT credentials or secrets here.)*

## Validated Toolchain & Build Decisions

- **Arduino CLI `1.6.0` + `esp32:esp32@3.3.13`**: Chosen over `4.0.0` (ESP-IDF 6.1.1 breaking API changes) and PlatformIO (Arduino CLI matches `ai-watch-firmware` and is already installed locally).
- **Verified ESP32-S3 FQBN**: `esp32:esp32:esp32s3:CDCOnBoot=default,CPUFreq=160,FlashMode=qio,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,UploadSpeed=921600,USBMode=hwcdc`.
  - `PartitionScheme=app3M_fat9M_16MB` verified via `arduino-cli board details` (`default_16MB` does not exist in core 3.3.13).
  - `CDCOnBoot=default` verified on physical board (`COM5`, QinHeng CH9102 `VID=0x1A86 PID=0x55D4` uses UART0 for `Serial`).
- **Arduino CLI header isolation**: `build-firmware.ps1` uses `build.defines=-I<repo>/firmware/ESPink42 -DFW_VERSION_RAW=<ver>` because `compiler.cpp.extra_flags` is skipped during Arduino CLI library discovery. Sibling sketches include `"espink_pins.h"` to avoid shadowing from any global `Mylibrary/pin_config.h`.
- **Host C++17 & Pester local note**: Local Windows host has `pwsh 7.7.0`, `Pester 3.4.0` (PowerShell fallback runner in `tests/powershell/Run-Tests.ps1`), and no host x64 `g++` on PATH; GitHub Actions (`ubuntu-24.04`) runs native `g++ -std=c++17` and Pester v5.

## Hardware Findings (Physically Verified 2026-12-10 on `COM5`)

1. **MCU & PCB Silkscreen**: `ESP32-S3-WROOM-1 MCN16R8` (`ESP32-S3 rev v0.2`), 16 MB quad flash, MAC `28:84:85:ba:f2:7c`, device ID `espink42_baf27c`. PCB silkscreen confirms `GDEM042F52`, onboard `SHT40`, `IO9 DevideRatio: 1.769`, `IO47 -> HIGH to ON 3.3V`, `IO39/40/41 Pressed -> LOW`. `esptool` reports `Embedded PSRAM 8MB (AP_3v3)`; `VerifyHardware` reported `PSRAM found: NO` under `PSRAM=opi` (`Free heap: 342416 bytes`), safe because all buffers use static internal SRAM.
2. **Switched Power (`GPIO47`) & I2C (`SDA=42, SCL=2`)**: Verified `GPIO47=LOW` yields 0 I2C devices and `GPIO47=HIGH` detects **`0x44` (`SHT40`)** with **`0x36` (`MAX17048`) absent**.
3. **GDEM042F52 / JD79668 Bring-Up (`HelloDisplay`)**: `BUSY` idle HIGH (`1`) / active LOW (`0`) confirmed; standard full refresh completed cleanly (`ok=true timedOut=false busyMs=15441 totalMs=15874`). Visually verified photo confirms upright 400×300 landscape and exact 4-colour codes (`00`=Black, `01`=White, `10`=Yellow, `11`=Red).
4. **Resting Battery Calibration (USB-C unplugged)**: Aicevoos AS-118D `DCV = 4.069 V` vs `ADC GPIO9 = 2253.00 mV` (`RAW VBAT = 3.9864 V`, `-82.6 mV` uncalibrated error) → **`BATTERY_CALIBRATION_GAIN = 1.020713f`**, **`BATTERY_CALIBRATION_OFFSET = 0.0f`**.
5. **Buttons (`GPIO39, 40, 41`)**: Idle HIGH (`1`), active LOW; non-RTC GPIOs cannot wake ESP32-S3 from deep sleep (`RTC_GPIO` is `GPIO0..21` only).
6. **No verified charger STAT pin**: Charging state is reported explicitly as `unknown` rather than guessed from voltage.

## Driver & Protocol Decisions

- **Display driver (`Jd79668Driver`)**: Upstream `GxEPD2` (`v1.6.9`) supports `GDEY0420F51` (HX8717), NOT `GDEM042F52` (`JD79668`). Implemented native `Jd79668Driver` + 30,000-byte 2bpp `Canvas4C` (static SRAM buffer, no PSRAM deep-sleep reliance).
- **Display safety**: `RefreshSafetyGate` enforces `180 s` post-completion rest, `300 s` conservative start-to-start default, `1.0–39.0 °C` operating gate, and compile-time disabled `REALTIME_EXPERIMENTAL`. Daytime fast refresh (`FAST_REFRESH_START_HOUR=6` to `FAST_REFRESH_END_HOUR=22` local time) automatically pairs with overnight `standard` full-waveform conditioning (`22:00–06:00` and `Maintenance24h`).
- **Fonts**: Selected SIL-OFL `AtkinsonHyperlegible` + `BarlowCondensed-SemiBold` (1-bit thresholded `GFXfont` headers with `°` and Spanish accents `ÁÉÍÓÚÜÑáéíóúüñ`) for high 1-bit contrast across a room.
- **MQTT QoS 1 & Custom TLS CA**: Uses native ESP-IDF `<mqtt_client.h>` awaiting `MQTT_EVENT_PUBLISHED` (`PUBACK`). Private Mosquitto CA (`192.168.68.85:8883`) verified on hardware with gitignored `firmware/ESPink42/ca_cert.h` (`MQTT_TLS_USE_CUSTOM_CA true`), rendering `MQTT OK` on the panel and registering all 24 Home Assistant Discovery entities live.
- **SNTP & RTC Deep-Sleep Fixes**:
  - `sntp_get_sync_status()` resets to `SNTP_SYNC_STATUS_RESET` immediately after returning `SNTP_SYNC_STATUS_COMPLETED` once (`esp_sntp.h`); `TimeManager::syncNtp` now captures the status once inside the poll loop so `lastNtpSyncUtcSec` populates cleanly.
  - `gRtc.monotonicEpochBaseSec` must be updated *before* `RtcState::stamp(gRtc)` prior to `PowerManager::enterDeepSleep(safeSleepSec)` so RTC CRC32 stays valid across deep sleep wakes (`lastDisplayUpdateUtcSec`, `lastRefreshDurationMs`, `ewmaLatencyMs`, `wifiCache`, `discoveryPublished`).

## Key Commands

```powershell
pwsh -NoProfile -File scripts/diagnose-environment.ps1
pwsh -NoProfile -File scripts/build-firmware.ps1 -Target Hardware
pwsh -NoProfile -File scripts/build-firmware.ps1 -Target Dashboard -OfflinePreview
pwsh -NoProfile -File tests/powershell/Run-Tests.ps1
python scripts/generate-preview.py --check
python scripts/calculate-autonomy.py
```
