"""Validate the actual environment sprites and render their animated LED cards.

Example values only. Does not build firmware, contact the board or call APIs.
Run: python -B tools/environment_preview.py [--check-only]
"""
import argparse
from pathlib import Path
import re
from weather_card_preview import caption, draw_panel, glyphs, slide_values, ICON_X, DATA_LEFT
from weather_sprite_preview import rgb565_preview

ROOT = Path(__file__).resolve().parents[1]


def load_environment_sprites():
    source = (ROOT / 'include/EnvironmentSprites.h').read_text(encoding='utf-8')
    palette = {k: rgb565_preview(int(v, 16)) for k, v in
               re.findall(r"\{'(.)',\s*0x([0-9A-Fa-f]{6})\}", source)}
    blocks = re.findall(r'\{"([A-Z0-9]+)",\s*(\d+),\s*\{(.*?)\}\}', source, re.S)
    assert [b[0] for b in blocks] == ['HUMID', 'EXCEL', 'GOOD', 'LIGHT', 'MODER', 'HEAVY', 'SEVRE', 'PM25']
    sprites = []
    for name, interval, body in blocks:
        rows = re.findall(r'"([^"\n]+)"', body)
        assert len(rows) == 32 and all(len(row) == 8 for row in rows), name
        assert set(''.join(rows)) <= palette.keys(), name
        frames = [rows[i:i+8] for i in range(0, 32, 8)]
        assert len(set(map(tuple, frames))) == 4, name
        assert all(len(set(''.join(frame)) - {'.'}) >= 3 for frame in frames), name
        sprites.append({'name': name, 'ms': int(interval), 'frames': frames})
    for text in ['0%', '100%', '--%', 'A0', 'A999', 'P0.0', 'P99.9', 'P9999', 'OLD', 'WAIT']:
        assert set(text) <= glyphs.keys() and len(text) * 4 - 1 <= 32 - DATA_LEFT, text
    assert not re.search(r'\b(?:delay|malloc|calloc|realloc|new)\s*\(', source)
    print('PASS: 8 environment sprites / 32 distinct 8x8 frames; humidity, AQI and PM2.5 fit 32x8')
    return sprites, palette


def card_frame(sprites, palette, kind, text, color, now):
    pixels = [[(0, 0, 0) for _ in range(32)] for _ in range(8)]
    sprite = sprites[kind]
    art = sprite['frames'][now // sprite['ms'] % 4]
    for y, row in enumerate(art):
        for x, symbol in enumerate(row):
            pixels[y][x + ICON_X] = palette[symbol]
    caption(pixels, text, color)
    return pixels


def render(sprites, palette):
    from PIL import Image, ImageDraw, ImageFont
    title_font = ImageFont.load_default(size=20)
    font = ImageFont.load_default(size=14)
    # Humidity, China AQI number, its category, then PM2.5. Same 3s / 400ms timing.
    samples = [
        [(0, '65%', 0x42D9FF), (1, 'A42', 0x00E400), (1, 'EXCEL', 0x00E400), (7, 'P12.3', 0xCC8CFF)],
        [(0, '82%', 0x42D9FF), (3, 'A125', 0xFF7E00), (3, 'LIGHT', 0xFF7E00), (7, 'P45.6', 0xCC8CFF)],
        [(0, '38%', 0x42D9FF), (4, 'A175', 0xFF0000), (4, 'MODER', 0xFF0000), (7, 'P78.4', 0xCC8CFF)],
        [(0, '90%', 0x42D9FF), (6, 'A350', 0x7E0023), (6, 'SEVRE', 0x7E0023), (7, 'P180', 0xCC8CFF)]
    ]
    frames, snapshots = [], []
    for now in range(0, 12000, 50):
        card, phase = now // 3000 % 4, now % 3000
        image = Image.new('RGB', (448, 630), '#111927')
        draw = ImageDraw.Draw(image)
        draw.text((24, 16), 'PixelDesk / humidity + air quality', font=title_font, fill='#ECF4FF')
        draw.text((24, 43), '32 x 8 pixels / illustrative outdoor data / China AQI', font=font, fill='#A2B7D2')
        for i, sample in enumerate(samples):
            pixels = card_frame(sprites, palette, *sample[card], now)
            if phase < 400:
                old = card_frame(sprites, palette, *sample[(card-1) % 4], (now-phase-50) % 12000)
                offset = phase * 8 // 400
                pixels = slide_values(old, pixels, offset)
            top = 108 + i * 132
            draw.text((24, top-25), ['HUMIDITY / %', 'China AQI / A', 'AIR CATEGORY', 'PM2.5 / P / ug/m3'][card],
                      font=font, fill='#A2B7D2')
            draw_panel(draw, pixels, 32, top)
        frames.append(image)
        if now in (1000, 4000, 7000, 10000):
            snapshots.append(image)
    gif = ROOT / 'environment-cards-preview.gif'
    frames[0].save(gif, save_all=True, append_images=frames[1:], duration=50, loop=0,
                   disposal=2, optimize=False)
    sheet = Image.new('RGB', (1792, 630), '#111927')
    for i, snapshot in enumerate(snapshots):
        sheet.paste(snapshot, (448*i, 0))
    sheet.save(ROOT / 'environment-cards-preview.png')
    print('Created environment-cards-preview.gif and environment-cards-preview.png')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--check-only', action='store_true')
    args = parser.parse_args()
    sprites, palette = load_environment_sprites()
    if not args.check_only:
        render(sprites, palette)
