"""Read the PGST main-thread breadcrumbs from a local Vita core.

Only this app's explicit record inside its thread stack is reported. The
reader does not upload data or read unrelated process memory or system notes.
"""
from pathlib import Path
import argparse, gzip, struct

MAGIC = (b'PGST-GXM-14\0',b'PGST-GXM-15\0',b'PGST-GXM-16\0',b'PGST-GXM-17\0')
RECORD = struct.Struct('<12s11I')
LIMIT = 48 << 20
SCREENS = 'Notice Logo Title Difficulty Opening Script Explore Bar Soul Memo Battle Result Ending Credits'.split()
LAYERS = 'None Pause Settings Book Guide Confirm Jump Status Backlog Inspect Challenge Link ItemRead'.split()
PHASES = 'Start Bottle BottlePick Shuffle Hand Target FlipCoin Skill Glass Reveal Cheers Drink Judge DrawCards Discard Cutin Rules RulesPick KissAction SkillEffect CoinResult'.split()
LENSES = 'None Focus Sip Score Scene'.split()
STAGES = 'Init Update DisplayWait Start Draw End Finish Composite Swap Pace'.split()

def records(raw):
    if len(raw)<52 or raw[:6]!=b'\x7fELF\x01\x01' or struct.unpack_from('<HH',raw,16)!=(4,40):
        raise ValueError('Expected a 32-bit ARM ELF core')
    ph=struct.unpack_from('<I',raw,28)[0]
    size,n=struct.unpack_from('<HH',raw,42)
    if size!=32 or n>2048 or ph+n*size>len(raw):
        raise ValueError('Invalid program header table')
    stacks=[]
    main=None
    for i in range(n):
        kind,at,va,_,count,_,_,_=struct.unpack_from('<8I',raw,ph+i*size)
        if at+count>len(raw):
            raise ValueError('Truncated segment')
        if kind==1:
            stacks.append((at,va,count))
        if kind==4 and count>=100 and raw[at+12:at+28].rstrip(b'\0')==b'THREAD_INFO':
            th=at+28
            _,num=struct.unpack_from('<II',raw,th)
            p=th+8
            for _ in range(min(num,1024)):
                if p+68>at+count:break
                step=struct.unpack_from('<I',raw,p)[0]
                if step<68 or p+step>at+count:break
                if raw[p+8:p+40].split(b'\0')[0] in (b'PGST00001',b'PGST90001'):
                    main=struct.unpack_from('<II',raw,p+56)
                    break
                p+=step
    if not main:
        raise ValueError('Missing PGST main thread')
    base,length=main
    hits=set()
    for at,va,n in stacks:
        lo=at+max(0,base-va)
        hi=at+min(n,base+length-va)
        if hi-lo<RECORD.size:continue
        pos=lo
        while (pos:=raw.find(b'PGST-GXM-',pos,hi))!=-1:
            if pos+RECORD.size<=hi and not ((va+pos-at)&3):
                rec=RECORD.unpack_from(raw,pos)
                magic,frame,screen,layer,phase,lens,stage,draws,pool,art,skips,error=rec
                if (magic in MAGIC and 0<frame and screen<len(SCREENS) and
                    layer<len(LAYERS) and phase<len(PHASES) and lens<len(LENSES) and
                    0<stage<len(STAGES) and pool<=1048576 and draws<100000):
                    hits.add(rec)
            pos+=1
    return sorted(hits,key=lambda r:r[1],reverse=True)

def read(path):
    if path.stat().st_size>LIMIT:raise ValueError('File too large')
    with path.open('rb') as f:
        zipped=f.read(2)==b'\x1f\x8b'
    with (gzip.open(path,'rb') if zipped else path.open('rb')) as f:
        raw=f.read(LIMIT+1)
    if len(raw)>LIMIT:raise ValueError('Expanded core too large')
    return records(raw)

def line(rec):
    magic,frame,screen,layer,phase,lens,stage,draws,pool,art,skips,error=rec
    return (f"{magic[:-1].decode()} frame={frame} screen={SCREENS[screen]} "
            f"layer={LAYERS[layer]} phase={PHASES[phase] if SCREENS[screen]=='Battle' else '-'} "
            f"lens={LENSES[lens]} stage={STAGES[stage]} draws={draws} pool={pool} "
            f"artKiB={art//1024} skips={skips} rc=0x{error:08x}")

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('dump',type=Path)
    try:
        info=read(parser.parse_args().dump)
    except (ValueError,OSError,EOFError,struct.error) as error:
        parser.error(str(error))
    if not info:print('No live PGST trace. Builds before 0.9.14 have no marker.')
    for record in info:print(line(record))
