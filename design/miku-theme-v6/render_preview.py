"""Reference-inspired, exact 32x8 theme proposal. Does not edit firmware."""
from pathlib import Path
import re
from hashlib import sha256
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[1]
PALETTE = {'.': 0x000000, 'H': 0x7acdd0, 'h': 0x419fa7, 'B': 0x49b8df,
           'b': 0x348dc0, 'R': 0xf44743, 's': 0xffe5ce, 'K': 0x11140f}
HEAD = [
    '...HHHHHH...',
    '..RHhHHhHR..',
    '.BRHHbbHHRB.',
    '.BBsHsbHsBB.',
    '.BBsKsHKsBB.',
    '.BBsKssKsBB.',
    '.BbssssssbB.',
    '..b......b..',
]
FONT = (ROOT/'include/WeatherText.h').read_text(encoding='utf-8')
GLYPHS = {c: int(bits, 2) for c, bits in re.findall(r"case '(.)': return 0b([01]{15});", FONT)}
TITLE = (ROOT/'include/ForecastText.h').read_text(encoding='utf-8')
DAY = {name: [int(v, 2) for v in re.findall(r'0b([01]{7})', rows)]
       for name, rows in re.findall(r'constexpr uint8_t (\w+)\[7\] = \{([^}]+)\}', TITLE)}
CYAN, BLUE, RED, CREAM, GOLD = 0x7acdd0, 0x49b8df, 0xff645c, 0xfff1e2, 0xffc45c
CN = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 17)
SMALL = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 14)
LABEL = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 23)
TITLE_FONT = ImageFont.truetype('C:/Windows/Fonts/msyhbd.ttc', 32)


def rgb(c):
    return (c >> 16 & 255, c >> 8 & 255, c & 255)


def blank():
    return [[(0, 0, 0)]*32 for _ in range(8)]


def head(pixels, now):
    blink = 4240 <= now % 4600 < 4400
    sway = now//600 % 4
    for y, row in enumerate(HEAD):
        for x, ink in enumerate(row):
            if blink and y == 5 and x in (4, 7):
                ink = 's'
            dx = x
            if y >= 6 and x <= 2 and sway == 1:
                dx -= 1
            if y >= 6 and x >= 9 and sway == 3:
                dx += 1
            if ink != '.':
                assert 0 <= 1+dx < 13
                pixels[y][1+dx] = rgb(PALETTE[ink])


def text(pixels, value, left, color):
    assert left >= 0 and left+len(value)*4-1 <= 32, value
    for i, ch in enumerate(value):
        bits = GLYPHS[ch]
        for y in range(5):
            for x in range(3):
                if bits & 1 << (14-y*3-x):
                    pixels[y+1][left+i*4+x] = rgb(color)


