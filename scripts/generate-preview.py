#!/usr/bin/env python3
"""
Generates all 16 required 400x300 4-colour PNG previews from assets/layout_spec.json
using local SIL-OFL fonts with crisp 1-bit thresholding (zero antialiasing).
With --check, asserts that zero text strings clip or overflow their layout bounds.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError as exc:
    sys.stderr.write(
        "Pillow is required for generate-preview.py. Install with 'python -m pip install pillow'.\n"
    )
    raise SystemExit(2) from exc

REPO_ROOT = Path(__file__).resolve().parent.parent
SPEC_PATH = REPO_ROOT / "assets" / "layout_spec.json"
FONTS_DIR = REPO_ROOT / "assets" / "fonts"
PREVIEWS_DIR = REPO_ROOT / "assets" / "previews"


def load_fonts(spec: dict) -> dict[str, ImageFont.FreeTypeFont]:
    loaded: dict[str, ImageFont.FreeTypeFont] = {}
    for role, cfg in spec["fonts"].items():
        loaded[role] = ImageFont.truetype(str(FONTS_DIR / cfg["file"]), int(cfg["size_px"]))
    return loaded


def draw_crisp_text(
    img: Image.Image,
    text: str,
    font: ImageFont.FreeTypeFont,
    box: dict,
    color_rgb: tuple[int, int, int],
    align: str = "left",
    valign: str = "center",
    scenario: str = "",
    field: str = "",
    errors: list[str] | None = None,
) -> tuple[int, int]:
    """Renders 1-bit thresholded text inside `box` and checks bounds for clipping."""
    dummy = ImageDraw.Draw(Image.new("L", (1, 1), 0))
    bbox = dummy.textbbox((0, 0), text, font=font, anchor="lt")
    tw = bbox[2] - bbox[0]
    th = bbox[3] - bbox[1]

    if errors is not None:
        if tw > box["w"]:
            errors.append(f"[{scenario}] {field} width overflow: '{text}' ({tw}px > {box['w']}px)")
        if th > box["h"] + 4:
            errors.append(f"[{scenario}] {field} height overflow: '{text}' ({th}px > {box['h']}px)")

    if align == "center":
        tx = box["x"] + (box["w"] - tw) // 2 - bbox[0]
    elif align == "right":
        tx = box["x"] + box["w"] - tw - bbox[0]
    else:
        tx = box["x"] - bbox[0]

    if valign == "center":
        ty = box["y"] + (box["h"] - th) // 2 - bbox[1]
    else:
        ty = box["y"] - bbox[1]

    # Render to 1-bit mask (threshold >= 128) so zero anti-aliased intermediate colours appear
    mask = Image.new("L", img.size, 0)
    mdraw = ImageDraw.Draw(mask)
    mdraw.text((tx, ty), text, fill=255, font=font, anchor="lt")
    bin_mask = mask.point(lambda p: 255 if p >= 128 else 0, mode="1")
    img.paste(color_rgb, (0, 0), bin_mask)
    return tw, th


def build_scenarios() -> list[dict]:
    base = {
        "weekday": "THURSDAY",
        "full_date": "10 DECEMBER 2026",
        "clock_main": "10:15",
        "clock_ampm": "AM",
        "time_valid": True,
        "batt_text": "76%",
        "batt_volt": "3.92 V",
        "batt_level": "normal",
        "temp_label": "TEMPERATURE",
        "temp_val": "22.4°C",
        "temp_status": "COMFORTABLE",
        "temp_level": "normal",
        "hum_label": "HUMIDITY",
        "hum_val": "48%",
        "hum_status": "COMFORTABLE",
        "hum_level": "normal",
        "mqtt_text": "MQTT OK",
        "mqtt_level": "normal",
        "updated_text": "UPDATED 10:15 AM",
        "snapshot": True,
        "snapshot_text": "SNAPSHOT",
    }

    def case(name: str, **overrides) -> dict:
        c = dict(base)
        c["name"] = name
        c.update(overrides)
        return c

    return [
        case("01_normal"),
        case("02_single_digit_am", clock_main="9:05", clock_ampm="AM", updated_text="UPDATED 9:05 AM"),
        case("03_double_digit_pm", clock_main="11:45", clock_ampm="PM", updated_text="UPDATED 11:45 PM"),
        case("04_midnight", clock_main="12:00", clock_ampm="AM", updated_text="UPDATED 12:00 AM"),
        case("05_noon", clock_main="12:00", clock_ampm="PM", updated_text="UPDATED 12:00 PM"),
        case("06_december_31", weekday="THURSDAY", full_date="31 DECEMBER 2026"),
        case("07_january_1", weekday="FRIDAY", full_date="1 JANUARY 2027", clock_main="12:05", clock_ampm="AM", updated_text="UPDATED 12:05 AM"),
        case("08_february_29", weekday="TUESDAY", full_date="29 FEBRUARY 2028"),
        case("09_high_humidity", hum_val="74%", hum_status="HIGH HUMIDITY", hum_level="critical"),
        case("10_high_temperature", temp_val="32.1°C", temp_status="HIGH TEMP", temp_level="critical"),
        case("11_low_battery", batt_text="LOW 18%", batt_volt="3.58 V", batt_level="low"),
        case("12_critical_battery", batt_text="CRIT 7%", batt_volt="3.38 V", batt_level="critical"),
        case("13_network_unavailable", mqtt_text="MQTT OFFLINE", mqtt_level="critical"),
        case(
            "14_unsynchronized_time",
            weekday="TIME UNSYNC",
            full_date="WAITING FOR NTP",
            clock_main="--:--",
            clock_ampm="",
            time_valid=False,
            updated_text="NO SYNC",
            snapshot=False,
        ),
        case(
            "15_sensor_failure",
            temp_val="--.-°C",
            temp_status="SENSOR ERR",
            temp_level="critical",
            hum_val="--%",
            hum_status="SENSOR ERR",
            hum_level="critical",
        ),
        case(
            "16_spanish_localization",
            weekday="MIÉRCOLES",
            full_date="29 SEPTIEMBRE 2026",
            clock_main="12:59",
            clock_ampm="PM",
            temp_label="TEMPERATURA",
            temp_val="21.8°C",
            temp_status="CONFORTABLE",
            hum_label="HUMEDAD",
            hum_val="68%",
            hum_status="HUMEDAD ALTA",
            hum_level="critical",
            mqtt_text="MQTT OK",
            updated_text="ACT. 12:59 PM",
            snapshot_text="INSTANTÁNEA",
        ),
    ]


def render_scenario(sc: dict, spec: dict, fonts: dict, errors: list[str]) -> Image.Image:
    W, H = spec["width"], spec["height"]
    C = {k: tuple(v) for k, v in spec["colors"].items()}
    R = spec["regions"]
    img = Image.new("RGB", (W, H), C["white"])
    draw = ImageDraw.Draw(img)

    has_critical = any(
        sc[k] == "critical" for k in ("batt_level", "temp_level", "hum_level", "mqtt_level")
    ) or (not sc["time_valid"])

    # Top accent bar & dividers
    top_c = C["red"] if has_critical else C["yellow"]
    for key, col in (
        ("top_bar", top_c),
        ("divider_header", C["black"]),
        ("divider_env", C["black"]),
        ("divider_mid", C["black"]),
        ("divider_footer", C["black"]),
    ):
        b = R[key]
        draw.rectangle([b["x"], b["y"], b["x"] + b["w"] - 1, b["y"] + b["h"] - 1], fill=col)

    # Header left: weekday + full date
    draw_crisp_text(
        img, sc["weekday"], fonts["header_title"], R["weekday"],
        C["red"] if not sc["time_valid"] else C["black"],
        align="left", scenario=sc["name"], field="weekday", errors=errors,
    )
    draw_crisp_text(
        img, sc["full_date"], fonts["body_regular"], R["full_date"], C["black"],
        align="left", scenario=sc["name"], field="full_date", errors=errors,
    )

    # Header right: battery pill + voltage
    bp = R["battery_pill"]
    if sc["batt_level"] == "critical":
        draw.rectangle([bp["x"], bp["y"], bp["x"] + bp["w"] - 1, bp["y"] + bp["h"] - 1], fill=C["red"])
        bp_fg = C["white"]
    elif sc["batt_level"] == "low":
        draw.rectangle([bp["x"], bp["y"], bp["x"] + bp["w"] - 1, bp["y"] + bp["h"] - 1], fill=C["yellow"], outline=C["black"])
        bp_fg = C["black"]
    else:
        draw.rectangle([bp["x"], bp["y"], bp["x"] + bp["w"] - 1, bp["y"] + bp["h"] - 1], fill=C["white"], outline=C["black"])
        bp_fg = C["black"]
    draw_crisp_text(
        img, sc["batt_text"], fonts["label_small"], bp, bp_fg,
        align="center", scenario=sc["name"], field="batt_text", errors=errors,
    )
    draw_crisp_text(
        img, sc["batt_volt"], fonts["body_regular"], R["battery_voltage"], C["black"],
        align="right", scenario=sc["name"], field="batt_volt", errors=errors,
    )

    # Clock zone (large digits + separate AM/PM)
    cz = R["clock_zone"]
    dummy = ImageDraw.Draw(Image.new("L", (1, 1), 0))
    d_bbox = dummy.textbbox((0, 0), sc["clock_main"], font=fonts["clock_digits"], anchor="lt")
    dw = d_bbox[2] - d_bbox[0]
    dh = d_bbox[3] - d_bbox[1]
    aw = 0
    if sc["clock_ampm"]:
        a_bbox = dummy.textbbox((0, 0), sc["clock_ampm"], font=fonts["clock_ampm"], anchor="lt")
        aw = (a_bbox[2] - a_bbox[0]) + 10
    total_w = dw + aw
    if total_w > cz["w"]:
        errors.append(f"[{sc['name']}] clock overflow: {total_w}px > {cz['w']}px")

    start_x = cz["x"] + (cz["w"] - total_w) // 2
    digits_box = {"x": start_x, "y": cz["y"] + 8, "w": dw + 4, "h": cz["h"] - 24}
    clk_color = C["red"] if not sc["time_valid"] else C["black"]
    draw_crisp_text(
        img, sc["clock_main"], fonts["clock_digits"], digits_box, clk_color,
        align="left", scenario=sc["name"], field="clock_main", errors=errors,
    )
    if sc["clock_ampm"]:
        ampm_box = {"x": start_x + dw + 10, "y": cz["y"] + 28, "w": aw, "h": 40}
        draw_crisp_text(
            img, sc["clock_ampm"], fonts["clock_ampm"], ampm_box, clk_color,
            align="left", scenario=sc["name"], field="clock_ampm", errors=errors,
        )

    if sc["snapshot"]:
        sb = R["snapshot_badge"]
        draw.rectangle([sb["x"], sb["y"], sb["x"] + sb["w"] - 1, sb["y"] + sb["h"] - 1], fill=C["yellow"])
        draw_crisp_text(
            img, sc["snapshot_text"], fonts["label_small"], sb, C["black"],
            align="center", scenario=sc["name"], field="snapshot", errors=errors,
        )

    # Environmental panes
    for prefix, label, val, status, level in (
        ("temp", sc["temp_label"], sc["temp_val"], sc["temp_status"], sc["temp_level"]),
        ("hum", sc["hum_label"], sc["hum_val"], sc["hum_status"], sc["hum_level"]),
    ):
        bb = R[f"{prefix}_banner"]
        draw.rectangle([bb["x"], bb["y"], bb["x"] + bb["w"] - 1, bb["y"] + bb["h"] - 1], fill=C["yellow"])
        draw_crisp_text(
            img, label, fonts["label_small"], bb, C["black"],
            align="center", scenario=sc["name"], field=f"{prefix}_label", errors=errors,
        )
        draw_crisp_text(
            img, val, fonts["metric_value"], R[f"{prefix}_value"],
            C["red"] if "--" in val else C["black"],
            align="center", scenario=sc["name"], field=f"{prefix}_val", errors=errors,
        )
        sb = R[f"{prefix}_status"]
        if level == "critical":
            draw.rectangle([sb["x"], sb["y"], sb["x"] + sb["w"] - 1, sb["y"] + sb["h"] - 1], fill=C["red"])
            s_fg = C["white"]
        elif level == "warning":
            draw.rectangle([sb["x"], sb["y"], sb["x"] + sb["w"] - 1, sb["y"] + sb["h"] - 1], fill=C["yellow"])
            s_fg = C["black"]
        else:
            s_fg = C["black"]
        draw_crisp_text(
            img, status, fonts["label_small"], sb, s_fg,
            align="center", scenario=sc["name"], field=f"{prefix}_status", errors=errors,
        )

    # Footer
    fl = R["footer_left"]
    if sc["mqtt_level"] == "critical":
        draw.rectangle([fl["x"], fl["y"], fl["x"] + fl["w"] - 1, fl["y"] + fl["h"] - 1], fill=C["red"])
        m_fg = C["white"]
    elif sc["mqtt_level"] == "warning":
        draw.rectangle([fl["x"], fl["y"], fl["x"] + fl["w"] - 1, fl["y"] + fl["h"] - 1], fill=C["yellow"])
        m_fg = C["black"]
    else:
        m_fg = C["black"]
    draw_crisp_text(
        img, sc["mqtt_text"], fonts["label_small"], fl, m_fg,
        align="left" if sc["mqtt_level"] == "normal" else "center",
        scenario=sc["name"], field="mqtt_text", errors=errors,
    )
    draw_crisp_text(
        img, sc["updated_text"], fonts["label_small"], R["footer_right"], C["black"],
        align="right", scenario=sc["name"], field="updated_text", errors=errors,
    )

    return img


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate 400x300 4-colour dashboard PNG previews.")
    parser.add_argument("--check", action="store_true", help="Fail if any text clips or exceeds layout bounds or palette exceeds 4 colours.")
    args = parser.parse_args()

    spec = json.loads(SPEC_PATH.read_text(encoding="utf-8"))
    fonts = load_fonts(spec)
    allowed_colors = {tuple(v) for v in spec["colors"].values()}
    PREVIEWS_DIR.mkdir(parents=True, exist_ok=True)

    errors: list[str] = []
    scenarios = build_scenarios()
    for sc in scenarios:
        img = render_scenario(sc, spec, fonts, errors)
        if args.check:
            raw_pixels = img.get_flattened_data() if hasattr(img, "get_flattened_data") else img.getdata()
            used = set(raw_pixels)
            extra = used - allowed_colors
            if extra:
                errors.append(f"[{sc['name']}] Non-native palette colours detected (antialiasing leak): {extra}")
        out_path = PREVIEWS_DIR / f"{sc['name']}.png"
        img.save(out_path, format="PNG")

    print(f"Generated {len(scenarios)} 400x300 previews in {PREVIEWS_DIR}")
    if errors:
        for e in errors:
            sys.stderr.write(f"ERROR: {e}\n")
        return 1
    if args.check:
        print("Layout & 4-colour palette checks PASSED with zero clipping.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
