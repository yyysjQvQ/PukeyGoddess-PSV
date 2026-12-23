"""Verify the panel transforms and alpha against the original data bank, without gameplay videos."""
from pathlib import Path
import argparse,sys,struct
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
from bank import tag
import cv2,numpy as np
import lz4.block as lz
class Bank:
    def __init__(self):
        self.f=(ROOT/'assets/art.bin').open('rb')
        magic,n=struct.unpack('<4sI',self.f.read(8))
        assert magic==b'PGV1'
        self.index={k:(o,m)for k,o,m in struct.iter_unpack('<III',self.f.read(12*n))}
    def pic(self,key):
        offset,n=self.index[tag(key)]
        self.f.seek(offset)
        w,h,kind=struct.unpack('<HHI',self.f.read(8))
        assert not kind
        data=lz.decompress(self.f.read(n-8),uncompressed_size=w*h*4)
        return np.frombuffer(data,'u1').reshape((h,w,4))
def read(p):
    data=p.read_bytes()
    assert data.startswith(b'P6\n960 544\n255\n') and len(data)==15+960*544*3,p.name
    return np.frombuffer(data[15:],'u1').reshape((544,960,3))
# Name, original illustration, expected pixel centre and width at 960 x 544.
# These anchors are independent of the C++ layout constants.
panels=[
 ('room-bed','040_010'),('room-talk','040_020'),('room-sleeve','040_030'),('room-reach','040_040'),
 ('room-chain','040_050',530.22,313.73,1034.37),('lost-start','020_010'),('lost-mid','020_020'),
 ('lost-last','020_025'),('door-hall','030_005'),('door-glance','030_010'),('door-farewell','030_020'),
 ('door-fold','030_040',502.68,197.51,729.),('door-open','030_050',502.68,197.51,729.),
 ('door-letter','030_060',502.68,197.51,729.),('angel-first','060_020'),('angel-next','060_010'),
 ('angel-last','060_030'),('seal-shot','050_070'),('seal-last','050_080'),
 ('prologue-decline','000_120',480,234.16,810.),('prologue-middle','000_120'),
 ('prologue-rest','000_120',480,311,810.),('prologue-full','000_120',480,272,960.)]
def check(folder):
    cv2.setNumThreads(3)
    bank=Bank()
    shadow=cv2.resize(bank.pic('fontShade'),(960,80),interpolation=cv2.INTER_LINEAR).astype('float32')
    borders=bank.pic('cutin')
    def img(k):return read(folder/(k+'.ppm'))
    def ncc(a,b):
        aa,bb=[v.astype('float32')for v in [a,b]]
        return float(cv2.matchTemplate(aa,bb,cv2.TM_CCOEFF_NORMED)[0,0])
    def edge(b):
        return ncc(b[120:397,5:62,:],borders[118:395,5:62,:3])
    bad=[]
    def expect(p,why):
        if not p:bad.append(why)
    # WB_ComicEvent uses a separate, wider slot for the toast. At 0.6s
    # the original already shows the last of the three distinct drawings.
    # Check that frame against the actual bank, then against the held art.
    with (ROOT/'assets/movie.bin').open('rb') as f:
        magic,n=struct.unpack('<4sI',f.read(8))
        assert magic==b'PGV1'
        files={k:(o,m)for k,o,m in struct.iter_unpack('<III',f.read(12*n))}
        off,n=files[tag('T_EVENT_010_090')]
        f.seek(off)
        data=f.read(n)
    w,h,rate,count,_=struct.unpack_from('<HHIII',data)
    assert (w,h,rate,count)==(768,432,24000,26)
    pos,size=struct.unpack_from('<2I',data,16+20*14)
    assert (pos,size)==struct.unpack_from('<2I',data,16+20*(count-1))
    pos+=16+20*count
    decoded=cv2.imdecode(np.frombuffer(data[pos:pos+size],np.uint8),cv2.IMREAD_COLOR)
    original=cv2.resize(cv2.cvtColor(decoded,cv2.COLOR_BGR2RGB),(660,300))
    frame=img('ref-meet-movie')
    still=img('ref-meet-illust')
    crop=np.s_[163:420,182:778]
    movieCorr=ncc(original[16:273,32:-32],frame[crop])
    stillCorr=ncc(bank.pic('T_EVENT_000_095')[138:395,182:778,:3],still[crop])
    handoff=ncc(frame[crop],still[crop])
    print(f'Toast 660x300 movie {movieCorr:.5f}, hold {stillCorr:.5f}, transition {handoff:.5f}')
    expect(movieCorr>.984,'toast movie crop')
    expect(stillCorr>.994,'toast illustration crop')
    expect(handoff>.978,'toast movie to illustration')
    stats=[]
    for name,key,*pose in panels:
        expected=bank.pic('T_EVENT_'+key)[:,:,:3]
        cx,cy,width=pose or [480,272,810]
        k=width/960.
        actual=img(name)
        target=cv2.warpAffine(expected,np.float32([[k,0,cx-480*k],[0,k,cy-270*k]]),(960,544))
        roi=np.s_[160:357,100:859] if name=='door-letter' else np.s_[160:422,100:859]
        score=ncc(target[roi],actual[roi])
        stats.append(score)
        expect(score>.967,f'{name} registration {score:.5f}')
        if name=='prologue-full':
            expect(ncc(target,actual)>.99,'clean view')
        else:expect(edge(actual)>.97,name+' frame')
        if name in ('lost-last','room-reach'):
            a=shadow[:,80:880,3:4]/255.
            q=target[75:155,80:880].astype('float32')
            blend=shadow[:,80:880,:3]*a+q*(1-a)
            visible=(q[:,:,0]>80)
            delta=np.abs(actual[75:155,80:880].astype('float32')-blend)
            err=np.median(delta[visible])
            print(f'{name} caption shading median error {err:.1f}')
            expect(err<6,name+' shadow')
    for key in ('soul-scene','ice-scene','ice-corridor','door-entry','door-corridor','door-palm','angel-message'):
        p=img(key)
        expect(edge(p)>.97,key+' frame')
        expect(p[170:420,235:700].std()>8,key+' content')
    for name,x,y,w,h,red in [('soul-scene',488,331,192,218,True),('ice-corridor',496,290,214,278,False)]:
        a=img(name).astype('int16')
        mask=a[:,:,0]-a[:,:,1]>57 if red else a[:,:,2]-a[:,:,0]>29
        l,t,r,b=x-w//2,y-h//2,x+w//2,y+h//2
        yy,xx=np.nonzero(mask[t:b,l:r])
        expect(len(xx)>4000 and abs(xx.mean()+l-x)<26 and abs(yy.mean()+t-y)<36,name+' position and colour')
        expect(a[88:136,302:670].max()>190,name+' top caption')
    fall=img('fall-red')[220:322,340:620].astype('int16')
    expect((fall[:,:,0]-fall[:,:,1]>100).sum()>500,'red death title')
    print(f'{len(stats)} transformed illustrations, lowest central RGB correlation {min(stats):.5f}')
    if bad:raise SystemExit('FAIL: '+', '.join(bad))
    print('Comic art, transparency, clean view, two spirits and death title verified.')
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--folder',type=Path,default=ROOT/'work/emulator/portable/fs/ux0/data/PGST00001')
    check(ap.parse_args().folder)

