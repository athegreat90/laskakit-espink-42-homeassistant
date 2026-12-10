#!/usr/bin/env python3
"""
Battery Autonomy & Energy Budget Calculator for LaskaKit ESPink-4.2 (GDEM042F52).

Explicitly distinguishes theoretical assumptions (SOURCE=THEORETICAL_ASSUMPTION)
from hardware-measured Nordic PPK2 values (SOURCE=MEASURED_PPK2 when supplied via JSON).
Avoids double-counting overlapping wake operations by modelling coalesced wake cycles.
"""
from __future__ import annotations

import argparse
import csv
import json
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_OUT = REPO_ROOT / "docs" / "battery-autonomy.csv"

# Theoretical baseline component energies (clearly flagged as unmeasured assumptions until PPK2 run)
DEFAULT_MODEL = {
    "source": "THEORETICAL_ASSUMPTION",
    "deep_sleep_ma": 0.020,       # ~20 uA (16 uA ESPink-4.2 spec + minor margin)
    "boot_base_mah": 0.008,       # Boot + RTC + ADC (~250ms @ ~45 mA + overhead)
    "sht40_mah": 0.0002,          # ~10 ms active I2C + sensor
    "wifi_mqtt_mah": 0.075,       # ~3s @ ~90 mA average (cached BSSID/ch + QoS 1)
    "ntp_extra_mah": 0.015,       # Additional ~0.6s during scheduled NTP wake
    "epd_standard_mah": 0.085,    # ~20s full refresh (ESP32-S3 + JD79668 charge pump)
    "epd_fast_mah": 0.052,        # ~12s validated fast refresh (only if enabled)
    "derating_factor": 0.85,      # Usable LiPo capacity factor (cutoff 3.35V + temp/aging)
}

SAFE_PROFILES = [
    {"name": "clock_priority",  "screen_s": 300,  "sensor_s": 180, "mqtt_s": 900,  "battery_s": 1800, "ntp_s": 21600},
    {"name": "performance",     "screen_s": 300,  "sensor_s": 60,  "mqtt_s": 300,  "battery_s": 900,  "ntp_s": 21600},
    {"name": "balanced",        "screen_s": 900,  "sensor_s": 300, "mqtt_s": 900,  "battery_s": 1800, "ntp_s": 43200},
    {"name": "maximum_battery", "screen_s": 3600, "sensor_s": 900, "mqtt_s": 1800, "battery_s": 3600, "ntp_s": 86400},
]

CAPACITIES_MAH = [1200, 3000, 6000]


def estimate_daily_mah(profile: dict, model: dict, use_fast_refresh: bool = False) -> dict:
    day_s = 86400.0
    screen_wakes = day_s / profile["screen_s"]
    sensor_wakes = day_s / profile["sensor_s"]
    mqtt_wakes = day_s / profile["mqtt_s"]
    ntp_wakes = day_s / profile["ntp_s"]

    # Estimate unique wake count without double-counting coalesced cycles:
    # sensor_s divides screen_s and mqtt_s in most profiles; unique wakes ~ max(screen_wakes, sensor_wakes)
    unique_wakes = max(screen_wakes, sensor_wakes, mqtt_wakes)

    epd_per_refresh = model["epd_fast_mah"] if use_fast_refresh else model["epd_standard_mah"]

    sleep_mah = (model["deep_sleep_ma"] * day_s) / 3600.0
    boot_mah = unique_wakes * model["boot_base_mah"]
    sensor_mah = sensor_wakes * model["sht40_mah"]
    net_mah = mqtt_wakes * model["wifi_mqtt_mah"] + ntp_wakes * model["ntp_extra_mah"]
    display_mah = screen_wakes * epd_per_refresh
    total_mah = sleep_mah + boot_mah + sensor_mah + net_mah + display_mah

    return {
        "unique_wakes_per_day": round(unique_wakes, 1),
        "sleep_mah": round(sleep_mah, 3),
        "boot_mah": round(boot_mah, 3),
        "sensor_mah": round(sensor_mah, 3),
        "net_mah": round(net_mah, 3),
        "display_mah": round(display_mah, 3),
        "daily_total_mah": round(total_mah, 3),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description="Calculate ESPink-4.2 battery autonomy CSV report.")
    parser.add_argument("--measurements", type=Path, help="Optional JSON file with PPK2 measured energy values.")
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT, help="Output CSV path.")
    parser.add_argument("--fast-refresh", action="store_true", help="Use validated 12s fast refresh energy instead of 20s standard.")
    args = parser.parse_args()

    model = dict(DEFAULT_MODEL)
    if args.measurements:
        override = json.loads(args.measurements.read_text(encoding="utf-8"))
        model.update(override)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    rows = []
    for prof in SAFE_PROFILES:
        budget = estimate_daily_mah(prof, model, use_fast_refresh=args.fast_refresh)
        for cap in CAPACITIES_MAH:
            usable = cap * model["derating_factor"]
            runtime_days = usable / budget["daily_total_mah"]
            rows.append({
                "source": model["source"],
                "profile": prof["name"],
                "refresh_mode": "fast_12s" if args.fast_refresh else "standard_20s",
                "screen_interval_s": prof["screen_s"],
                "battery_mah": cap,
                "derating_factor": model["derating_factor"],
                "usable_mah": round(usable, 1),
                **budget,
                "estimated_runtime_days": round(runtime_days, 1),
            })

    fieldnames = list(rows[0].keys())
    with args.out.open("w", newline="", encoding="utf-8") as fh:
        writer = csv.DictWriter(fh, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)

    print(f"Wrote {len(rows)} autonomy rows ({model['source']}) to {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
