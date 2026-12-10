# Troubleshooting

| Symptom | Likely Cause | Resolution |
|---|---|---|
| `Serial port not found` / no COM port | Charge-only USB-C cable or missing CH9102/CP2102 driver | Use a data-capable USB-C cable; check `scripts/diagnose-environment.ps1`. |
| Upload fails to connect | Board in deep sleep or not in bootloader | Hold **BOOT**, tap **RESET**, release **BOOT**, then run `deploy-firmware.ps1`. |
| `VerifyHardware` shows no I2C devices | `GPIO47` not enabling rail, or SHT40 not attached to µŠup | Confirm `GPIO47=HIGH` test section in serial log and inspect µŠup cable seating. |
| Display stays blank or `busyMs` hits `35000` | FPC ribbon loose, wrong BUSY polarity, or legacy v2.x pinout | Reseat display flex cable; check `pin_config.h` (`BUSY=38`); verify with `HelloDisplay`. |
| Colours swapped on `HelloDisplay` | JD79668 LUT code order differs on panel batch | Adjust `Color4C` 2-bit values in `firmware/ESPink42/src/display/Canvas4C.h`. |
| `TIME UNSYNC` persists | NTP UDP 123 blocked on IoT VLAN or DNS failed | Allow UDP 123 / point `NTP_SERVER_PRIMARY` to local router NTP IP. |
| `MQTT OFFLINE` with TLS enabled | Self-signed broker CA not trusted | Set `MQTT_TLS_USE_CUSTOM_CA true` and add your broker CA PEM in gitignored `firmware/ESPink42/ca_cert.h`. |
| Battery voltage reads ~4.2 V constantly | USB-C charger connected | Unplug USB-C for resting measurements; calibrate per [docs/BATTERY_CALIBRATION.md](BATTERY_CALIBRATION.md). |
| `Refresh blocked: cooldown_*` | `RefreshSafetyGate` protecting panel (< 180 s rest / < 300 s start-to-start) | Wait for cooldown; safety gate cannot be bypassed by `config.h` or MQTT. |
