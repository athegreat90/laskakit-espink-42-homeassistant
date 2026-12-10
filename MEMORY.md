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

1. **MCU & Flash/PSRAM**: `ESP32-S3 (QFN56) rev v0.2`, 16 MB quad flash, MAC `28:84:85:ba:f2:7c`, device ID `espink42_baf27c`. `esptool` reports `Embedded PSRAM 8MB (AP_3v3)`; `VerifyHardware` reported `PSRAM found: NO` under `PSRAM=opi` (`Free heap: 342416 bytes`), which is safe because all buffers use static internal SRAM.
2. **Switched Power (`GPIO47`) & I2C (`SDA=42, SCL=2`)**: Verified `GPIO47=LOW` yields 0 I2C devices and `GPIO47=HIGH` detects **`0x44` (`SHT40`)** with **`0x36` (`MAX17048`) absent** — confirming the `GPIO9` voltage divider (`2296.2 mV` / `4.063 V` on USB).
3. **GDEM042F52 / JD79668 Bring-Up (`HelloDisplay`)**: `BUSY` idle HIGH (`1`) / active LOW (`0`) confirmed. Standard full refresh completed cleanly with `ok=true timedOut=false busyMs=15441 totalMs=15874`.
4. **Buttons (`GPIO39, 40, 41`)**: Idle HIGH (`1`); non-RTC GPIOs cannot wake ESP32-S3 from deep sleep (`RTC_GPIO` is `GPIO0..21` only).
5. **No verified charger STAT pin**: Charging state is reported explicitly as `unknown` rather than guessed from voltage.

## Driver & Protocol Decisions

- **Display driver (`Jd79668Driver`)**: Upstream `GxEPD2` (`v1.6.9`) supports `GDEY0420F51` (HX8717), NOT `GDEM042F52` (`JD79668`). Implemented native `Jd79668Driver` + 30,000-byte 2bpp `Canvas4C` (static SRAM buffer, no PSRAM deep-sleep reliance).
- **Display safety**: `RefreshSafetyGate` enforces `180 s` post-completion rest, `300 s` conservative start-to-start default, `1.0–39.0 °C` operating gate, and compile-time disabled `REALTIME_EXPERIMENTAL`.
- **Fonts**: Selected SIL-OFL `AtkinsonHyperlegible` + `BarlowCondensed-SemiBold` (1-bit thresholded `GFXfont` headers with `°` and Spanish accents `ÁÉÍÓÚÜÑáéíóúüñ`) for high 1-bit contrast across a room.
- **MQTT QoS 1**: Uses native ESP-IDF `<mqtt_client.h>` awaiting `MQTT_EVENT_PUBLISHED` (`PUBACK`), avoiding third-party QoS 0 wrappers.

## Key Commands

```powershell
pwsh -NoProfile -File scripts/diagnose-environment.ps1
pwsh -NoProfile -File scripts/build-firmware.ps1 -Target Hardware
pwsh -NoProfile -File scripts/build-firmware.ps1 -Target Dashboard -OfflinePreview
pwsh -NoProfile -File tests/powershell/Run-Tests.ps1
python scripts/generate-preview.py --check
python scripts/calculate-autonomy.py
```
