"""Check the read-only, offline journal viewer with Node. No player saves."""
from pathlib import Path
import argparse, base64, json, struct, subprocess

ROOT = Path(__file__).resolve().parents[1]
PAGE = ROOT/'diagnostic/存档自检.html'


def fixture(version=5, seq=2, *, empty=False, bad=None):
    """Known v3/v4/v5 wire positions. Offsets exclude the 16-byte header."""
    raw = bytearray({3:388, 4:440, 5:816}[version])
    def put(off, val):
        struct.pack_into('<I', raw, off, val & 0xffffffff)
    for i, v in enumerate([90,70,100,88,2,5,0,2,78,5,1,0,1,60,0]):
        put(i*4, v)
    put(384,seq)
    for base in [60]+([440] if version==5 else []):
        put(base,7)
        put(base+4,11)
        put(base+8,508 if base==60 else 71)
        run=base+72
        put(run,1)
        put(run+4,int(base==440))
        put(run+8,8 if base==60 else 37)
        put(run+12,3)
        visit=run+172
        put(visit+36,-1)
        for k in range(6):
            put(visit+8+k*4,-1)
        put(base+320,0 if empty else (2 if base==60 else 1))
    if bad:
        for i,v in bad.items(): put(i,v)
    h=2166136261
    for b in raw:h=((h^b)*16777619)&0xffffffff
    return base64.b64encode(struct.pack('<4I',0x53554750,version,len(raw),h)+raw).decode('ascii')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fixtures',type=Path,help='A build/upgrade-* test output from check_saves.ps1')
    args=parser.parse_args()
    html=PAGE.read_text('utf-8-sig')
    assert all(term not in html.lower() for term in ['<iframe','fetch(','xmlhttprequest','localstorage','innerhtml','http://','https://','sendbeacon','eval('])
    js=html.split('<script>',1)[1].split('// DOM',1)[0]
    fixtures={str(v):fixture(v) for v in (3,4,5)}
    fixtures.update(old=fixture(seq=1),latest=fixture(seq=3),empty=fixture(empty=True),roll=fixture(seq=0),
                    tail=fixture(seq=0xffffffff),same=fixture(bad={68:832}),slow=fixture(bad={52:30}),
                    post=fixture(bad={380:6,388:1,392:8,396:2,400:4,412:14,416:17,432:7}))
    invalid=[{52:40},{60:0},{64:9999},{44:2},{380:8},{380:6},{136:1},{60+72+8:0},
             {440+72+12:7},{440+72+172+8:22},{132+172+56:0x7FC00000},{132+172+36:19},
             {132+48:5},{132+148:513},{132+160:4*256},{132+160:20*65536}]
    bad=[fixture(bad=obj) for obj in invalid]
    previous=[]
    if args.fixtures:
        folder=args.fixtures.resolve(strict=True)
        assert folder.parent==ROOT/'build' and folder.name.startswith('upgrade-')
        for f in folder.glob('old*/fixtures/fixture-*-progress-a.dat'):
            assert f.resolve().is_relative_to(folder) and f.stat().st_size<=832
            previous.append(base64.b64encode(f.read_bytes()).decode('ascii'))
        assert previous
    src="const F="+json.dumps(fixtures)+", bad="+json.dumps(bad)+", previous="+json.dumps(previous)+";\n"
    test=r'''
const assert=require('node:assert/strict');
const bytes=s=>new Uint8Array(Buffer.from(s,'base64'));
const load=s=>inspect(bytes(s));
for (const x of [...Object.values(F),...previous]) assert.equal(load(x).state,'ok',x.slice(0,20));
for (const x of bad) assert.equal(load(x).state,'bad');
assert.equal(load(F[3]).story.level,7);
assert.equal(load(F[4]).challenge,null);
assert.equal(load(F[5]).challenge.round,37);
assert.equal(load(F[5]).story.tier,3);
assert.equal(load(F.empty).story,null);
const a=load(F[5]), b=load(F.old), now=load(F.latest), other=load(F.same);
const which=(...args)=>choose(...args).index;
assert.equal(which(a,b,null),0);
assert.equal(which(null,b,a),1);
assert.equal(which(b,a,now),1);
assert.equal(which(null,null,a),2);
assert.equal(which(null,null,null),-1);
assert.equal(which(load(F.tail),load(F.roll),null),1);
assert.equal(which(load(F.roll),load(F.tail),null),0);
const src=bytes(F[5]);
assert.equal(inspect(src,4096).state,'bad');
let future=src.slice();future[4]=6;let newer=inspect(future);
assert.equal(newer.state,'future');
assert(choose(newer,b,a).protect&&choose(a,b,newer).protect);
assert(choose({state:'io'},b,a).protect);
for(let cut=0;cut<src.length;cut++){
 const torn=inspect(src.slice(0,cut));assert.equal(torn.state,'bad');
 assert.equal(which(torn,b,null),1);
 assert.equal(which(torn,b,a),cut>=16?2:1);
 assert.equal(which(torn,b,other),1);
}
let n=0;
for(let k=16;k<src.length;k++) for(let bit=1;bit<256;bit*=2){
 const copy=src.slice();copy[k]^=bit;
 const torn=inspect(copy);assert.equal(torn.state,'bad');
 assert.equal(which(torn,b,a),2);assert.equal(which(torn,b,now),1);
 ++n;
}
assert.equal(which(inspect(src.slice(0,3)),inspect(src.slice(0,4)),null),-1);
console.log('PASS offline journal viewer v3/v4/v5, sequence wrap, '+src.length+' cuts, '+n+' payload bits, '+bad.length+' invalid states, '+previous.length+' previous-writer snapshots.');
'''
    subprocess.run(['node','-'],input=(src+js+test).encode(),check=True)


if __name__=='__main__': main()
