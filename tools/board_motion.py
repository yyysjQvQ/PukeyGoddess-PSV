"""Read the supplied PC game's BP_Board impact and its local Z channel."""
import math
from pathlib import Path
import struct
from table_motion import pkg

def generate(output):
    board = pkg('BP_Board')
    assert all(n in board.names for n in ('ShakeBoard', 'ShakePitch',
        'CallFunc_InRange_FloatFloat_ReturnValue', 'CallFunc_MapRangeUnclamped_ReturnValue',
        'CallFunc_Sin_ReturnValue', 'CallFunc_FMax_ReturnValue'))
    exports = dict(board.ex)
    template = exports['Timeline Shake_Template']
    assert len(template) == 85
    index, = struct.unpack_from('<I', template, 13)
    name, raw = board.ex[index - 1]
    assert name == 'CurveVector_0' and len(raw) == 120
    count, = struct.unpack_from('<I', raw, 4)
    assert count == 4
    track = []
    for i in range(count):
        off = 8 + 27 * i
        assert raw[off:off+3] == b'\0\0\0'   # linear
        t, z, *tangents = struct.unpack_from('<6f', raw, off + 3)
        assert not any(tangents) and (not track or t > track[-1][0])
        track.append((t, z))
    assert track[0] == (0, 0) and track[1][1] > 0 > track[2][1] and track[3][1] == 0

    # Both score channels use the same constants in BP_Board. Check the
    # tagged doubles in the interval, frequency, FMax and pitch nodes.
    graph = exports['ExecuteUbergraph_BP_Board']
    def literals(offset, count):
        nums = []
        for i in range(count):
            tag, x = struct.unpack_from('<Bd', graph, offset + 9 * i)
            assert tag == 0x37 and math.isfinite(x)
            nums.append(x)
        return nums
    def impulse(offset):
        lo, duration = literals(offset, 2)
        assert lo == 0 and math.isclose(track[-1][0]*2, duration, abs_tol=1.e-6)
        a, b, c, frequency = literals(offset+122, 4)
        assert (a, b, c) == (0, 1, 0) and abs(duration*frequency-6*math.pi) < 1.e-4
        assert literals(offset+272, 1) == [0]
        a, b, c, pitch = literals(offset+338, 4)
        assert (a, b, c) == (0, 1, 0) and -5 <= pitch < 0
        return duration, frequency, -pitch
    first = impulse(15439)
    assert impulse(16244) == first
    duration, frequency, clockwise = first
    lines = ['// Regenerate with tools/board_motion.py from BP_Board.',
             '#pragma once', 'namespace pg {namespace boardMotion {']
    for name, value in (('duration', duration), ('frequency', frequency), ('clockwise', clockwise)):
        lines.append('constexpr float %s=%.8ff;' % (name, value))
    for j, name in enumerate(('time', 'lift')):
        values = ','.join('%.9ff' % p[j] for p in track)
        lines.append('constexpr float %s[]={%s};' % (name, values))
    lines += ['}}', '']
    output.write_bytes('\n'.join(lines).encode('ascii'))
    print('Both score channels', first, 'linear keys', track)

if __name__ == '__main__':
    generate(Path(__file__).resolve().parents[1] / 'src/board_motion.inc')
