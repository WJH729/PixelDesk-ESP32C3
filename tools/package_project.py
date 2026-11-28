"""Package PlatformIO source only, excluding downloaded libraries and build output."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import argparse

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output', default='PixelDesk-PlatformIO-GPIO5.zip', help='Workspace ZIP filename')
args = parser.parse_args()

root = Path(__file__).resolve().parents[1]
files = [root / name for name in (
    'platformio.ini', 'partitions.csv', 'README.md', '烧录与使用说明.md', '.gitignore')]
for folder in ('src', 'include', 'web', 'tools', 'tests', 'docs'):
    files.extend(p for p in (root / folder).rglob('*')
                 if p.is_file() and '__pycache__' not in p.parts)
if Path(args.output).name != args.output or not args.output.endswith('.zip'):
    parser.error('--output must be a ZIP filename in the project root')
dest = root / args.output
with ZipFile(dest, 'w', ZIP_DEFLATED) as archive:
    for path in files:
        archive.write(path, Path('PixelDesk-PlatformIO') / path.relative_to(root))
print(dest.name)
