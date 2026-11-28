"""Show the real 7x7 day titles and forecast layouts using illustrative data."""
from PIL import Image, ImageDraw, ImageFont
from weather_card_preview import ROOT, weather_frame, draw_panel, slide_values, DATA_LEFT


def panel(kind, temperatures, now, tomorrow):
    detail, phase = now // 3000 % 3, now % 3000
    pixels = weather_frame(kind, temperatures, detail + 1, now, tomorrow)
    if now and phase < 400:
        old = weather_frame(kind, temperatures, (detail - 1) % 3 + 1, now - phase - 50, tomorrow)
        pixels = slide_values(old, pixels, phase * 8 // 400)
    assert all(row[:2] == [(0,0,0)]*2 for row in pixels)
    assert any(any(p != (0,0,0) for p in row[DATA_LEFT:]) for row in pixels)
    return pixels


def main():
    frames = []
    title, font = ImageFont.load_default(size=20), ImageFont.load_default(size=14)
    for now in range(0, 9000, 50):
        image = Image.new('RGB', (448,500), '#111927')
        draw = ImageDraw.Draw(image)
        draw.text((24,16),'PixelDesk / today & tomorrow',font=title,fill='#ECF4FF')
        draw.text((24,44),'Illustrative data / dated daily forecasts',font=font,fill='#A2B7D2')
        rows = [(102,'21:59 / TODAY 10-17 / mint label',panel(0,(30,25,33),now,False)),
                (244,'22:00 / TOMORROW 10-18 / gold label',panel(5,(30,21,27),now,True)),
                (386,'LIVE / current temperature stays current',weather_frame(0,(30,25,33),0,now))]
        for top,label,pixels in rows:
            draw.text((24,top-27),label,font=font,fill='#A2B7D2')
            draw_panel(draw,pixels,32,top)
        frames.append(image)
        if now in (400,2000):
            image.save(ROOT / ('forecast-title-preview.png' if now == 400 else 'forecast-values-preview.png'))
    frames[0].save(ROOT/'forecast-preview.gif',save_all=True,append_images=frames[1:],duration=50,loop=0,disposal=2,optimize=False)
    print('Created forecast-preview.gif (9 seconds) and title/value snapshots')


if __name__ == '__main__':
    main()
