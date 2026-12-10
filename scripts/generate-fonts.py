#!/usr/bin/env python3
"""
Generates compact 1-bit Adafruit_GFX font headers from local SIL-OFL TTF fonts.
Covers ASCII (0x20..0x7E) and Latin-1 Spanish/symbol characters (0xB0 degree,
0xC0..0xFF accented letters). No antialiasing: crisp 1-bit thresholded glyphs.
"""
from pathlib import Path
import json
from PIL import Image, ImageDraw, ImageFont

REPO_ROOT = Path(__file__).resolve().parent.parent
SPEC_PATH = REPO_ROOT / "assets" / "layout_spec.json"
FONTS_DIR = REPO_ROOT / "assets" / "fonts"
OUT_DIR = REPO_ROOT / "firmware" / "ESPink42" / "src" / "display" / "fonts"

# Keep Latin-1 range 0x20..0xFF, populating printable ASCII + degree + Spanish accents
ACTIVE_CODEPOINTS = set(range(0x20, 0x7F)) | {
    0xB0,  # °
    0xC1, 0xC9, 0xCD, 0xD1, 0xD3, 0xDA, 0xDC,  # Á É Í Ñ Ó Ú Ü
    0xE1, 0xE9, 0xED, 0xF1, 0xF3, 0xFA, 0xFC,  # á é í ñ ó ú ü
}


def render_gfx_font(ttf_path: Path, size_px: int, symbol: str, header_path: Path) -> None:
    font = ImageFont.truetype(str(ttf_path), size_px)
    ascent, descent = font.getmetrics()
    y_advance = max(size_px + 2, ascent + descent + 2)

    bitmap_bytes: list[int] = []
    glyphs: list[tuple[int, int, int, int, int, int]] = []

    first_cp = 0x20
    last_cp = 0xFC  # ü

    for cp in range(first_cp, last_cp + 1):
        if cp not in ACTIVE_CODEPOINTS:
            glyphs.append((len(bitmap_bytes), 0, 0, 0, 0, 0))
            continue

        ch = chr(cp)
        bbox = font.getbbox(ch, anchor="ls")
        adv = int(round(font.getlength(ch)))
        if bbox is None or cp == 0x20:
            glyphs.append((len(bitmap_bytes), 0, 0, max(adv, size_px // 3), 0, 0))
            continue

        left, top, right, bottom = bbox
        w = max(0, right - left)
        h = max(0, bottom - top)
        if w == 0 or h == 0:
            glyphs.append((len(bitmap_bytes), 0, 0, max(adv, 1), 0, 0))
            continue

        img = Image.new("L", (w, h), 0)
        draw = ImageDraw.Draw(img)
        draw.text((-left, -top), ch, fill=255, font=font, anchor="ls")

        offset = len(bitmap_bytes)
        bit = 0
        acc = 0
        for y in range(h):
            for x in range(w):
                if img.getpixel((x, y)) >= 128:
                    acc |= (1 << (7 - bit))
                bit += 1
                if bit == 8:
                    bitmap_bytes.append(acc)
                    acc = 0
                    bit = 0
        if bit > 0:
            bitmap_bytes.append(acc)

        glyphs.append((offset, w, h, max(adv, w + 1), left, top))

    lines = [
        "#pragma once",
        "#include <stdint.h>",
        "#include <gfxfont.h>",
        "",
        f"// Generated from {ttf_path.name} @ {size_px}px (1-bit, no antialiasing)",
        f"static const uint8_t {symbol}Bitmaps[] PROGMEM = {{",
    ]

    for i in range(0, len(bitmap_bytes), 16):
        chunk = ", ".join(f"0x{b:02X}" for b in bitmap_bytes[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    lines.append("")
    lines.append(f"static const GFXglyph {symbol}Glyphs[] PROGMEM = {{")
    for idx, g in enumerate(glyphs):
        cp = first_cp + idx
        label = chr(cp) if (0x20 <= cp < 0x7F and cp not in (0x5C,)) else f"0x{cp:02X}"
        lines.append(f"    {{ {g[0]:5d}, {g[1]:3d}, {g[2]:3d}, {g[3]:3d}, {g[4]:4d}, {g[5]:4d} }}, // {label}")
    lines.append("};")
    lines.append("")
    lines.append(f"static const GFXfont {symbol} PROGMEM = {{")
    lines.append(f"    (uint8_t *){symbol}Bitmaps,")
    lines.append(f"    (GFXglyph *){symbol}Glyphs,")
    lines.append(f"    0x{first_cp:02X}, 0x{last_cp:02X}, {y_advance}")
    lines.append("};")
    lines.append("")

    header_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"Generated {header_path.name}: {len(bitmap_bytes)} bitmap bytes")


def main() -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    spec = json.loads(SPEC_PATH.read_text(encoding="utf-8"))
    for role, cfg in spec["fonts"].items():
        ttf = FONTS_DIR / cfg["file"]
        hdr = OUT_DIR / cfg["gfx_header"]
        render_gfx_font(ttf, int(cfg["size_px"]), cfg["gfx_symbol"], hdr)


if __name__ == "__main__":
    main()
