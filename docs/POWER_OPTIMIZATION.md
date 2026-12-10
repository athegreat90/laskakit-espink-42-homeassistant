# Power Optimization & Battery Autonomy

## Deep-Sleep & Back-Powering Prevention

Before calling `esp_deep_sleep_start()`, `PowerManager::isolatePeripheralsBeforeSleep()` and `Jd79668Driver::endBusAndPower()`:
1. Disconnect and disable Wi-Fi (`WIFI_OFF`).
2. Power off the JD79668 (`0x02`) and enter display deep sleep (`0x07 0xA5`).
3. End SPI and drive `MOSI`, `SCK`, `CS`, `DC`, and `RST` LOW so ESD protection diodes cannot back-power the panel or SHT40.
4. Set `GPIO47` LOW and lock it with `gpio_hold_en()` + `gpio_deep_sleep_hold_en()`.

## Nordic Power Profiler Kit II (PPK2) Measurement Procedure

*(Theoretical estimates are clearly tagged `THEORETICAL_ASSUMPTION` in [battery-autonomy.csv](battery-autonomy.csv). Replace with real measurements before claiming hardware-verified battery life.)*

1. Set PPK2 to **Source Meter Mode** (3.90 V) connected to the ESPink-4.2 battery JST connector (USB-C unplugged).
2. Capture and integrate (`consumed_mAh = sum(mA * s) / 3600`) for each isolated phase:
   - Deep-sleep floor (60 s window)
   - Boot + RTC + GPIO9 ADC sampling
   - SHT40 single-shot measurement
   - Wi-Fi association (cold scan vs RTC-cached BSSID/channel) + SNTP + MQTT QoS 1 session
   - Standard ~20 s refresh (and validated ~12 s fast refresh if enabled)
   - Full coalesced wake cycle
3. Export measured averages into a JSON file and regenerate the CSV report:
   ```powershell
   python scripts/calculate-autonomy.py --measurements ppk2_measured.json
   ```

## Theoretical Autonomy Comparison (Derating = 0.85)

See [docs/battery-autonomy.csv](battery-autonomy.csv) for full breakdown across 1200, 3000, and 6000 mAh cells:
- `clock_priority` (5 min screen, 3 min sensor, 15 min MQTT): ~28.2 d (1200 mAh) / ~70.5 d (3000 mAh) / ~141.1 d (6000 mAh) *(theoretical)*
- `balanced` (15 min screen, 5 min sensor, 15 min MQTT): ~55.9 d (1200 mAh) / ~139.9 d (3000 mAh) / ~279.7 d (6000 mAh) *(theoretical)*
- `maximum_battery` (60 min screen, 15 min sensor, 30 min MQTT): ~147.4 d (1200 mAh) / ~368.4 d (3000 mAh) / ~736.8 d (6000 mAh) *(theoretical)*

## Future Enhancement

If an external or newer-revision `MAX17048` I2C fuel gauge is verified at `0x36`, it can optionally supplement the `GPIO9` ADC voltage-based SoC lookup without altering the core scheduler.
