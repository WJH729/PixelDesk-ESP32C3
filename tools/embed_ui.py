from pathlib import Path

root = Path(__file__).resolve().parents[1]
html = (root / 'web/index.html').read_text(encoding='utf-8')
css = root / 'web/dashboard.css'
if css.exists():
    html = html.replace('<link rel="stylesheet" href="/dashboard.css">', '<style>\n' + css.read_text(encoding='utf-8') + '\n</style>')
assert ')PIXELDESK"' not in html
destination = root / 'include/WebUI.h'
content = ('#pragma once\n#include <Arduino.h>\nconst char WEB_UI[] PROGMEM = R"PIXELDESK(\n'
           + html + '\n)PIXELDESK";\n')
if not destination.exists() or destination.read_text(encoding='utf-8') != content:
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_text(content, encoding='utf-8')
print('Embedded', len(html.encode('utf-8')), 'bytes')
