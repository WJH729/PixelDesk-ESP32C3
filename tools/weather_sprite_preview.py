"""Validate and preview the exact pixel frames in include/WeatherSprites.h.

This reads the firmware's hand-drawn art without compiling firmware or touching
the board. Usage: python tools/weather_sprite_preview.py [--check-only]
"""

import argparse
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "include" / "WeatherSprites.h"


def load_sprites():
    source = HEADER.read_text(encoding="utf-8")
    palette = {
        symbol: int(rgb, 16)
        for symbol, rgb in re.findall(r"\{'(.)',\s*0x([0-9A-Fa-f]{6})\}", source)
    }
    blocks = re.findall(
        r'\{"([A-Z]+)",\s*(\d+),\s*\{(.*?)\}\}', source, re.DOTALL
    )
    expected_labels = [
        "SUN", "FAIR", "CLOUD", "FOG", "DRIZL", "RAIN", "SNOW", "STORM", "HAIL", "WAIT"
    ]
    assert [block[0] for block in blocks] == expected_labels, "Missing/reordered sprites"
    sprites = []
    for label, interval, body in blocks:
        rows = re.findall(r'"([^"\n]+)"', body)
        assert len(rows) == 32, (label, "must contain four 8-row frames")
        assert all(len(row) == 8 for row in rows), (label, "row width must be 8")
        assert set("".join(rows)) <= palette.keys(), (label, "unknown palette symbol")
        frames = [rows[i:i + 8] for i in range(0, 32, 8)]
        assert len({tuple(frame) for frame in frames}) == 4, (label, "duplicate frame")
        assert 0 < int(interval) <= 1000, (label, "invalid frame interval")
        assert len(label) <= 5, (label, "label does not fit")
        for frame in frames:
            assert len(set("".join(frame)) - {"."}) >= 3, (label, "needs color variation")
        sprites.append({"label": label, "interval": int(interval), "frames": frames})
    assert "row < 8" in source and "col < 8" in source
    assert "target.drawPixel(x + col, y + row" in source
    assert not re.search(r"\b(?:delay|malloc|calloc|realloc|new)\s*\(", source)
    print(f"PASS: {len(sprites)} sprites, 40 distinct frames, all 8 x 8, 3+ colors per frame")
    return sprites, palette


def rgb565_preview(rgb):
    # Expand the actual 5/6/5-bit channels again, matching the firmware palette.
    r, g, b = (rgb >> 19) & 31, (rgb >> 10) & 63, (rgb >> 3) & 31
    return ((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))


def render(sprites, palette):
    from PIL import Image, ImageDraw, ImageFont

    font = ImageFont.load_default(size=18)
    small = ImageFont.load_default(size=13)
    palette = {key: rgb565_preview(rgb) for key, rgb in palette.items()}
    bg, fg, muted = "#111927", "#ECF4FF", "#A2B7D2"
    scale, pad, label_width, row_height = 12, 24, 172, 120

    def pixels(draw, frame, left, top):
        draw.rounded_rectangle((left - 6, top - 6, left + 8 * scale + 5,
                                top + 8 * scale + 5), radius=8, fill="#050B12")
        for y, row in enumerate(frame):
            for x, symbol in enumerate(row):
                if symbol != ".":
                    px, py = left + x * scale, top + y * scale
                    draw.rectangle((px + 1, py + 1, px + scale - 2, py + scale - 2),
                                   fill=palette[symbol])

    sheet = Image.new("RGB", (pad * 2 + label_width + row_height * 4,
                              88 + len(sprites) * row_height), bg)
    draw = ImageDraw.Draw(sheet)
    draw.text((pad, 16), "PixelDesk / animated weather / 8 x 8", font=font, fill=fg)
    draw.text((pad, 45), "Hand-drawn firmware pixels - four frames per condition", font=small, fill=muted)
    for i, sprite in enumerate(sprites):
        top = 88 + i * row_height
        draw.text((pad, top + 22), sprite["label"], font=font, fill=fg)
        draw.text((pad, top + 49), f'{sprite["interval"]} ms / frame', font=small, fill=muted)
        for j, frame in enumerate(sprite["frames"]):
            pixels(draw, frame, pad + label_width + j * row_height, top)
    png = ROOT / "weather-sprites-preview.png"
    sheet.save(png)

    frames = []
    for now in range(0, 4800, 60):
        frame = Image.new("RGB", (736, 338), bg)
        draw = ImageDraw.Draw(frame)
        draw.text((24, 16), "PixelDesk / animated weather", font=font, fill=fg)
        for i, sprite in enumerate(sprites):
            left = 24 + (i % 5) * 144
            top = 62 + (i // 5) * 138
            art = sprite["frames"][(now // sprite["interval"]) % 4]
            pixels(draw, art, left, top)
            draw.text((left + 2, top + 102), sprite["label"], font=small, fill=fg)
        frames.append(frame)
    gif = ROOT / "weather-sprites-preview.gif"
    frames[0].save(gif, save_all=True, append_images=frames[1:], duration=60, loop=0,
                   optimize=False, disposal=2)
    print(png)
    print(gif)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check-only", action="store_true")
    args = parser.parse_args()
    art, colors = load_sprites()
    if not args.check_only:
        render(art, colors)
