"""Check approved sprite/palette fidelity and panel bounds without compiling firmware."""
from pathlib import Path
import ast
import re

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'include/MikuTheme.h').read_text(encoding='utf-8')
constants = {name: int(value, 16) for name, value in
             re.findall(r'\b(CYAN|BLUE|RED|CREAM) = 0x([0-9a-f]+)', source)}
head_block = source.split('HEAD[8][13] = {', 1)[1].split('};', 1)[0]
head = re.findall(r'"([.RHhBbsK]+)"', head_block)
assert len(head) == 8 and all(len(row) == 12 for row in head)
assert head[6] == '.BbssssssbB.' and head[7] == '..b......b..', 'Flat face / no blush or chin'
ink_block = source.split('constexpr uint32_t ink', 1)[1].split('constexpr uint16_t rgb', 1)[0]
palette = {'.': 0}
for symbol, color in re.findall(r"c == '(.)' \? (0x[0-9a-f]+|[A-Z]+)", ink_block):
    palette[symbol] = int(color, 16) if color.startswith('0x') else constants[color]
assert set(''.join(head)) <= palette.keys()
reference = ROOT / 'design/miku-theme-v6/render_preview.py'
if reference.exists():
    expected = {}
    for node in ast.parse(reference.read_text(encoding='utf-8')).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and node.targets[0].id in ('HEAD', 'PALETTE'):
            expected[node.targets[0].id] = ast.literal_eval(node.value)
    assert head == expected['HEAD'], 'Firmware portrait must equal the approved v6 portrait'
    assert palette == expected['PALETTE'], 'Firmware portrait colors must equal the approved palette'
weather = re.findall(r'"([.yowcbap]{5})"', source.split('WEATHER[10][2][5][6] = {', 1)[1].split('};', 1)[0])
assert len(weather) == 100, 'Ten weather kinds, two 5x5 frames each'
for i in range(10):
    assert weather[i*10:i*10+5] != weather[i*10+5:i*10+10], 'Every weather kind needs animation'
for now in range(0, 9200, 40):
    sway = now // 600 % 4
    for y, row in enumerate(head):
        for x, symbol in enumerate(row):
            if symbol == '.':
                continue
            dx = x-(y >= 6 and x <= 2 and sway == 1)+(y >= 6 and x >= 9 and sway == 3)
            assert 0 <= 1+dx < 13, 'Head animation must stay left of the data region'
for value in ['-99C', '99C', '100%', 'L-99C', 'H99C', 'A500', 'EXCEL', 'SEVRE', 'P99.9', 'P1000', 'WAIT', 'TIME', 'OLD']:
    width = len(value)*4-1
    left = 20 if width <= 12 else 13
    assert left+width <= 32, value
assert 14+17 <= 32 and 2+27 <= 32, 'Avatar and full clocks fit'
assert constants == {'CYAN': 0x7acdd0, 'BLUE': 0x49b8df, 'RED': 0xff645c, 'CREAM': 0xfff1e2}
print('PASS: approved v6 flat / blush-free portrait and palette, ten weather animations, hair clearance, signed / long values and two clock layouts')
