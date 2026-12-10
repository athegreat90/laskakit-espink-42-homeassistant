# Hardware Compatibility Matrix & Validation Procedures

## 1. Compatibility Matrix

| Subsystem | Specification | Status | Source | Required Physical Checks & Limitations |
|---|---|---|---|---|
| **MCU & Flash** | ESP32-S3 (QFN56) rev v0.2, 16 MB quad flash, MAC `28:84:85:ba:f2:7c` | **Verified** | `esptool` & `VerifyHardware` | `PSRAM found: NO` under `PSRAM=opi` (`esptool` notes `Embedded PSRAM 8MB (AP_3v3)`); firmware uses static SRAM only (`Free heap: 342416 B`). |
| **Display Panel** | Good Display `GDEM042F52`, 4.2", 400×300, 4-colour (B/W/Y/R) | **Verified** | Good Display #564 + `HelloDisplay` | 0–40 °C operating range; no sub-zero refresh; no partial refresh; ~15.9 s full refresh measured (`busyMs=15441`). |
| **Display IC** | Fitipower `JD79668` (`JD79668AA`) | **Verified** | Good Display #564 + `HelloDisplay` + photo | BUSY idle HIGH (`1`), active LOW (`0`) verified (`busyMs=15441`, `timedOut=false`). Visual 4-colour quadrants (`00=Black, 01=White, 10=Yellow, 11=Red`) verified on physical panel. |
| **Peripheral Power** | `GPIO47` high-side switch (active HIGH) | **Verified** | `VerifyHardware` + PCB silkscreen | `GPIO47=LOW` → 0 I2C devices; `GPIO47=HIGH` → `0x44` detected. Silkscreen: `IO47->HIGH to ON 3.3V`. |
| **I2C / SHT40** | `SDA=GPIO42`, `SCL=GPIO2`, onboard SHT40 at `0x44` | **Verified** | `VerifyHardware` + PCB silkscreen | Onboard SHT40 responded at `0x44` when `GPIO47=HIGH`. |
| **Battery ADC** | `GPIO9`, divider ratio `1.769388`, 1-pt cal `gain=1.020713f` | **Verified (1-pt cal)** | `BatteryCalibration` + AS-118D DMM | `0x36` (`MAX17048`) absent. Resting USB-unplugged: AS-118D `4.069 V` vs `2253.00 mV` (`3.9864 V` raw) → `gain=1.020713f, offset=0.0f`. |
| **User Buttons** | `GPIO39` (UP), `GPIO40` (PUSH), `GPIO41` (DOWN) | **Verified idle** | `VerifyHardware` | Idle HIGH (`1`). Non-RTC GPIOs (`RTC_GPIO` is `0..21` only) — cannot wake from deep sleep. |
| **Charger STAT** | USB-C LiPo charger (no verified STAT GPIO) | **Unresolved** | Schematic check needed | Firmware reports charging as `unknown`. |
| **USB Interface** | USB-C via QinHeng CH9102 (`COM5`, `VID=0x1A86 PID=0x55D4`) | **Verified** | Local host + serial test | Uses UART0 (`CDCOnBoot=default`). |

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

*(Items 1–5 and 11 are physically verified, along with live Dashboard custom-CA TLS MQTT + 24-entity Home Assistant Discovery; remaining HIL/PPK2 items are pending multi-day/bench measurements.)*

1. **Confirm PCB revision:** **VERIFIED** — PCB silkscreen confirms `ESP32-S3-WROOM-1 MCN16R8`, `GDEM042F52`, onboard `SHT40`, `IO9 DevideRatio: 1.769`, `IO47 -> HIGH to ON 3.3V`.
2. **Check GPIO & I2C mapping:** **VERIFIED** (`VerifyHardware`) — 16 MB flash, `GPIO47=HIGH` detects `SHT40` at `0x44`, `0x36` absent. (`PSRAM found: NO` under `PSRAM=opi`; firmware uses static internal SRAM.)
3. **Render all four colours:** **VERIFIED** (`HelloDisplay` photo) — `00`=Black, `01`=White, `10`=Yellow, `11`=Red rendered accurately in 400×300 upright landscape.
4. **Standard refresh:** **VERIFIED** — crisp full refresh with zero ghosting or tearing.
5. **BUSY pin handling:** **VERIFIED** — `busyMs=15441`, `totalMs=15874`, `timedOut=false`.
6. **Refresh duration measurement:** Record `totalDurationMs` at ~22 °C and ~15 °C to verify predictive EWMA seed.
7. **Verified fast refresh (optional):** Only if panel datasheet & visual inspection confirm clean colour fidelity, test `FAST_REFRESH_ENABLED true` on `Hello`/bench build and compare contrast vs standard mode.
8. **Minimum refresh interval:** Confirm 180 s post-completion rest / 300 s cycle produces zero image retention across 20+ cycles.
9. **Repeated-refresh image quality:** Inspect white background neutrality and yellow/red saturation after 24 hours.
10. **Predictive timing accuracy:** Compare displayed minute change vs reference NTP clock (`refresh_timing_error` sensor in Home Assistant, target within ±3 s).
11. **Battery voltage calibration:** **VERIFIED (1-point resting)** — USB-C unplugged: Aicevoos AS-118D `4.069 V DC` vs `BatteryCalibration` `2253.00 mV` (`3.9864 V` raw) → `BATTERY_CALIBRATION_GAIN = 1.020713f`, `BATTERY_CALIBRATION_OFFSET = 0.0f`. *(Optional second point at ~3.65 V later refines offset.)*
12. **Battery voltage sag:** Record `CAL_POST_REFRESH` delta mV and confirm resting vs refresh-loaded sag stays safe.
13. **Deep-sleep current:** Measure with Nordic PPK2 in series with LiPo battery (target ~16–25 µA with `GPIO47=LOW` and pin isolation).
14. **Complete wake-cycle energy:** Measure boot + SHT40 + Wi-Fi/MQTT + refresh mJ with PPK2 and feed into `scripts/calculate-autonomy.py --measurements`.
15. **SHT40 heating bias:** Compare SHT40 temperature over 24 h against a calibrated reference hygrometer/thermometer.
16. **Wi-Fi outage recovery:** Block IoT SSID/AP for 1 hour; verify clock & display continue updating locally and recover on AP return without boot loops.
17. **MQTT outage recovery:** Stop broker for 1 hour; verify pending telemetry retries and Home Assistant updates upon broker recovery.
18. **Cold boot without valid time:** Boot with network disabled; verify display explicitly renders `TIME UNSYNC` / `--:--` without fabricating time.
19. **Year rollover & DST:** Verify local clock across midnight Dec 31 -> Jan 1 and DST boundaries (covered in unit tests; spot-check live).
20. **Long-running stability:** Complete a continuous 72-hour battery-powered soak test monitoring RSSI, free heap, `refresh_timing_error`, and battery slope in Home Assistant.
