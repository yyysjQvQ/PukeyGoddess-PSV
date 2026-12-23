"""Read the unscaled comic art, movement, dialogue and Paper2D transforms."""
from pathlib import Path
import struct
from table_motion import pkg
from chobi import script

def generate(dst):
    ui=pkg('WB_ComicEvent')
    frames=[]
    for name,r in ui.ex:
        if name.startswith('CanvasPanelSlot_') and len(r)==54:
            child=struct.unpack_from('<i',r,len(r)-8)[0]
            if ui.ex[child-1][0] in ('KeyLayer','ScaleBox_0'):
                frames.append(struct.unpack_from('<4f',r,8))
    assert len(frames)==2 and len(set(frames))==1
    l,t,r,b=frames[0]
    assert l==r and t==b and l>0 and t>0
    # The absolute offsets use the canvas bounds. Scale-to-fill keeps the
    # original 16:9 art centred in the clipped region behind the common frame.
    w,h=(1920-l-r)*.5,(1080-t-b)*.5
    art=w*9/16
    assert w>0 and 0<h<=art
    def records(key,command):
        package=pkg('CS_EVENT_'+key)
        return [(asset,package.ex[i-1][1])for i,_,kind,asset,*_ in script(package)if kind==command]
    def transforms(key):
        return [r for s,r in records(key,'MoveComicImage')]
    def position(key,n):
        rows=records(key,'SetComicDialoguePosition')
        r=rows[n][1]
        assert len(r)==22
        x,y=struct.unpack_from('<dd',r,2)
        return x*9.6,2+y*5.4
    def number(x):return '%.6ff'%x
    out=['// Generated from WB_ComicEvent and its PC scripts by tools/comic_layout.py.',
         '#pragma once','namespace pg {namespace comic {',
         'struct Plate {float x,y,w,h;};','struct Fire {float x,y,side;};']
    def decl(typ,name,*args):
        out.append('constexpr '+typ+' '+name+'={'+','.join(map(number,args))+'};')
    def plate(name,x=0,y=0,z=1):
        decl('Plate',name,480+w*x*.01,272+h*y*.01,w*z,art*z)
    plate('normal')
    # The toast uses the movie brush, nested in two ScaleBoxes. Its
    # height is bounded by the outer slot and its width by the brush.
    # Follow the links instead of relying on export order or auto IDs.
    def child(r):
        return ui.ex[struct.unpack_from('<i',r,len(r)-8)[0]-1]
    movie,=[r for k,r in ui.ex if k.startswith('CanvasPanelSlot_') and len(r)==82
            and child(r)[0].startswith('ScaleBox_') and len(child(r)[1])==18]
    sy,slotW,slotH=struct.unpack_from('<3f',movie,8)
    def boxChild(box):
        name,r=box
        assert name.startswith('ScaleBox_')
        assert len(r) in (18,21)
        slotOffset=6 if len(r)==18 else 8
        name,slot=ui.ex[struct.unpack_from('<i',r,slotOffset)[0]-1]
        assert name.startswith('ScaleBoxSlot_')
        return child(slot)
    key,brush=boxChild(boxChild(child(movie)))
    assert key=='Image' and len(brush)==32
    brushW,brushH=struct.unpack_from('<2f',brush,11)
    assert 0<brushW<slotW and slotH<=brushH<=slotH+1
    decl('Plate','meet',480,272+sy*.5,brushW*.5,slotH*.5)
    # The artwork has its own matte. Its active area starts at row 122
    # on the prepared 960 x 540 texture.
    decl('float','meetHoldTop',272+sy*.5-slotH*.25-122)
    shadow,=[i+1 for i,(key,_) in enumerate(ui.ex) if key=='DialogueShadow']
    slot,=[r for k,r in ui.ex if k.startswith('CanvasPanelSlot_') and len(r)==47 and
           struct.unpack_from('<i',r,len(r)-8)[0]==shadow]
    sy,sh=struct.unpack_from('<ff',slot,9)
    assert 143<sy<149 and sh==160
    decl('float','shadowTop',2+sy*.5)
    decl('float','shadowHeight',sh*.5)
    a,b=transforms('000_01')
    assert len(a)==22 and len(b)==28
    x0,y0=struct.unpack_from('<dd',a,2)
    x1,y1,duration=struct.unpack_from('<ddf',b,4)
    assert x0==x1==0 and y0<y1 and duration>0
    decl('float','fromY',272+y0*h*.01)
    decl('float','toY',272+y1*h*.01)
    decl('float','motionSeconds',duration)
    for k,name,count in [('100_00','chains',1),('END02_00','paper',3)]:
        rows=transforms(k)
        assert len(rows)==count and len(set(rows))==1 and len(rows[0])==26
        plate(name,*struct.unpack_from('<ddf',rows[0],2))
    for k,n,name,asset in [('090_00',0,'room','SpecialTrick_070'),
                            ('END03_00',0,'palm','PassiveSpecial'),
                            ('END03_00',1,'corridor','PassiveSpecial')]:
        path,raw=records(k,'ShowComicFlipbook')[n]
        assert path.endswith(asset)
        x,y,scale=struct.unpack_from('<ddf',raw,len(raw)-24)
        decl('Fire',name,480+(x-50)*.01*w,272+(y-50)*.01*art,scale*.01*art)
    decl('float','roomY',position('090_00',0)[1])
    cx,cy=position('END02_00',0)
    decl('float','letterX',cx)
    decl('float','letterY',cy)
    decl('float','centerY',position('END10_00',0)[1])
    decl('float','introY',position('200_00',0)[1])
    out.append('}}')
    dst.write_text('\n'.join(out)+'\n',encoding='utf8')
    print('Comic slot %.2f x %.2f, three sprite anchors, six picture moves.'%(w,h))

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/comic_layout.inc')

