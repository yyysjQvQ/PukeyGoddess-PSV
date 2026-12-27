"""Check the fixed panel mode and backward compatibility with older logs and reports."""
import json,subprocess
from pathlib import Path
base=Path(__file__).resolve().parents[1]
def main():
 h=(base/'diagnostic/真机帧率查看.html').read_text('utf-8-sig')
 js=h.split('<script>',1)[1].split('</script>',1)[0].split("$('pick').onclick=",1)[0]
 def fixture(version,name):
  return (base/'docs/qa'/version/name).read_text('utf-8-sig')
 a=fixture('0.9.16','emulated-meter-summary.txt')
 b=fixture('0.9.17','emulated-meter-summary.txt')
 c=fixture('0.9.18','emulated-meter-summary.txt')
 d=fixture('0.9.19','emulated-meter-summary.txt')
 e=fixture('0.9.20','emulated-meter-summary.txt')
 f=fixture('0.9.25','emulated-meter-summary.txt')
 direct=fixture('0.9.27','emulated-meter-summary.txt')
 sample='PGST Vita 0.9.26, play\n'+'\n'.join(f'{(n+1)*10000} Perf cap={cap} fps={fps} frames={fps*10} p95_ms=24 max_ms=38 late=2 main_ms=4.5 gfx_wait_ms=2.1 flip_wait_ms=10 drawMax=220 poolMax=5248 skips=0 screen=10 phase=4 gpuMHz=222 slow_screen=10 slow_layer=0 slow_phase=4 slow_lens=4 slow_main_ms=3 slow_gfx_ms=4 slow_flip_ms=31 quality={quality} sceneW={w} sceneH={hh} reused=8' for n,(cap,fps,quality,w,hh) in enumerate(((60,54,0,576,320),(60,35,1,736,416),(30,28,2,960,544),(60,57,0,576,320),(60,42,3,960,544))))
 preamble='const [first,second,third,fourth,fifth,sixth,direct,game]='+json.dumps([a,b,c,d,e,f,direct,sample])+';\n'
 test=r'''
const assert=require('node:assert/strict');
const a=parse(first),b=parse(second),g=parse(game);
assert.equal(a.version,'0.9.16');assert.equal(b.version,'0.9.17');
const c=parse(third);
assert.equal(c.version,'0.9.18');
const d=parse(fourth);
assert.equal(d.version,'0.9.19');
const e=parse(fifth),latest=parse(sixth);
assert.equal(e.version,'0.9.20');
assert.equal(latest.version,'0.9.25');
assert.equal(latest.mode,'性能');
for(const older of [a,b,c,d,e])assert.equal(pairRows(older,latest).length,9);
assert.equal(latest.rows[6].n,1560);
for(const older of [a,b,c])assert.equal(pairRows(older,d).length,9);
assert.equal(d.rows[6].n,1560);
assert.equal(pairRows(a,c).length,9);
assert.equal(pairRows(b,c).length,9);
assert.equal(c.rows[6].n,1560);
assert.equal(g.version,'0.9.26');
assert.deepEqual(levels,['性能','均衡','原生','性能960']);
assert.deepEqual(selectRows(g,60,3).map(r=>[r.fps,r.sceneW,r.sceneH]),[[42,960,544]]);
const contrast=parse(direct);
assert.equal(contrast.version,'0.9.27');
assert.equal(contrast.rows.reduce((s,v)=>s+v.n,0),7104);
assert.equal(latest.rows.reduce((s,v)=>s+v.n,0),7104);
assert.equal(contrast.mode,'性能960');assert.equal(pairRows(latest,contrast).length,9);
assert.equal(g.rows.length,5);assert.deepEqual(selectRows(g,60,-1).map(r=>r.fps),[54,35,57,42]);
assert.deepEqual(selectRows(g,60,0).map(r=>r.fps),[54,57]);
assert.deepEqual(selectRows(g,30,2).map(r=>r.fps),[28]);
assert.equal(selectRows(g,60,2).length,0);
assert.equal(a.mode,'');assert.equal(b.mode,'性能');
const data=pairRows(a,b);
assert.equal(data.length,9);
assert.equal(data[3].a.n,1620);assert.equal(data[3].b.name,'对局');
assert.equal(data[3].delta,b.rows[3].fps-a.rows[3].fps);
assert.deepEqual(pairRows(b,a).map(x=>x.delta),data.map(x=>-x.delta+0));
assert.throws(()=>pairRows(a,g));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.slice(1)}));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.map((v,i)=>i===4?{...v,n:15}:v)}));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.map((v,i)=>i===4?{...v,cap:30}:v)}));
assert.throws(()=>pairRows(a,{...b,rows:b.rows.map((v,i)=>i===4?{...v,name:'不同'}:v)}));
assert.throws(()=>pairRows(a,{...b,alerts:['错误']}));
assert.throws(()=>parse(second.replace(/^合计.*$/m,'')));
assert.throws(()=>parse(second.replace(/(合计 )\d+/,'$1x')));
assert.throws(()=>parse('not a report'));
console.log('PASS fixed 0.9.27 panel report, 30/60 limits, prior graphics logs, 9 matched scenes, incomplete, untrusted, mismatched and alert reports');
'''
 subprocess.run(['node','-'],input=(preamble+js+test).encode(),check=True)
if __name__=='__main__':main()
