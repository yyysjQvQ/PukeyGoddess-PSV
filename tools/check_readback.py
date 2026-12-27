"""Verify that a Vita3K capture run actually read the displayed surfaces."""
import argparse
from pathlib import Path


def verify(folder, since_ms):
    header = b'P6\n960 544\n255\n'
    size = 960 * 544 * 3
    frames = black = 0
    for path in folder.rglob('*.ppm'):
        info = path.stat()
        if info.st_mtime_ns < since_ms * 1_000_000 or not path.is_file():
            continue
        if info.st_size != len(header) + size:
            raise SystemExit(f'invalid PPM size in {path.name}')
        frame = path.read_bytes()
        if len(frame) != info.st_size or not frame.startswith(header):
            raise SystemExit(f'invalid PPM header in {path.name}')
        frames += 1
        black += frame.count(b'\x00', len(header)) == size
    if not frames:
        raise SystemExit('no fresh captures in this run')
    # A fade may be fully black. All capture routes include lit frames.
    if frames == black:
        raise SystemExit('all black captures. Enable surface sync in the portable test instance.')
    print(f'Readback verified for {frames} frames ({black} black)')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('since_ms', type=int, help='UTC epoch milliseconds at launch')
    args = parser.parse_args()
    verify(args.folder, args.since_ms)
