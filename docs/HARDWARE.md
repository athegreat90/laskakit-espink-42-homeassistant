# Hardware Compatibility Matrix & Validation Procedures

## 1. Compatibility Matrix

| Subsystem | Specification | Status | Source | Required Physical Checks & Limitations |
|---|---|---|---|---|
| **PCB & MCU** | LaskaKit ESPink-4.2 v3.1, ESP32-S3-N16R8 (16 MB Flash, 8 MB OPI PSRAM) | **Provisional** | LaskaKit `Version.md` | Inspect silkscreen (`v3.1` vs `v3.0`); confirm flash & PSRAM via `VerifyHardware`. |
| **Display Panel** | Good Display `GDEM042F52`, 4.2", 400×300, 4-colour (B/W/Y/R) | **Verified** | Good Display #564 | 0–40 °C operating range; no sub-zero refresh; no partial refresh; ~20 s std / ~12 s fast (25 °C). |
| **Display IC** | Fitipower `JD79668` (`JD79668AA`) | **Verified** | Good Display #564 | Not supported by `GxEPD2` `v1.6.9`. Verify BUSY active level and 2bpp colour codes via `HelloDisplay`. |
| **Peripheral Power** | `GPIO47` high-side switch (active HIGH) | **Verified (v3.x)** | LaskaKit ESPink-42 | Never cut `GPIO47` while BUSY is active; isolate SPI/I2C before sleep to reach ~16 µA. |
| **I2C / SHT40** | `SDA=GPIO42`, `SCL=GPIO2`, SHT40 (`0x44`/`0x45`) | **Provisional** | LaskaKit docs | Some boards have SHT40 onboard; others on µŠup. Verify via `VerifyHardware` I2C scan (`GPIO47=HIGH`). |
| **Battery ADC** | `GPIO9`, candidate divider ratio `1.769388` | **Provisional** | LaskaKit v3.x docs | Some ESPink revisions use `MAX17048` (`0x36`). Verify `0x36` absence and calibrate against multimeter. |
| **User Buttons** | `GPIO39` (UP), `GPIO40` (PUSH), `GPIO41` (DOWN) | **Verified (v3.x)** | LaskaKit docs | **Limitation:** Non-RTC GPIOs on ESP32-S3 (`RTC_GPIO` is `0..21` only) — cannot wake from deep sleep. |
| **Charger STAT** | USB-C LiPo charger (no verified STAT GPIO) | **Unresolved** | Schematic check needed | Firmware reports charging as `unknown`. |
| **USB Interface** | USB-C (`COM5 VID=0x1A86 PID=0x55D4` observed locally) | **Provisional** | Local host scan | Confirm whether board uses CH9102/CH340 bridge vs native ESP32-S3 CDC (`303A:1001`). |

## 2. GPIO Mapping (`firmware/ESPink42/pin_config.h`)

| Function | GPIO | Legacy v2.x (DO NOT USE) | Notes |
|---|---:|---:|---|
| Display MOSI | `11` | 23 | SPI MOSI |
| Display SCK | `12` | 18 | SPI Clock |
| Display CS | `10` | 5 | SPI Chip Select |
| Display DC | `48` | 17 | Data/Command |
| Display RESET | `45` | 16 | Active LOW reset |
| Display BUSY | `38` | 4 | Active LOW busy (`JD79668`) |
| Peripheral Power | `47` | 47 | Active HIGH (`gpio_hold_en` LOW in sleep) |
| I2C SDA / SCL | `42` / `2` | — | µŠup & SHT40 bus |
| Battery ADC | `9` | — | `ADC_11db`, 12-bit, trimmed mean |
| Buttons UP/PUSH/DOWN | `39` / `40` / `41` | 39 / 40 / 41 | Wake-safe polling only (not deep-sleep wake) |
| External Wake Button | `-1` *(unassigned)* | — | Optional external button on free `GPIO0..21` |

## 3. Hardware-in-the-Loop (HIL) Validation Checklist

*(None of these physical tests have been executed yet. Complete and record results honestly before unattended deployment.)*

1. **Confirm PCB revision:** Visually inspect silkscreen for `ESPink-4.2 v3.1` and `ESP32-S3-N16R8`.
2. **Check GPIO & I2C mapping:** Flash `Hardware` target (`deploy-firmware.ps1 -AutoDetect -Target Hardware -Monitor`); confirm flash=16 MB, PSRAM=8 MB, `SHT40` at `0x44`/`0x45` only when `GPIO47=HIGH`, and `0x36` absent.
3. **Render all four colours:** Flash `Hello` target; visually confirm quadrants match `WHITE`, `BLACK`, `YELLOW`, `RED` labels (adjust `Color4C` codes in `Canvas4C.h` only if swapped).
4. **Standard refresh:** Confirm full ~20 s refresh completes cleanly without ghosting or tearing.
5. **BUSY pin handling:** Confirm serial log reports realistic `busyMs` (~15,000–25,000 ms) rather than `0 ms` or `35,000 ms` timeout.
6. **Refresh duration measurement:** Record `totalDurationMs` at ~22 °C and ~15 °C to verify predictive EWMA seed.
7. **Verified fast refresh (optional):** Only if panel datasheet & visual inspection confirm clean colour fidelity, test `FAST_REFRESH_ENABLED true` on `Hello`/bench build and compare contrast vs standard mode.
8. **Minimum refresh interval:** Confirm 180 s post-completion rest / 300 s cycle produces zero image retention across 20+ cycles.
9. **Repeated-refresh image quality:** Inspect white background neutrality and yellow/red saturation after 24 hours.
10. **Predictive timing accuracy:** Compare displayed minute change vs reference NTP clock (`refresh_timing_error` sensor in Home Assistant, target within ±3 s).
11. **Battery voltage calibration:** Follow [docs/BATTERY_CALIBRATION.md](BATTERY_CALIBRATION.md) with USB unplugged.
12. **Battery voltage sag:** Record `CAL_POST_REFRESH` delta mV and confirm resting vs refresh-loaded sag stays safe.
13. **Deep-sleep current:** Measure with Nordic PPK2 in series with LiPo battery (target ~16–25 µA with `GPIO47=LOW` and pin isolation).
14. **Complete wake-cycle energy:** Measure boot + SHT40 + Wi-Fi/MQTT + refresh mJ with PPK2 and feed into `scripts/calculate-autonomy.py --measurements`.
15. **SHT40 heating bias:** Compare SHT40 temperature over 24 h against a calibrated reference hygrometer/thermometer.
16. **Wi-Fi outage recovery:** Block IoT SSID/AP for 1 hour; verify clock & display continue updating locally and recover on AP return without boot loops.
17. **MQTT outage recovery:** Stop broker for 1 hour; verify pending telemetry retries and Home Assistant updates upon broker recovery.
18. **Cold boot without valid time:** Boot with network disabled; verify display explicitly renders `TIME UNSYNC` / `--:--` without fabricating time.
19. **Year rollover & DST:** Verify local clock across midnight Dec 31 -> Jan 1 and DST boundaries (covered in unit tests; spot-check live).
20. **Long-running stability:** Complete a continuous 72-hour battery-powered soak test monitoring RSSI, free heap, `refresh_timing_error`, and battery slope in Home Assistant.
