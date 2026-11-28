"""Preview the centered clock and fixed-icon transitions from actual glyph/art data.

Illustrative values only; no ESP32 compilation, serial access, or API requests.
"""
from pathlib import Path
import re
from PIL import Image, ImageDraw, ImageFont
from weather_card_preview import weather_frame, draw_panel, slide_values, glyphs, DATA_LEFT
from weather_sprite_preview import rgb565_preview
from environment_preview import load_environment_sprites, card_frame

ROOT = Path(__file__).resolve().parents[1]
clock_source = (ROOT / 'include/ClockFace.h').read_text(encoding='utf-8')
DIGIT_X = [int(v) for v in re.search(r'DIGIT_X\[6\] = \{([^}]+)\}', clock_source)[1].split(',')]
COLON_X = [int(v) for v in re.search(r'COLON_X\[2\] = \{([^}]+)\}', clock_source)[1].split(',')]
SLIDE_MS = int(re.search(r'DIGIT_SLIDE_MS = (\d+)', clock_source)[1])
assert DIGIT_X == [0, 4, 10, 14, 20, 24] and COLON_X == [8, 18]
assert max(DIGIT_X) + 3 == 27


def clock_frame(now, base_seconds=20*3600+14*60+38):
    tick, phase = divmod(now, 1000)
    current = base_seconds + tick
    previous = current - 1
    text = f'{current//3600%24:02}{current//60%60:02}{current%60:02}'
    old = f'{previous//3600%24:02}{previous//60%60:02}{previous%60:02}'
    pixels = [[(0, 0, 0) for _ in range(32)] for _ in range(8)]
    for i, ch in enumerate(text):
        shift = min(5, phase*5//SLIDE_MS) if tick and ch != old[i] else 5
        for y in range(5):
            sy = y + shift
            bits = glyphs[old[i]] if sy < 5 else glyphs[ch]
            if sy >= 5:
                sy -= 5
            for x in range(3):
                if bits & (1 << (14-sy*3-x)):
                    pixels[y+1][2+DIGIT_X[i]+x] = (255, 255, 255)
    for x in COLON_X:
        pixels[2][2+x] = pixels[4][2+x] = (255, 255, 255)
    assert not any(any(pixel != (0,0,0) for pixel in row) for row in [pixels[0], pixels[6], pixels[7]])
    assert all(row[:2] == [(0,0,0)]*2 and row[29:] == [(0,0,0)]*3 for row in pixels)
    return pixels


def check_region_transitions():
    old = [[(10+y, x, 0) for x in range(32)] for y in range(8)]
    new = [[(100+y, x, 1) for x in range(32)] for y in range(8)]
    for offset in range(9):
        mixed = slide_values(old, new, offset)
        assert all(row[:DATA_LEFT] == original[:DATA_LEFT] for row, original in zip(mixed, new))
        if offset == 0:
            assert all(row[DATA_LEFT:] == original[DATA_LEFT:] for row, original in zip(mixed, old))
        if offset == 8:
            assert mixed == new
    print('PASS: 27x5 clock centered with 2/3-column margins; fixed icon columns across all slide offsets')


def main():
    check_region_transitions()
    sprites, palette = load_environment_sprites()
    font = ImageFont.load_default(size=14)
    title = ImageFont.load_default(size=20)
    air_cards = [(0,'65%',0x42D9FF), (1,'A42',0x00E400), (1,'EXCEL',0x00E400), (7,'P12.3',0xCC8CFF)]
    frames = []
    for now in range(0, 12000, 50):
        card, phase = now//3000%4, now%3000
        weather = weather_frame(5, (12,8,15), card, now)
        air = card_frame(sprites, palette, *air_cards[card], now)
        if phase < 400:
            old_time = (now-phase-50) % 12000
            weather = slide_values(weather_frame(5,(12,8,15),(card-1)%4,old_time), weather, phase*8//400)
            air = slide_values(card_frame(sprites,palette,*air_cards[(card-1)%4],old_time), air, phase*8//400)
        image = Image.new('RGB', (448,500), '#111927')
        draw = ImageDraw.Draw(image)
        draw.text((24,16),'PixelDesk / centered pixel clock',font=title,fill='#ECF4FF')
        draw.text((24,44),'Illustrative data / inset icons, custom rotation',font=font,fill='#A2B7D2')
        for top,label,pixels in [(102,'HH:MM:SS / only changed digits flip',clock_frame(now)),
                                 (244,'WEATHER / live icon stays in place',weather),
                                 (386,'HUMIDITY / CHINA AQI / PM2.5',air)]:
            draw.text((24,top-27),label,font=font,fill='#A2B7D2')
            draw_panel(draw,pixels,32,top)
        frames.append(image)
        if now == 2250:
            image.save(ROOT/'display-preview.png')
    frames[0].save(ROOT/'display-preview.gif',save_all=True,append_images=frames[1:],
                   duration=50,loop=0,disposal=2,optimize=False)
    print('Created display-preview.gif and display-preview.png')


if __name__ == '__main__':
    main()
