"""Check a few colour, alignment and movement landmarks on rendered RGB frames."""
import argparse,struct
from check_comics import ROOT,Bank,read,tag,cv2,np,lz

def check(folder):
    bank=Bank()
    def img(k):return read(folder/(k+'.ppm'))
    def pose(k):
        offset,n=bank.index[tag(k)]
        bank.f.seek(offset)
        w,h,kind=struct.unpack('<HHI',bank.f.read(8))
        assert kind&0x80000000
        data=lz.decompress(bank.f.read(n-8),uncompressed_size=w*h*4)
        return (kind>>16)&32767,kind&65535,np.frombuffer(data,'u1').reshape((h,w,4))
    def locate(target,template,alpha,scale,tx,ty):
        h,w=alpha.shape
        ys,xs=np.where((alpha>225)&(np.arange(h)[:,None]*scale+ty<431)&(np.arange(h)[:,None]*scale+ty>73))
        col=np.int32(np.rint(tx+(xs+.5)*scale-.5))
        row=np.int32(np.rint(ty+(ys+.5)*scale-.5))
        src=template[ys,xs].astype('float32')
        samples=target[row,col]
        return float(np.corrcoef(src.mean(1),samples.mean(1))[0,1]),src,samples
    for name,key in [('ref-first-win','0009_2K'),('ref-first-lean','0010'),('ref-first-dust','0035')]:
        u,v,data=pose('T_FAM_PUKE_A_02_BACK_'+key)
        frame=img(name)
        k=977.6/800
        score,src,found=locate(frame,data[:,:,:3],data[:,:,3],k,-8.8+u*k,-37.05+v*k)
        print(f'{name} body correlation {score:.5f}')
        assert score>.89,name
        if key=='0009_2K':
            # Avoid transparent clothing edges and sample only the two
            # opaque colour ranges measured on the source art.
            for nominal,want in [([223,154,173],[247,151,174]),([84,65,75],[66,61,65])]:
                match=np.max(np.abs(src-np.float32(nominal)),axis=1)<5
                median=np.median(found[match],axis=0)
                print('  RGB',median.astype(int),'from',match.sum(),'opaque samples')
                assert match.sum()>300 and max(abs(median-np.float32(want)))<13
    # The generic table poses use the same projected canvas as the
    # first scripted victory, but different cells and durations.
    for name,part in [('collapse','01_BACK_0014'),('slump','01_BACK_0028'),
                      ('recover-lean','02_BACK_0017'),('recover-rest','02_BACK_0035')]:
        u,v,data=pose('T_FAM_PUKE_A_'+part)
        k=977.6/800
        frame=img('ref-'+name)
        tx,ty=-8.8+u*k,-37.05+v*k
        # The board covers the hair on the right. Only the part to
        # its left can be compared directly to the character plate.
        opacity=data[:,:,3].copy()
        opacity[:,tx+np.arange(data.shape[1])*k>=645]=0
        score,src,found=locate(frame,data[:,:,:3],opacity,k,tx,ty)
        print(f'{name} visible body correlation {score:.5f}, {len(src)} samples')
        assert len(src)>24000 and score>.92,name
        if name=='recover-lean':
            # Second table, Level 2 at 1047.98 s. Keep the white tips
            # white while preserving the original blush and dark seams.
            for nominal,want in [([223,154,173],[253,171,200]),([235,176,179],[253,200,212]),
                                 ([255,241,245],[253,253,253]),([84,65,75],[58,41,48])]:
                match=np.max(np.abs(src-np.float32(nominal)),axis=1)<5
                median=np.median(found[match],axis=0)
                print('  level 2 RGB',median.astype(int),'from',match.sum(),'opaque samples')
                assert match.sum()>300 and max(abs(median-np.float32(want)))<13
    end=img('ref-first-return')
    assert end[145:355,358:599].std()>32 and end[117:307,341:591,0].mean()>96
    def mark(name):
        s=img(name)[269:377,520:627]
        y,x=np.nonzero((s[:,:,0]>153)&(s[:,:,1]<38)&(s[:,:,2]<160))
        return len(x),x.mean()+520 if len(x) else 0,y.mean()+269 if len(x) else 0
    assert mark('ref-discard')[0]<32
    for name,cy in [('ref-mark',313),('ref-discard-ready',338),('ref-discard-snap',338)]:
        n,x,y=mark(name)
        print(f'{name} check mark at {x:.2f} {y:.2f}, {n} pixels')
        assert 410<n<810 and abs(x-561)<3 and abs(y-cy)<3
    area=np.s_[350:395,475:517]
    assert img('ref-mark')[area].mean()<img('ref-discard')[area].mean()*.55
    burn=img('ref-discard-burn')[305:422,436:580].astype('int16')
    assert ((burn[:,:,0]>181)&(burn[:,:,0]-burn[:,:,1]>27)&(burn[:,:,1]-burn[:,:,2]>32)).sum()>350
    assert mark('ref-discard-burn')[0]<32
    # The fire enters on the right, breaks through the face, and
    # extinguishes. Reject a row of disconnected dots or a stale card.
    fronts=[]
    for tick in range(0,20,2):
        rgb=img(f'burn-stage-{tick:02d}')[295:419,450:579].astype('int16')
        r,g,b=rgb.transpose(2,0,1)
        hot=(r>180)&(g>52)&(g>b+23)&(r>g+18)
        fronts.append([int(hot[:,i:i+43].sum()) for i in (0,43,86)])
    assert fronts[1][2]>190 and fronts[1][0]<65,fronts
    assert min(fronts[4])>65 and fronts[5][0]>195,fronts
    assert sum(fronts[-1])<35 and fronts[-2][1]>105,fronts
    print('Discard hot pixels (left, centre, right):',fronts)
    # The warning depends on the active card requirement.
    for key,red in [('ref-hand',True),('ref-inspect',True),('ref-hand-double',False),('ref-hand-tax',False)]:
        rgb=img(key)[511:534,424:538].astype('int16')
        r,g,b=rgb.transpose(2,0,1)
        a=((r>85)&(r>g+55)&(b<70)).sum()
        w=((r>140)&(g>140)&(b>140)).sum()
        assert (a>130 and w<5) if red else (w>130 and a<5),(key,a,w)
    print('Two unmet and two met card requirements use the reference colours.')
    card=img('ref-trick-book')
    for key,x,y in [('card1_1',162,164.75),('cardback',798,335.25)]:
        art=bank.pic(key)[:,:,:3]
        h,w=art.shape[:2]
        sx,sy=85/w,150.5/h
        a=cv2.warpAffine(art,np.float32([[sx,0,40-42.5+(sx-1)/2],[0,sy,72+y-round(y)-75.25+(sy-1)/2]]),(80,144))
        region=card[round(y)-86:round(y)+86,x-51:x+51]
        _,score,_,(x0,y0)=cv2.minMaxLoc(cv2.matchTemplate(region,a,cv2.TM_CCOEFF_NORMED))
        print(f'{key} centre {x+x0-11} {y+y0-14}, score {score:.4f}')
        assert abs(x0-11)<=1 and abs(y0-14)<=1 and score>.94
    token=cv2.resize(bank.pic('coinFace')[:,:,:3],(130,131))
    for k,y in [('ref-flip-bounce',287),('ref-flip-water',272)]:
        result=img(k)[175:395,398:584]
        _,s,_,(x0,y0)=cv2.minMaxLoc(cv2.matchTemplate(result,token,cv2.TM_CCOEFF_NORMED))
        print(f'{k} centre {x0+463} {y0+240.5}, score {s:.4f}')
        assert s>.83 and abs(x0+463-480)<1.1 and abs(y0+240.5-y)<1.1
    for name,key in [('ref-rule-hold','0012'),('ref-rule-art','0030')]:
        u,v,data=pose('T_FAM_TRICK_TYPE-BOTTLE_'+key)
        k=540/800
        # The square is stored in a trimmed 800 x 450 interim coordinate
        # space. Compare only the part that is fully opaque.
        x=210+u*k;y=2+v*1.2
        expected=cv2.warpAffine(data,np.float32([[k,0,x+(k-1)/2],[0,1.2,y+.1]]),(960,544))
        valid=expected[:,:,3]>=249
        score=np.corrcoef(img(name)[valid].reshape(-1),expected[valid,:3].reshape(-1))[0,1]
        print(f'{name} colour crop correlation {score:.5f}')
        assert score>.94
    # Reconstruct the original cut-in from the bank, using its own
    # source canvas. Check opaque pixels without sampling the lamp behind it.
    expectedCuts=[
        ('sudden','BOTTLE'),
        ('endtimes','BOTTLE'),
        ('chaos','CARD'),
        ('fog','CARD'),
        ('limit','CARD'),
        ('tax','RULE'),
        ('double','RULE'),
        ('bottle-card','BOTTLE-CARD'),
        ('rule-rule','RULE-RULE'),
        ('bottle-rule','BOTTLE-RULE'),
        ('rule-bottle','BOTTLE-RULE'),
        ('rule-card','RULE-CARD'),
        ('bottle-bottle','BOTTLE-BOTTLE'),
        ('card-card','CARD-CARD'),
    ]
    failed=[]
    for name,key in expectedCuts:
        src='T_FAM_TRICK_TYPE-'+key+('11' if '-' in key else '_0012')
        u,v,data=pose(src)
        w=540 if key in ('BOTTLE','CARD') else 960
        k=w/800
        x=480-w*.5+u*k;y=2+v*1.2
        expected=cv2.warpAffine(data,np.float32([[k,0,x+(k-1)/2],[0,1.2,y+.1]]),(960,544))
        valid=(expected[:,:,3]>=249)&(np.arange(544)[:,None]>=61)
        assert np.count_nonzero(valid)>4500,(name,np.count_nonzero(valid))
        score=np.corrcoef(img('ref-cut-'+name)[valid].reshape(-1),expected[valid,:3].reshape(-1))[0,1]
        print(f'Offer {name:16} {key:14} {score:.5f}')
        if not score>.94:failed.append(name)
    assert not failed,failed
    print('14 rule offers, nine animation sheets, single and double canvases verified.')
    # The first exchange in the second match has an explicit line break.
    # Measure both baselines and compare the letter-by-letter prefix.
    def bounds(name,top,bottom):
        rgb=img('ref-cut-'+name)
        ys,xs=np.where(rgb[top:bottom,287:679].min(axis=2)>206)
        assert len(xs)>55,(name,'no visible subtitle',top)
        b=np.array([xs.min()+287,ys.min()+top,xs.max()+287,ys.max()+top])
        print('Proposal',name,'subtitle',*b)
        return b
    first=bounds('first',20,49)
    second=bounds('first',49,69)
    prefix=bounds('writing',20,49)
    assert np.max(np.abs(first-[368,28,548,42]))<=6
    assert np.max(np.abs(second-[369,51,584,64]))<=6
    assert abs(first[0]-prefix[0])<=1 and 95<=prefix[2]-prefix[0]<=116
    assert (img('ref-cut-writing')[49:69,355:598].min(axis=2)>206).sum()<18
    print('Proposal wraps, prefix position and glyph advance verified.')

    print('Victory, discard stages, trick list, coin bounce and cut-in verified.')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--vita',action='store_true')
    args=ap.parse_args()
    check(ROOT/('work/emulator/portable/fs/ux0/data/PGST00001' if args.vita else 'build/screens'))
