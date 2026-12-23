"""Read the four optional title QR codes back from actual rendered frames."""
from pathlib import Path
import cv2, re, sys

base = Path(__file__).resolve().parents[1]
root = base / ('work/emulator/portable/fs/ux0/data/PGST00001' if '--vita' in sys.argv else 'build/screens')
values = re.findall(r'{"(https://[^"]+)",', (base/'src/links.inc').read_text(encoding='utf-8'))
assert len(values) == 4
for i, target in enumerate(values):
    path = root/f'ref-link{i}.ppm'
    img = cv2.imread(str(path))
    assert img is not None, path
    decoded, _, _ = cv2.QRCodeDetector().detectAndDecode(img)
    assert decoded == target, (target, decoded)
    print(f'{path.name} OK {decoded}')

