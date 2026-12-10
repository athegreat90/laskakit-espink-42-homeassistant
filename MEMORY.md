# Engineering Memory & Architecture Decisions

*(Maintainer reference only — never store Wi-Fi/MQTT credentials or secrets here.)*

## Validated Toolchain & Build Decisions

- **Arduino CLI `1.6.0` + `esp32:esp32@3.3.13`**: Chosen over `4.0.0` (ESP-IDF 6.1.1 breaking API changes) and PlatformIO (Arduino CLI matches `ai-watch-firmware` and is already installed locally).
- **Verified ESP32-S3 FQBN**: `esp32:esp32:esp32s3:CDCOnBoot=cdc,CPUFreq=160,FlashMode=qio,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,UploadSpeed=921600,USBMode=hwcdc`.
  - `PartitionScheme=app3M_fat9M_16MB` verified via `arduino-cli board details` (`default_16MB` does not exist in core 3.3.13).
- **Arduino CLI header isolation**: `build-firmware.ps1` uses `build.defines=-I<repo>/firmware/ESPink42 -DFW_VERSION_RAW=<ver>` because `compiler.cpp.extra_flags` is skipped during Arduino CLI library discovery. Sibling sketches include `"espink_pins.h"` to avoid shadowing from any global `Mylibrary/pin_config.h`.
- **Host C++17 & Pester local note**: Local Windows host has `pwsh 7.7.0`, `Pester 3.4.0` (PowerShell fallback runner in `tests/powershell/Run-Tests.ps1`), and no host x64 `g++` on PATH; GitHub Actions (`ubuntu-24.04`) runs native `g++ -std=c++17` and Pester v5.

## Hardware Findings & Conflicts Requiring Physical Check

1. **Legacy v2.x vs v3.x README conflict**: LaskaKit's root README lists classic ESP32 pins (`23, 18, 5, 17, 16, 4`), which are invalid on ESP32-S3. Candidate v3.1 GPIOs (`MOSI=11, SCK=12, CS=10, DC=48, RST=45, BUSY=38, PWR_EN=47, SDA=42, SCL=2, BAT_ADC=9, BTN=39/40/41`) are isolated in `firmware/ESPink42/pin_config.h`.
2. **SHT40 & Battery Divider vs MAX17048**: Some ESPink revisions place SHT40 on µŠup vs onboard, and some revisions use `MAX17048` (`0x36`) instead of the `GPIO9` divider (`1.769388`). Run `VerifyHardware` first.
3. **USB interface observation**: Host diagnostic detected `COM5` with `VID=0x1A86 PID=0x55D4` (QinHeng CH9102 UART bridge). Confirm during Phase 10 whether `CDCOnBoot`/`USBMode` should stay `hwcdc`/`cdc` or switch to UART0.
4. **Non-RTC buttons**: `GPIO39..41` cannot wake ESP32-S3 from deep sleep (`RTC_GPIO` is `GPIO0..21` only).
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
