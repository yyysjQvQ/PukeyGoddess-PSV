"""Bake the original key pivots and common search widget dimensions.
This exports only the geometry. All three illustrations already exist
in art.bin as tightly cropped RGBA images.
"""
import math,struct
from pathlib import Path
from chobi import script
from sprites import texture
from table_motion import pkg

def generate(dst):
    keys=['T_KEY_I_00_SilverKey','T_KEY_I_01_GoldKey','T_KEY_I_02_GoddessKey']
    def floats(raw,pos,n=1):
        return struct.unpack_from('<%df'%n,raw,pos)
    def widget(k):
        q=pkg(k)
        return q,dict(q.ex)
    def shot(k,command):
        q=pkg(k)
        record,=[r for r in script(q) if r[2]==command]
        return record[3].split('/')[-1],q.ex[record[0]-1][1]
    out=['// Regenerate with tools/item_layout.py. Coordinates include both border rows.',
         '#pragma once','namespace pg {namespace itemLayout {',
         'struct Pose {float x,y,height,rotation;};']
    def pose(name,k,x,y,height,deg):
        # Rotate the centre of the trimmed bounds around the original
        # texture centre, before projecting it onto the Vita screen.
        im=texture(k)
        assert im.size==(900,1600)
        l,t,r,b=im.getbbox()
        a=math.radians(deg);s=height/im.height
        dx,dy=(l+r-im.width)*.5*s,(t+b-im.height)*.5*s
        tx=x+math.cos(a)*dx-math.sin(a)*dy
        ty=y+math.sin(a)*dx+math.cos(a)*dy
        return ' {%.6ff,%.6ff,%.6ff,%.8ff}, // %s %s'%(tx,ty,(b-t)*s,a,name,k)
    def number(tag,value):
        out.append('constexpr float '+tag+'=%.6ff;'%value)
    out+=['constexpr Pose palm[]={']
    for i,slug in enumerate(['Silver','Gold']):
        path='CS_Search_GetKey_'+slug
        k,b=shot(path,'ShowScreenImage')
        assert k==keys[i] and len(b)==64
        x,y,h,rot,_=struct.unpack_from('<dd3f',b,32)
        assert shot(path,'ShowItemGet')[0]==k
        _,offset=shot(path,'SetCameraOffset')
        assert struct.unpack_from('<d',offset,3)[0]==-60
        out.append(pose('hand',k,x*9.6,2+y*5.4,h*5.4,rot))
    out.append('};')
    # SpawnActor places a pivot in the world. The plane beneath the pivot
    # still has a translation, a pitch and an uncropped 9:16 UV rectangle.
    # Preserve these before applying the same trim used by art.bin.
    world=[]
    def drop(scriptName,n,actor):
        q=pkg(scriptName)
        ref,=[r for r in script(q) if r[2]=='SpawnActor' and r[3]==actor]
        spawn=q.ex[ref[0]-1][1]
        assert len(spawn)==92
        x,y,z,p,yaw,roll=struct.unpack_from('<6d',spawn,32)
        assert (p,yaw,roll)==(0,90,0)
        _,b=widget(actor)
        pivot,=struct.unpack_from('<d',b['KeyImagePivot_GEN_VARIABLE'],18)
        _,dx,dz,angle,ry,rr,sx,sy,sz=struct.unpack_from('<9d',b['KeyImage_GEN_VARIABLE'],395)
        assert ry==-90 and rr==90 and abs(sx/sy-9/16)<.00001
        # The PC drop is seen just behind the table lip. Account for the
        # small separation between the lettered plane and the eye cut.
        unit=480/math.tan(math.radians(35))/(2.5-y)
        world.append(pose('counter',keys[n],480+(x-dx)*unit,
                          272+(165-z-dz-pivot)*unit,100*sy*unit,-angle))
        k,raw=shot(scriptName,'WaitPickKeyItems')
        off=raw.index(struct.pack('<ff',120,.5))
        lift,span=floats(raw,off,2)
        return unit*lift,span
    for i,slug in enumerate(['Silver','Gold']):
        drop('CS_EVENT_110_00',i,'BP_EVE110_Key_'+slug)
    lift,duration=drop('CS_EVENT_GoddessFragment_00',2,'BP_EVE_GoddessFragment')
    out+=['constexpr Pose counter[]={']+world+['};']
    number('dropDistance',lift);number('touchDown',duration*.5)
    def waits(k):
        q=pkg(k)
        return [floats(q.ex[r[0]-1][1],2)[0] for r in script(q) if r[2]=='Wait']
    pre,hold,between,after=waits('CS_EVENT_GoddessFragment_00')
    number('intro',pre);number('hold',hold);number('after',after);number('between',between)
    sfx,duck,fly=waits('CS_EVENT_110_03')
    number('sound',sfx);number('duck',sfx+duck);number('dust',sfx+duck+fly)
    # The first win uses a distinct front/back track. Its effect trigger
    # is attached to the third pose, not to the start of the dialogue.
    offset=[]
    for i in range(3):
        q=pkg('DA_FamAnim_Event_010_0'+str(i))
        key,raw=q.ex[1]
        assert key.startswith('BP_FamAnim_Offset') and len(raw)==30
        offset.append(struct.unpack_from('<ddd',raw,2))
    assert len(set(offset))==1 and offset[0]==(0,0,5)
    effect=q.ref(struct.unpack_from('<i',q.ex[0][1],-8)[0])
    assert effect=='CS_EVENT_010_01'
    fire,=waits(effect)
    asset,_=shot(effect,'SpawnEffect')
    assert asset=='NS_Firefly_Fam'
    greet,pause,linger,search=waits('CS_EVENT_010_00')
    number('firstGreeting',greet)
    number('firstDust',fire);number('firstWait',pause);number('firstLinger',linger)
    # The ordinary fall, recovery and first victory use the same
    # 800x450 canvas. Registration of both layers in the 16:9 shot
    # gives (480,235.9) and width 977.6 before letterboxing.
    number('firstW',977.6);number('firstTop',2+235.9-977.6*9/32)
    # Follow the static mesh component back through KeyImagePivot to
    # the placed root. The key on the bar need not share the drop angle.
    from mesh import mapfile
    stage=mapfile('InteractObject')
    def export(i,expected):
        n,raw=stage.ex[i-1]
        assert n==expected,(n,expected)
        return raw
    out+=['struct Display {float x,y,z,w,h,angle,pivotX;};','constexpr Display display[]={']
    for i,slug in enumerate(['SilverKey','GoldKey','GoddessKey']):
        material='MI_KEY_I_%02d_%s'%(i,slug)
        rawrefs={r.split('/')[-1] for r in pkg(material).refs}
        assert rawrefs=={keys[i],'BaseM_UnLitMasked_RemovePostProcess'},rawrefs
        link,=[-j-1 for j in range(len(stage.imports)) if stage.ref(-1-j)==material]
        slot,=[(idx,data)for idx,(name,data)in enumerate(stage.ex,1)
               if name=='KeyImage' and struct.pack('<i',link) in data]
        index,raw=slot
        pos=len(raw)-93
        pivot,=struct.unpack_from('<i',raw,pos-4)
        src=export(pivot,'KeyImagePivot')
        base,=struct.unpack_from('<i',src,8)
        offset,scale,sy,sz=struct.unpack_from('<4d',src,28)
        x,y,z,r0,yaw,r2=struct.unpack_from('<6d',export(base,'DefaultSceneRoot'),7)
        _,dx,dz,angle,ry,rr,sx,height,_=struct.unpack_from('<9d',raw,pos)
        assert scale==sy==sz and (r0,r2)==(0.,0.) and abs(yaw-90.)<1e-5 and (ry,rr)==(-90.,90.)
        interact,=[r for n,r in stage.ex if n.startswith('BP_InteractObjectReward')
                   and struct.unpack_from('<i',r,34)[0]==base]
        assert b'SYS_05BTN_INT_000' in interact and struct.pack('<i',index) in interact
        bounds=export(struct.unpack_from('<i',interact,30)[0],'Box')
        assert struct.unpack_from('<3d',bounds,11)==(15.,15.,30.)
        k,_=shot('CS_Search_KeyItem_'+('Silver','Gold','GoddessFragment')[i],'ShowItemGet')
        im=texture(k);assert k==keys[i]
        l,t,r,b=im.getbbox()
        a=math.radians(-angle)
        u=scale*sx*100/im.width;v=scale*height*100/im.height
        ox=(l+r-im.width)*.5*u;oy=(t+b-im.height)*.5*v
        pivotX=x
        x+=-dx*scale+math.cos(a)*ox-math.sin(a)*oy
        z+=offset+dz*scale-math.sin(a)*ox-math.cos(a)*oy
        out.append(' {%.6ff,%.6ff,%.6ff,%.6ff,%.6ff,%.8ff,%.6ff}, // %s'%(x,y,z,(r-l)*u,(b-t)*v,a,pivotX,slug))
    out.append('};')
    game=mapfile('GamePlay')
    source,=[b for n,b in game.ex if n.startswith('BP_WarpPoint_C_') and game.names[struct.unpack_from('<i',b,28)[0]]=='AfterInteractGlass']
    base=game.ex[struct.unpack_from('<i',source,16)[0]-1]
    assert base[0]=='DefaultSceneRoot'
    x,y,z,_,yaw,_=struct.unpack_from('<6d',base[1],7)
    number('barX',x);number('barY',y);number('barYaw',yaw)
    # Post-duel labels share a 1920-pixel reference width.
    q,b=widget('WB_OverkillBonus')
    raw=b['Default__WB_OverkillBonus_C']
    assert any(q.ref(-1-i)=='Bacchus_GUI_01_DaialogueBASE-02_Fam_Obi' for i in range(len(q.imports)))
    w,h=floats(raw,11,2)
    number('bonusW',w*.5);number('bonusH',h*.5);number('bonusSize',floats(raw,39)[0]*2/3)
    q,b=widget('WB_MessageBlackBelt')
    assert any(q.ref(-1-i)=='Bacchus_GUI_28_MessageObi' for i in range(len(q.imports)))
    w,h=floats(b['Image_23'],11,2)
    l,t,r,d=texture('Bacchus_GUI_28_MessageObi').getbbox()
    assert w==1920 and h==1080 and r-l==w
    number('messageW',(r-l)*.5);number('messageH',(d-t)*.5);number('messageY',2+(d+t)*.25)
    number('messageSize',floats(b['TextBlock_38'],99)[0]*2/3)
    raw=b['MovieSceneFloatSection_0']
    assert struct.unpack_from('<I',raw,12)[0]==4
    frames=struct.unpack_from('<4I',raw,16)
    assert frames[0]==0 and frames[3]-frames[2]==frames[1] and [floats(raw,40+28*i)[0]for i in range(4)]==[0,1,1,0]
    number('messageFade',frames[1]/60000);number('messageSpan',frames[-1]/60000)
    q=pkg('CS_Battle_Win')
    commands=list(script(q))
    lead=[]
    for j,c in enumerate(commands):
        if c[2]=='StartSearchMode':
            ref,=[r[0]for r in commands[j+1:j+5]if r[2]=='Wait']
            lead.append(floats(q.ex[ref-1][1],2)[0])
    assert len(lead)==3 and len(set(lead))==1
    number('messageDelay',lead[0])
    # CS_Battle_Win branches around AddCoinBattleWin. When the generic
    # table reaction is used, the firefly cue shares its delay. The two
    # non-final overkill voices use the same wait. The last tier waits
    # for the overlay and has no separate particle command.
    def delay(c):
        assert c[2]=='Wait'
        return floats(q.ex[c[0]-1][1],2)[0]
    start,=[i for i,c in enumerate(commands) if c[2]=='PlayFamAnim' and not c[3]]
    assert commands[start-1][3]=='me002'
    number('fallWait',delay(commands[start+1]))
    end,=[i for i,c in enumerate(commands) if c[2]=='PlayFamAnim' and c[3]=='DA_FamAnim_Puke_05']
    assert commands[end+1][3]=='LEVEL4_OVERKILL_PUKE_SE'
    number('lastWait',delay(commands[end+2]))
    values=[delay(commands[i-1])for i,c in enumerate(commands[:start])if c[2]=='VoiceSyncDialogue']
    assert len(values)==2 and values[0]==values[1]
    number('overWait',values[0])
    positions=[struct.unpack_from('<3d',q.ex[c[0]-1][1],34) for c in commands
               if c[2]=='SpawnEffect' and c[3]=='NS_Firefly_Fam']
    assert len(positions)==3 and positions[0]==positions[1] and positions[2][0]<0
    for name,(x,y,z) in zip(('overDust','fallDust'),positions[1:]):
        assert y<0 and z<165
        focal=480/math.tan(math.radians(35))
        number(name+'X',480+focal*x/(-y));number(name+'Y',272+focal*(165-z)/(-y))
    q,b=widget('WB_ItemGet')
    def slot(id,control):
        raw=b['CanvasPanelSlot_'+str(id)]
        assert len(raw)==82 and q.lookup(struct.unpack_from('<i',raw,74)[0])==control
        return floats(raw,8,3)
    y,w,h=slot(0,'ScaleBox_0')
    assert w==h and h>0
    angle,=floats(b['ScaleBox_0'],20)
    out.append('constexpr Pose popup[]={')
    for i,slug in enumerate(['Silver','Gold','GoddessFragment']):
        k,raw=shot('CS_Search_KeyItem_'+slug,'ShowItemGet')
        assert k==keys[i] and ('SYS_00KEY_%02d_00'%(i+1)).encode() in raw
        out.append(pose('get',k,480,272+.5*y,.5*h,angle))
    out.append('};')
    y,w,h=slot(2,'OkButton')
    number('confirmY',272+.5*y);number('confirmW',w*.5);number('confirmH',h*.5)
    number('shade',floats(b['Backdrop'],20)[0])
    q,b=widget('WB_CommonDialogue_ForSearch')
    for key,source in [('DialogueBox','daialgue_0316'),('DialogueBox_Obi','T_MainGame_BeforeStart_V2_Obi'),
                       ('Image_44','line_0316'),('Text_Heading','Font_Heading'),('Text_Sub','Font_Main')]:
        assert any(q.ref(v)==source for v in (struct.unpack_from('<i',b[key],i)[0]
                   for i in range(len(b[key])-3)) if -len(q.imports)<=v<0)
    y,_,h=floats(b['CanvasPanelSlot_0'],8,3)
    w,height=floats(b['DialogueBox'],11,2)
    assert h==height
    number('top',272+(y-h)*.5);number('width',w*.5);number('height',h*.5)
    for name,key,off in [('ribbon','DialogueBox_Obi',9),('line','Image_44',11)]:
        w,h=floats(b[key],off,2)
        number(name+'W',w*.5);number(name+'H',h*.5)
    number('heading',floats(b['Text_Heading'],46)[0]*2/3)
    size,width=floats(b['Text_Sub'],44,2)
    number('label',size*2/3);number('textWidth',width*.5)
    out+=['}}','']
    dst.write_text('\n'.join(out),encoding='utf8')
    print('Verified two palm poses, three counter pivots, three world meshes and interactable boxes, the return camera, first win, three battle reward delays and two item timelines, three popups and the original search dialogue controls.')

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/item_layout.inc')

