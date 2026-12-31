"""Check the packed Vita tracks against a fresh conversion of local game audio."""
from concurrent.futures import ThreadPoolExecutor
from collections import Counter
import hashlib,struct,tempfile,subprocess
from pathlib import Path
import sound
from validate_assets import entries,tag

def intro_signature(path):
    # Compare the decoded audio for the three localized picture tracks.
    # The game shares one soundtrack only if the underlying samples agree.
    cmd=['ffmpeg','-nostdin','-v','error','-threads','1','-i',str(path),
         '-map','0:a:0','-vn','-ar','24000','-ac','2','-f','s16le','-']
    raw=subprocess.check_output(cmd)
    assert raw and len(raw)%4==0
    return len(raw)//4,hashlib.sha256(raw).digest()

def verify():
    sources=[p for p in (sound.RAW/'Audio').rglob('*.uasset') if p.with_suffix('.ubulk').is_file()]
    openings=sorted((sound.RAW/'Movie').rglob('T_PRERENDER_OP_*.mp4'))
    assert len(openings)==3
    signatures={p.stem:intro_signature(p) for p in openings}
    print('Opening pictures',[(k,v[0]) for k,v in signatures.items()],'distinct decoded audio',len(set(signatures.values())))
    sources+= [next(p for p in openings if p.stem=='T_PRERENDER_OP_SC')]
    packed=dict(entries('sound'))
    assert len(sources)==len(packed)==891 and set(packed)=={tag(sound.key(p)) for p in sources}
    old=sound.OUT
    target=Path(tempfile.mkdtemp(prefix='audio-check-',dir=sound.WORK)).resolve()
    sound.OUT=target
    def check(p):
        key=sound.key(p)
        dest=target/(key+'.ima')
        assert dest.resolve().parent==target and not dest.exists()
        sound.convert(p)
        encoded=dest.read_bytes()
        ch,frames,n=struct.unpack_from('<3I',encoded)
        assert frames>0 and n+12==len(encoded) and n%1024==0
        assert ch==(2 if p.suffix=='.mp4' or p.parent.name in ('BGM','ME') else 1)
        if encoded!=packed[tag(key)]:
            raise ValueError(f'Packed audio differs from supplied source {key}')
        dest.unlink()
        return 'Opening' if p.suffix=='.mp4' else p.parent.name
    counts=Counter()
    try:
        with ThreadPoolExecutor(max_workers=2) as pool:
            for i,group in enumerate(pool.map(check,sorted(sources)),1):
                counts[group]+=1
                if i%100==0:print('Verified',i,'tracks')
    finally:
        sound.OUT=old
        if not any(target.iterdir()):target.rmdir()
    print('Bit-exact fresh conversions',sum(counts.values()),sorted(counts.items()))
    if len(set(signatures.values()))!=1:
        raise ValueError('Check the three localized opening audio streams individually')
if __name__=='__main__':verify()
