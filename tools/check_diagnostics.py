"""Offline regression checks for the two local Vita report readers.

All core records, stack addresses and frame samples are synthetic.
"""
from pathlib import Path
import gzip, struct, tempfile
import read_gpu_trace as trace
from read_performance import parse,summary

def fake_core(title=b'PGST00001',magic=trace.MAGIC[-1]):
    buf=bytearray(2048)
    buf[:6]=b'\x7fELF\x01\x01'
    struct.pack_into('<HH',buf,16,4,40)
    struct.pack_into('<I',buf,28,52)
    struct.pack_into('<HH',buf,42,32,2)
    struct.pack_into('<8I',buf,52,4,160,0,0,132,132,0,4)
    struct.pack_into('<8I',buf,84,1,480,0x81000000,0,1300,1300,0,4)
    struct.pack_into('<16sII',buf,172,b'THREAD_INFO',8,1)
    struct.pack_into('<I',buf,196,68)
    struct.pack_into('<32s',buf,204,title)
    struct.pack_into('<II',buf,252,0x81000100,0x200)
    def mark(at,frame,scene=10,stage=8):
        trace.RECORD.pack_into(buf,at,magic,frame,scene,0,11,2,stage,123,62048,50000000,0,0)
    mark(480,901)                  # Outside the main thread.
    mark(744,302)
    mark(840,0)
    mark(910,980)                  # Misaligned.
    mark(1016,306,99)
    mark(1080,304,stage=60)
    mark(1152,303)
    mark(1216,995)                 # Record spans the end of the stack.
    return buf

def cores():
    for title in (b'PGST00001',b'PGST90001'):
        for magic in trace.MAGIC:
            hits=trace.records(fake_core(title,magic))
            assert [r[1] for r in hits]==[303,302]
            text=trace.line(hits[0])
            assert 'screen=Battle' in text and 'phase=Drink' in text and 'stage=Swap' in text
    assert trace.records(fake_core(magic=b'PGST-GXM-00\0'))==[]
    for bad in [fake_core(b'OTHERTITLE'),bytes(52),fake_core()[:1200]]:
        try:trace.records(bad)
        except ValueError:pass
        else:raise AssertionError('foreign or truncated core accepted')
    with tempfile.TemporaryDirectory() as d:
        path=Path(d)/'artificial.core'
        for data in (fake_core(),gzip.compress(fake_core())):
            path.write_bytes(data)
            assert trace.read(path)==trace.records(fake_core())
    print('GPU trace readers: two app IDs, four versions, bounded main stack, invalid metadata, plain and gzip passed.')

