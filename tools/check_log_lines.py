"""Verify the Vita logging test without accepting missing or merged lines."""
from pathlib import Path
import re
import sys

def verify(data):
    lines = data.decode('ascii').splitlines()
    if len(lines) != 1027:
        raise ValueError(f'Expected 1027 complete lines, got {len(lines)}')
    records = []
    for n, line in enumerate(lines, start=1):
        m = re.fullmatch(r'[0-9]+ (.*)', line)
        if not m:
            raise ValueError(f'Bad timestamp on line {n}')
        records.append(m[1])
    if records[0] != 'Journal log test, 2 writers, 512 records each':
        raise ValueError('Missing start record')
    if records[-2:] != ['Log test completed', 'Exit 0']:
        raise ValueError('Missing completion records')
    payloads = ('Battle lens 960x544, GXM render target, dedicated=1 opaque=1',
                'Movie preload: 45 surfaces, 42.90 MiB, extra=11, compressed=8 MiB')
    counts = [0, 0]
    for n, line in enumerate(records[1:-2], start=2):
        m = re.fullmatch(r'Test ([01]) ([0-9]{3}) (.*)', line)
        if not m:
            raise ValueError(f'Malformed message on line {n}')
        writer = int(m[1])
        if int(m[2]) != counts[writer] or m[3] != payloads[writer]:
            raise ValueError(f'Unexpected message or order on line {n}')
        counts[writer] += 1
    if counts != [512, 512]:
        raise ValueError(f'Unexpected writer counts {counts}')

if __name__ == '__main__':
    verify(Path(sys.argv[1]).read_bytes())
    print('PASS 1024 log records, two writers, no fragments, duplicates or omissions.')