def glyph(pixels, rows, colors, now):
    rows = rows[now//280 % len(rows)]
    for y, row in enumerate(rows):
        for x, ink in enumerate(row):
            if ink != '.':
                pixels[y+1][14+x] = rgb(colors[ink])


def themed_value(pixels, value, left, colors):
    for i, char in enumerate(value):
        text(pixels, char, left+4*i, colors[i])


def tint(color, amount):
    return tuple(int(channel*amount) for channel in rgb(color))


def theme_accents(pixels, now):
    # A low-brightness cyan / blue / coral signature below the data area.
    # The portrait remains borderless; forecast's gold date marker is separate.
    for x, color in [(14, CYAN), (15, CYAN), (18, BLUE), (19, BLUE), (30, RED)]:
        pixels[7][x] = tint(color, 0.36)
    pixels[7][24+(now//350 % 5)] = tint(CYAN, 0.45)


def clock(now, full=False):
    p = blank()
    seconds = 20*3600+39*60+now//1000
    current = f'{seconds//3600%24:02}{seconds//60%60:02}{seconds%60:02}'
    previous = f'{(seconds-1)//3600%24:02}{(seconds-1)//60%60:02}{(seconds-1)%60:02}'
    if not full:
        head(p, now)
    xs = [2, 6, 12, 16, 22, 26] if full else [14, 18, 24, 28]
    for i, x0 in enumerate(xs):
        shift = min(5, (now % 1000)*5//180) if now >= 1000 and current[i] != previous[i] else 5
        for y in range(5):
            row = y+shift
            bits = GLYPHS[previous[i] if row < 5 else current[i]]
            row %= 5
            for x in range(3):
                if bits & 1 << (14-row*3-x):
                    p[y+1][x0+x] = rgb(CYAN if i < 2 else CREAM if i < 4 else BLUE)
    for x in ([10, 20] if full else [22]):
        p[2][x] = p[4][x] = rgb(RED)
    if full:
        phase = now % 2000
        pulse = phase if phase < 1000 else 2000-phase
        height = 1+pulse*3//1001
        for y in range(8-height, 8):
            p[y][0] = p[y][31] = rgb(BLUE if pulse > 450 else 0x225b6b)
        for i, x in enumerate(range(4, 29, 4)):
            p[7][x] = tint([CYAN, BLUE, RED][i % 3], 0.30)
    else:
        theme_accents(p, now)
    return p


def weather(now):
    p = blank()
    head(p, now)
    glyph(p, [['..o..', '.yyy.', 'oywyo', '.yyy.', '..o..'],
              ['o...o', '.yyy.', '.ywyo', '.yyy.', 'o...o']],
          {'o': 0xd7862c, 'y': 0xffdc6b, 'w': CREAM}, now)
    themed_value(p, '26C', 20, [CREAM, CREAM, CYAN])
    theme_accents(p, now)
    return p


def humidity(now):
    p = blank()
    head(p, now)
    glyph(p, [['..a..', '.aca.', '.awa.', 'aabba', '.bbb.'],
              ['..a..', '.aaa.', '.aca.', 'awaba', '.bbb.']],
          {'a': CYAN, 'c': 0xafeaf1, 'w': CREAM, 'b': BLUE}, now)
    themed_value(p, '65%', 20, [CYAN, CYAN, BLUE])
    theme_accents(p, now)
    return p


def air(now):
    p = blank()
    head(p, now)
    glyph(p, [['...g.', '..gg.', '.gdg.', '..d..', 'cc.c.'],
              ['..g..', '.gg..', 'gdg..', '.d...', '.cc.c']],
          {'g': 0x00e400, 'd': 0x229f69, 'c': CYAN}, now)
    themed_value(p, 'A42', 20, [BLUE, 0x00e400, 0x00e400])
    theme_accents(p, now)
    return p


def tomorrow(now):
    p = blank()
    head(p, now)
    p[7][13:] = [rgb(GOLD)]*19
    detail, phase = now//3000 % 3, now % 3000
    if phase < 800:
        for y in range(7):
            for x in range(7):
                if DAY['TOMORROW_GLYPH'][y] & 1 << (6-x):
                    p[y][15+x] = rgb(GOLD)
                if DAY['DAY_GLYPH'][y] & 1 << (6-x):
                    p[y][23+x] = rgb(GOLD)
    else:
        value, color = [('RAIN', 0xafa9ff), ('L21C', BLUE), ('H27C', 0xff9769)][detail]
        text(p, value, 13+(19-(len(value)*4-1))//2, color)
    return p


def panel(draw, pixels, top):
    assert len(pixels) == 8 and all(len(row) == 32 for row in pixels)
    draw.rounded_rectangle((54, top-10, 846, top+202), radius=16,
                           fill='#030a0e', outline='#324a58', width=2)
    for y, row in enumerate(pixels):
        for x, color in enumerate(row):
            px, py = 66+x*24, top+y*24
            draw.rectangle((px+2, py+2, px+21, py+21), fill=color if color != (0, 0, 0) else '#14232b')


def render(now):
    image = Image.new('RGB', (900, 1950), '#0d1720')
    d = ImageDraw.Draw(image)
    d.text((54, 30), '初音未来 · 青蓝配色主题', font=TITLE_FONT, fill='#e8faff')
    d.text((56, 81), '去腮红 / 平直脸部 / 无白边 / 32×8 真实点阵', font=CN, fill='#a6bbc9')
    swatches = [('初音浅青', CYAN), ('双马尾天蓝', BLUE), ('珊瑚红点缀', RED), ('柔和奶白', CREAM)]
    for i, (name, color) in enumerate(swatches):
        x = 56+i*194
        d.rounded_rectangle((x, 122, x+18, 140), radius=3, fill=rgb(color))
        d.text((x+27, 119), name, font=SMALL, fill='#b6c8d3')
    cards = [('01 头像时钟', '浅青小时 / 奶白分钟 / 红色冒号', clock(now)),
             ('02 完整时钟', '青白蓝分区 / 彩色节拍呼吸', clock(now, True)),
             ('03 实时天气', '奶白温度 / 浅青单位 / 彩色点缀', weather(now)),
             ('04 空气湿度', '浅青湿度 / 蓝色百分号与水滴', humidity(now)),
             ('05 中国空气质量', '蓝色 A / AQI 数字保留等级颜色', air(now)),
             ('06 明日预报', '中文日期标题 / 金色下划线', tomorrow(now))]
    for i, (name, hint, pixels) in enumerate(cards):
        top = 210+i*275
        d.text((56, top-42), name, font=LABEL, fill='#e3f6ff')
        d.text((330, top-34), hint, font=CN, fill='#9ab7ca')
        panel(d, pixels, top)
    d.text((56, 1840), '动态设想：眨眼、双马尾轻摆、数字上翻、青蓝光点流动。', font=CN, fill='#b4c8d4')
    d.text((56, 1880), '仅主题示意 · 天气和 AQI 为样例 · 当前无主题固件保持不变', font=CN, fill='#728fa3')
    return image


def firmware_hashes():
    return {str(p.relative_to(ROOT)): sha256(p.read_bytes()).hexdigest()
            for folder in ('src', 'include', 'web') for p in (ROOT/folder).rglob('*') if p.is_file()}


def main():
    original = firmware_hashes()
    package_hash = sha256((ROOT/'PixelDesk-PlatformIO-GPIO5.zip').read_bytes()).hexdigest()
    assert len(HEAD) == 8 and all(len(row) == 12 for row in HEAD)
    assert all(ink in PALETTE for row in HEAD for ink in row)
    render(400).save(OUT/'theme-preview.png')
    frames = [render(now).resize((630, 1365), Image.Resampling.LANCZOS) for now in range(0, 9000, 125)]
    frames[0].save(OUT/'theme-preview.gif', save_all=True, append_images=frames[1:],
                   duration=[120 if i % 2 == 0 else 130 for i in range(len(frames))], loop=0, disposal=2)
    native = Image.new('RGB', (12, 8))
    for y, row in enumerate(HEAD):
        for x, ink in enumerate(row):
            native.putpixel((x, y), rgb(PALETTE[ink]))
    native.save(OUT/'avatar-12x8.png')
    native.resize((600, 400), Image.Resampling.NEAREST).save(OUT/'avatar-enlarged.png')
    assert original == firmware_hashes()
    assert package_hash == sha256((ROOT/'PixelDesk-PlatformIO-GPIO5.zip').read_bytes()).hexdigest()
    print('Created 6 exact-grid theme cards, animation and avatar. Firmware and source archive unchanged.')


if __name__ == '__main__':
    main()
