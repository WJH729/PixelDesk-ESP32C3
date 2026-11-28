"""Render a desktop preview from the firmware's exact sprites and tiny glyphs.

The values are illustrative. This is a layout/animation preview, not a firmware
build or ESP32 runtime test. Run: python tools/weather_card_preview.py
"""
from pathlib import Path
import re
from PIL import Image, ImageDraw, ImageFont
from weather_sprite_preview import load_sprites, rgb565_preview

ROOT = Path(__file__).resolve().parents[1]
ICON_X = 2
DATA_LEFT = ICON_X + 9
assert "width >= 30 ? 2" in (ROOT / "include/Rotation.h").read_text(encoding="utf-8")
sprites, inks = load_sprites()
palette = {k: rgb565_preview(v) for k, v in inks.items()}
font_source = (ROOT / "include/WeatherText.h").read_text(encoding="utf-8")
glyphs = {k: int(v, 2) for k, v in re.findall(r"case '(.)': return 0b([01]{15});", font_source)}
title_source = (ROOT / 'include/ForecastText.h').read_text(encoding='utf-8')
day_glyphs = {name: [int(v, 2) for v in re.findall(r'0b([01]{7})', rows)] for name, rows in
              re.findall(r'constexpr uint8_t (\w+)\[7\] = \{([^}]+)\}', title_source)}
TITLE_MS = int(re.search(r'TITLE_MS = (\d+)', (ROOT / 'include/ForecastLogic.h').read_text(encoding='utf-8'))[1])
assert all(len(rows) == 7 for rows in day_glyphs.values())
for sprite in sprites:
    assert all(c in glyphs for c in sprite["label"])
    assert len(sprite["label"]) * 4 - 1 <= 32 - DATA_LEFT


def caption(pixels, text, color, left=DATA_LEFT):
    available = 32 - left
    x0 = left + max(0, (available - (len(text) * 4 - 1)) // 2)
    color = rgb565_preview(color)
    assert len(text) * 4 - 1 <= available, text
    for i, c in enumerate(text):
        bits = glyphs[c]
        for y in range(5):
            for x in range(3):
                if bits & (1 << (14 - y * 3 - x)):
                    pixels[y + 1][x0 + i * 4 + x] = color


def forecast_title(pixels, tomorrow):
    color = rgb565_preview(0xffc45c if tomorrow else 0x69ffe1)
    for row in pixels:
        row[DATA_LEFT:] = [(0, 0, 0)] * (32 - DATA_LEFT)
    first = day_glyphs['TOMORROW_GLYPH' if tomorrow else 'TODAY_GLYPH']
    left = DATA_LEFT + (32 - DATA_LEFT - 15) // 2
    for y in range(7):
        for x in range(7):
            if first[y] & (1 << (6-x)):
                pixels[y][left+x] = color
            if day_glyphs['DAY_GLYPH'][y] & (1 << (6-x)):
                pixels[y][left+8+x] = color
    pixels[7][DATA_LEFT:] = [color] * (32-DATA_LEFT)
    return pixels


def weather_frame(kind, values, card, now, tomorrow=False):
    pixels = [[(0, 0, 0) for _ in range(32)] for _ in range(8)]
    sprite = sprites[kind]
    art = sprite["frames"][(now // sprite["interval"]) % 4]
    for y, row in enumerate(art):
        for x, ink in enumerate(row):
            pixels[y][x + ICON_X] = palette[ink]
    color = [0x69FFE1, 0xF0D8FF, 0x58B8FF, 0xFF9858][card]
    text = sprite["label"] if card == 1 else f"{values[{0: 0, 2: 1, 3: 2}[card]]}C"
    if card >= 2:
        for y in range(1, 6):
            pixels[y][10 + ICON_X] = rgb565_preview(color)
        tip = 4 if card == 2 else 2
        pixels[tip][9 + ICON_X] = pixels[tip][11 + ICON_X] = rgb565_preview(color)
    caption(pixels, text, color, ICON_X + 13 if card >= 2 else DATA_LEFT)
    if card:
        day_color = rgb565_preview(0xffc45c if tomorrow else 0x69ffe1)
        pixels[7][DATA_LEFT:] = [day_color] * (32-DATA_LEFT)
        phase = now % 3000
        if phase < TITLE_MS:
            forecast_title(pixels, tomorrow)
        elif phase < TITLE_MS + 400:
            old = forecast_title([row[:] for row in pixels], tomorrow)
            pixels = slide_values(old, pixels, (phase - TITLE_MS) * 8 // 400)
    return pixels


def draw_panel(draw, pixels, left, top, scale=12):
    draw.rounded_rectangle((left - 8, top - 8, left + 384 + 7, top + 96 + 7),
                           radius=10, fill="#05070B")
    for y, row in enumerate(pixels):
        for x, color in enumerate(row):
            px, py = left + x * scale, top + y * scale
            draw.rectangle((px + 1, py + 1, px + scale - 2, py + scale - 2),
                           fill=color if color != (0, 0, 0) else "#10151B")


def slide_values(old, incoming, offset, left=DATA_LEFT):
    """Leave the incoming animation columns live while only values slide up."""
    pixels = [row[:] for row in incoming]
    height = len(pixels)
    for y in range(height):
        source_y = y + offset
        source = old[source_y] if source_y < height else incoming[source_y-height]
        pixels[y][left:] = source[left:]
    assert all(row[:left] == original[:left] for row, original in zip(pixels, incoming))
    return pixels


def main():
    title_font = ImageFont.load_default(size=20)
    label_font = ImageFont.load_default(size=14)
    cases = [(0, (23, 18, 28)), (5, (12, 8, 15)), (6, (-8, -12, -3)), (7, (29, 24, 32))]
    frames, snapshots = [], []
    for now in range(0, 12000, 50):
        card, phase = (now // 3000) % 4, now % 3000
        frame = Image.new("RGB", (448, 630), "#111927")
        draw = ImageDraw.Draw(frame)
        draw.text((24, 16), "PixelDesk / values slide, icons stay", fill="#ECF4FF", font=title_font)
        draw.text((24, 43), "32 x 8 pixels / illustrative data / 3 seconds per card", fill="#A2B7D2", font=label_font)
        for i, (kind, values) in enumerate(cases):
            pixels = weather_frame(kind, values, card, now)
            if phase < 400:
                old = weather_frame(kind, values, (card - 1) % 4,
                                    (now - phase - 50) % 12000)
                offset = phase * 8 // 400
                pixels = slide_values(old, pixels, offset)
            top = 108 + i * 132
            label = ["CURRENT", "TODAY", "LOW", "HIGH"][card]
            draw.text((24, top - 25), sprites[kind]["label"] + " / " + label,
                      fill="#A2B7D2", font=label_font)
            draw_panel(draw, pixels, 32, top)
        frames.append(frame)
        if now in (1000, 4000, 7000, 10000):
            snapshots.append(frame)
    gif = ROOT / "weather-cards-preview.gif"
    frames[0].save(gif, save_all=True, append_images=frames[1:], duration=50,
                   loop=0, disposal=2, optimize=False)
    sheet = Image.new("RGB", (448 * 4, 630), "#111927")
    for i, frame in enumerate(snapshots):
        sheet.paste(frame, (448 * i, 0))
    sheet.save(ROOT / "weather-cards-preview.png")
    print(gif)
    print(ROOT / "weather-cards-preview.png")


if __name__ == "__main__":
    main()
