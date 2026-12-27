"""Check cabinet spill in raw 960 x 544 samples against PC 1.0.2 measurements.
Coordinates are in the 960 x 540 aperture. Use a single 8 x 8 mean per
region, avoiding text, outlines, and the animated edges of the blue flames.
No reference recording, third party libraries or video decoder is required.
"""
import argparse
import csv
from pathlib import Path

# Original frame at 30 Hz, camera, sample centre, rounded RGB mean.
# The same two wood strips are seen through different degrees of defocus.
SAMPLES = (
    (2182, "first-ribbon", 330, 370, (99, 55, 68)),
    (2182, "first-ribbon", 350, 350, (118, 68, 83)),
    (2182, "first-ribbon", 615, 382, (98, 59, 70)),
    (2182, "first-ribbon", 630, 362, (91, 55, 67)),
    (2391, "check-show", 330, 370, (89, 54, 65)),
    (2391, "check-show", 350, 350, (105, 64, 76)),
    (2391, "check-show", 615, 382, (103, 58, 71)),
    (2391, "check-show", 630, 362, (101, 56, 69)),
    (2391, "check-show", 610, 100, (84, 44, 57)),
    (2430, "pick-two", 635, 165, (217, 125, 146)),
    (2490, "take-two", 610, 100, (89, 48, 60)),
    (2490, "take-two", 317, 391, (94, 55, 67)),
    (2565, "toast-two", 317, 391, (94, 56, 68)),
    (2670, "reaction-two", 330, 265, (100, 52, 67)),
    (2670, "reaction-two", 625, 318, (114, 62, 77)),
)
HEADER = b'P6\n960 544\n255\n'


def measure(root):
    current = None
    for frame, camera, x, y, ref in SAMPLES:
        if current != frame:
            f = root / f'shot{frame - 540:04d}.ppm'
            data = f.read_bytes()
            if len(data) != len(HEADER) + 960 * 544 * 3 or not data.startswith(HEADER):
                raise ValueError(f'Bad frame header or size in {f.name}')
            current = frame
        idx = [len(HEADER) + 3 * ((j + 2) * 960 + i)
               for j in range(y - 4, y + 4) for i in range(x - 4, x + 4)]
        rgb = tuple(round(sum(data[i + c] for i in idx) / len(idx), 2) for c in range(3))
        diff = [abs(a - b) for a, b in zip(rgb, ref)]
        yield frame, camera, x, y, *ref, *rgb, round(max(diff), 2), round(sum(diff) / 3, 2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('samples', type=Path)
    parser.add_argument('--csv', type=Path)
    args = parser.parse_args()
    rows = list(measure(args.samples))
    if args.csv:
        with args.csv.open('w', encoding='utf8', newline='') as stream:
            out = csv.writer(stream, lineterminator='\n')
            out.writerow(['frame', 'camera', 'x', 'y', 'PC R', 'PC G', 'PC B',
                          'Vita R', 'Vita G', 'Vita B', 'max absolute RGB shift', 'mean absolute RGB shift'])
            out.writerows(rows)
    bad = [row for row in rows if row[-2] > 16]
    for f, name, x, y, *_, high, _avg in bad:
        print(f'{f} {name} ({x}, {y}) max channel error {high:.2f} > 16')
    print(f'{len(rows)} cabinet samples, max {max(r[-2] for r in rows):.2f}, '
          f'mean {sum(r[-1] for r in rows) / len(rows):.2f}, {len(bad)} out of tolerance')
    if bad:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
