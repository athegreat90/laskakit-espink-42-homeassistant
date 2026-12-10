# Display Design & 16 Screen Previews

## Native Four-Colour Palette Rules

`GDEM042F52` renders **only** four native colours (`Black`, `White`, `Yellow`, `Red`) with zero antialiasing:
- **White:** Primary background and negative space.
- **Black:** Large 12h clock (~42% screen height), normal values, dividers, primary text.
- **Yellow:** Top accent bar, section banners (`TEMPERATURE` / `HUMIDITY` with black text for room-distance contrast), `SNAPSHOT` badge, low-battery warning (`<= 20%` or `<= 3.60 V`).
- **Red:** Critical alerts (`<= 10%` or `<= 3.45 V`, temp `< 15 °C` or `> 30 °C`, humidity `< 30%` or `> 65%`, `SENSOR ERR`, `TIME UNSYNC`, `MQTT OFFLINE`). Every warning always pairs colour with explicit text.

## Typography & Licenses

Fonts live in [assets/fonts/](../assets/fonts/) under SIL Open Font License 1.1:
- `BarlowCondensed-SemiBold.ttf` (`88 px` clock digits)
- `AtkinsonHyperlegible-Bold.ttf` & `AtkinsonHyperlegible-Regular.ttf` (distinct `0`/`O` and `1`/`I`/`l`, Spanish accents `ÁÉÍÓÚÜÑáéíóúüñ`, and `°`)

## Generated 400×300 Previews

Regenerate and check clipping/palette compliance with:
```powershell
python scripts/generate-preview.py --check
```

| Scenario | Preview |
|---|---|
| Normal conditions | [01_normal.png](../assets/previews/01_normal.png) |
| Single-digit AM | [02_single_digit_am.png](../assets/previews/02_single_digit_am.png) |
| Double-digit PM | [03_double_digit_pm.png](../assets/previews/03_double_digit_pm.png) |
| Midnight (`12:00 AM`) | [04_midnight.png](../assets/previews/04_midnight.png) |
| Noon (`12:00 PM`) | [05_noon.png](../assets/previews/05_noon.png) |
| December 31 | [06_december_31.png](../assets/previews/06_december_31.png) |
| January 1 | [07_january_1.png](../assets/previews/07_january_1.png) |
| February 29 (Leap Year) | [08_february_29.png](../assets/previews/08_february_29.png) |
| High humidity | [09_high_humidity.png](../assets/previews/09_high_humidity.png) |
| High temperature | [10_high_temperature.png](../assets/previews/10_high_temperature.png) |
| Low battery | [11_low_battery.png](../assets/previews/11_low_battery.png) |
| Critical battery | [12_critical_battery.png](../assets/previews/12_critical_battery.png) |
| Network unavailable | [13_network_unavailable.png](../assets/previews/13_network_unavailable.png) |
| Unsynchronized time | [14_unsynchronized_time.png](../assets/previews/14_unsynchronized_time.png) |
| Sensor failure | [15_sensor_failure.png](../assets/previews/15_sensor_failure.png) |
| Spanish localization | [16_spanish_localization.png](../assets/previews/16_spanish_localization.png) |
