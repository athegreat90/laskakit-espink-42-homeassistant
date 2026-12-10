# Battery Calibration Guide

## Why USB Calibration Is Misleading

Connecting USB-C powers the onboard LiPo charging circuit, elevating battery terminal voltage toward ~4.2 V. Reading `GPIO9` while plugged into USB measures the **charger-influenced voltage**, not the cell's true resting open-circuit voltage.

## Resting Calibration Procedure (Recommended)

1. Flash the calibration target:
   ```powershell
   pwsh -File scripts/deploy-firmware.ps1 -AutoDetect -Target BatteryCalibration
   ```
2. **Unplug USB-C completely** so the board runs solely on the LiPo battery.
3. Tap **RESET**. `BatteryCalibration` samples `GPIO9` (24-sample trimmed mean after 4 discarded readings) **before** refreshing the display, then prints `ADC GPIO9 mV` and `RAW VBAT` onto the e-paper screen.
4. Measure the resting battery terminal voltage with a calibrated digital multimeter (never discharge a LiPo below `3.30 V`).
5. Reconnect USB-C and run the calibration calculator:
   ```powershell
   pwsh -File scripts/calibrate-battery.ps1
   ```
6. Enter the multimeter voltage and the e-paper `RAW VBAT` reading. Repeating at two safe voltages (e.g. ~4.10 V and ~3.65 V) computes both linear `gain` and `offset`; a single point computes `gain` with `offset = 0`.
7. Confirm applying the parameters to `firmware/ESPink42/config.h` and redeploy `Dashboard`.

## Measurement Assumptions

- Integrated ADC measures voltage via candidate divider ratio `1.769388`; it does **not** measure current or consumed mAh.
- Battery capacity (`BATTERY_CAPACITY_MAH`) is used solely for autonomy estimates; it never modifies voltage-to-SoC interpolation.
- Charging status is reported as `unknown` until a hardware charger status pin is verified.