def performance():
    hdr='0 PGST Vita 0.9.16, play\n'
    interval='11000 Perf cap=60 fps=60.00 frames=600 p95_ms=18 max_ms=43.0 late=2 main_ms=4.26 gfx_wait_ms=1.30 flip_wait_ms=10.14 drawMax=209 poolMax=260000 skips=0 screen=6 phase=2 gpuMHz=166'
    slow=' slow_screen=10 slow_layer=0 slow_phase=11 slow_lens=2 slow_main_ms=21.5 slow_gfx_ms=3.0 slow_flip_ms=18.0'
    a=interval+slow
    b=a.replace('60.00','55.00').replace('frames=600','frames=550').replace('43.0','31.0').replace('gpuMHz=166','gpuMHz=-1')
    c=a.replace('cap=60','cap=30').replace('60.00','30.00').replace('frames=600','frames=300').replace('gpuMHz=166','gpuMHz=0')
    v15=hdr.replace('0.9.16','0.9.15')+interval
    assert parse(v15)[1][0]['n']==599
    assert parse(hdr+a)[1][0]['n']==600
    version,rows=parse(hdr+'\n'.join([a,b,c,'10000 Perf cap=30 fps=3.00 frames=30']))
    assert version=='0.9.16' and len(rows)==3
    assert not parse(hdr.replace('0.9.16','0.9.13')+'Fixed 30 FPS')[1]
    result='\n'.join(summary(hdr+'\n'.join([a,b,c])))
    for label in ('20.0 秒','57.50 FPS','30.00 FPS','43.0 毫秒','对局','动作 饮用','界面 无','21.50 毫秒','未读到有效频率'):
        assert label in result,label
    assert '-1 MHz' not in result and '0 至 0 MHz' not in result
    cur=hdr.replace('0.9.16','0.9.17')+a.replace('slow_lens=2','slow_lens=4')+' quality=0 sceneW=576 sceneH=320 reused=71'
    prev=cur.replace('0.9.17','0.9.18')
    assert parse(prev)==('0.9.18',parse(cur)[1])
    prev=cur.replace('0.9.17','0.9.19')
    assert parse(prev)==('0.9.19',parse(cur)[1])
    updated=cur.replace('0.9.17','0.9.20')
    version,rows=parse(updated)
    assert version=='0.9.20' and len(rows)==1 and rows==parse(cur)[1]
    fresh='\n'.join(summary(updated))
    assert all(x in fresh for x in ('性能','576×320','复用 71 帧','场景缩放')),fresh
    direct=updated.replace('0.9.20','0.9.27').replace('quality=0 sceneW=576 sceneH=320','quality=3 sceneW=960 sceneH=544')
    assert parse(direct)[0]=='0.9.27'
    for version in ('0.9.28','0.9.29','0.9.30','0.9.31','0.9.32','0.9.33','0.9.34','0.9.35','0.9.36','0.9.37','0.9.38'):
     assert parse(direct.replace('0.9.27',version))==(version,parse(direct)[1])
    split='\n'.join(summary(direct+'\n'+cur.splitlines()[-1]))
    assert all(t in split for t in ('性能960档','性能档','960×544','576×320')),split
    mixed=' bottle_n=100 bottle_fps=50.00 bottle_late=1 bottle_main_ms=6.00 bottle_gfx_ms=4.00 hand_n=200 hand_fps=60.00 hand_late=0 hand_main_ms=4.00 hand_gfx_ms=2.00'
    single=' bottle_n=60 bottle_fps=60.00 bottle_late=0 bottle_main_ms=4.00 bottle_gfx_ms=2.00 hand_n=0 hand_fps=0.00 hand_late=0 hand_main_ms=0.00 hand_gfx_ms=0.00'
    choices='\n'.join(summary(direct.replace('0.9.27','0.9.34')+mixed+'\n'+a+single+'\n'+a))
    assert '选酒　160 帧　平均 53.33 FPS　超时 1 帧　主线程其余 5.25 毫秒　渲染等待 3.25 毫秒' in choices
    assert '选牌　200 帧　平均 60.00 FPS　超时 0 帧' in choices
    sync='\n'.join(summary(direct+mixed+' bottle_sync=40 hand_sync=80'))
    assert '特效同步 40 帧' in sync and '特效同步 80 帧' in sync
    assert '特效同步' not in choices
    actions=' bottle_sync=40 hand_sync=80 skill_n=50 skill_fps=50.00 skill_late=0 skill_main_ms=4.50 skill_gfx_ms=3.75 skill_sync=22 bottle_compact=14 hand_compact=8 skill_compact=9'
    action_summary=lambda tail:'\n'.join(summary(direct.replace('0.9.27','0.9.38')+mixed+tail))
    current=action_summary(actions)
    assert '用牌　50 帧　平均 50.00 FPS' in current and '特效同步 22 帧　其中二档 9 帧' in current,current
    assert '其中二档 14 帧' in current
    assert '用牌　' not in action_summary(actions.replace('skill_n=50','skill_n=50000'))
    assert '其中二档 99 帧' not in action_summary(actions.replace('skill_compact=9','skill_compact=99'))
    assert '选酒　' in action_summary(actions[:60])

    for extra in ('',mixed[:-16],mixed.replace('hand_n=200','hand_n=501'),mixed.replace('hand_late=0','hand_late=3'),mixed.replace('bottle_fps=50','bottle_fps=0')):
        assert not any(line.startswith(('选酒　','选牌　')) for line in summary(direct+extra))
    for bad in (a.replace('60.00','0.00'),a.replace('frames=600','frames=1'),a.replace('late=2','late=601'),a.replace('cap=60','cap=120')):
        assert not parse(hdr+bad)[1]
    print('Frame reports: version accounting, weighted FPS, mixed caps, invalid clocks, incomplete windows and spikes passed.')

if __name__=='__main__':
    cores()
    performance()
