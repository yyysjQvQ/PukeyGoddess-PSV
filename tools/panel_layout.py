"""Read the actual WB_Ending, WB_Common_Frame and WB_MainGame_Board_Score layout.
The original HUD viewport is 1920 x 1080. Vita letterboxing adds two rows at each end.
"""
from pathlib import Path
import struct
from table_motion import pkg

def generate(dst):
    out=['// Generated from the PC widgets by tools/panel_layout.py.',
         '#pragma once', 'namespace pg {namespace panelLayout {']
    def f(name,value):
        out.append('constexpr float '+name+'=%.6ff;'%value)
    def rgb(name,raw,at):
        def srgb(a):
            return round(255*(12.92*a if a<.0031308 else 1.055*a**(1/2.4)-.055))
        r,g,b,a=struct.unpack_from('<4f',raw,at)
        assert a==1 and all(0<=c<=1 for c in (r,g,b))
        out.append('constexpr u32 %s=rgb(%d,%d,%d);'%(name,srgb(r),srgb(g),srgb(b)))
    def floats(raw,at,n=1):
        return struct.unpack_from('<%df'%n,raw,at)
    def ref(q,raw,at):
        return q.ref(struct.unpack_from('<i',raw,at)[0])
    def slot(q,i,want,n):
        raw=dict(q.ex)['CanvasPanelSlot_'+str(i)]
        assert ref(q,raw,len(raw)-8)==want,(i,ref(q,raw,len(raw)-8))
        return floats(raw,9 if i==7 else 8,n)
    def font(q,k,want,off,label,tracking=True):
        raw=dict(q.ex)[k]
        assert ref(q,raw,off)==want
        size=floats(raw,off+12)[0]*2/3
        f(label+'Size',size)
        if tracking:
            # FSlateFontInfo::LetterSpacing is measured in thousandths of an em.
            f(label+'Space',size*struct.unpack_from('<i',raw,off+16)[0]/1000)
    q=pkg('WB_Common_Frame')
    a=dict(q.ex)
    assert ref(q,a['HeadingFrameImage'],18)=='FRAME_HEADING_NORMAL'
    assert ref(q,a['Frame'],20)=='T_MainGame_RunSkillFrame'
    assert floats(a['Frame'],12,2)==(1920,1080)
    w,h=floats(a['HeadingFrameImage'],10,2)
    f('ribbonW',w*.5);f('ribbonH',h*.5)
    f('headingTop',2+floats(q.ex[31][1],6)[0]*.5)
    f('voiceTop',2+floats(a['OverlaySlot_2'],6)[0]*.5)
    font(q,'HeadingTextBlock','Font_Heading',34,'header')
    rgb('headerInk',a['HeadingTextBlock'],14)
    # WB_TipsList places a scroll grid inside the frame. Use its own
    # row and column padding, button anchors and the DA_Tips order.
    q=pkg('WB_TipsList');a=dict(q.ex)
    assert ref(q,a['BackgroundImage'],19)=='DialogueBox_sub'
    cfg=a['Default__WB_TipsList_C']
    assert ref(q,cfg,8)=='DA_Tips' and ref(q,cfg,12)=='WB_TipsList_Entry'
    cols,pageSize=struct.unpack_from('<ii',cfg,16)
    assert (cols,pageSize)==(3,18)
    l,t,r,b=floats(a['OverlaySlot_3'],5,4)
    assert l==r and t==b
    scroll,=[raw for k,raw in q.ex if k=='CanvasPanelSlot_0' and ref(q,raw,len(raw)-8)=='EntryScroll']
    top,sw,sh=floats(scroll,8,3)
    vPad,=floats(a['ScrollBoxSlot_0'],6)
    xPad,yPad,x2,y2=floats(a['EntryGrid'],6,4)
    assert (xPad,yPad)==(x2,y2)
    back,=[raw for k,raw in q.ex if k=='CanvasPanelSlot_1' and ref(q,raw,len(raw)-8)=='BackButton']
    bx,by=floats(back,7,2)
    bw,bh=floats(a['BackButton'],10,2)
    f('backX',(1920-r+bx-bw/2)*.5);f('backY',2+(1080-b+by-bh/2)*.5)
    f('backW',bw*.5);f('backH',bh*.5)
    f('pageGap',floats(a['CanvasPanelSlot_4'],7)[0]*.5)
    f('pageWidth',floats(a['NextPageButton'],8)[0]*.5)
    font(q,'PageText','Font_Main',89,'pageText',False)
    q=pkg('WB_TipsList_Entry');a=dict(q.ex)
    w,h=floats(a['SizeBox_Root'],6,2)
    dx,dy=(w+xPad*2)*.5,(h+yPad*2)*.5
    assert dx*cols==sw*.5 and (pageSize//cols)*dy+vPad*.5<=sh*.5
    f('tipW',w*.5);f('tipH',h*.5);f('tipDX',dx);f('tipDY',dy)
    f('tipX',480-sw*.25+dx*.5);f('tipY',2+(t+top+vPad+dy)*.5)
    font(q,'EntryText','Font_Main',97,'tipText',False)
    font(q,'NewBadge','Font_Main',73,'tipBadge',False)
    rgb('tipInk',a['EntryText'],77);rgb('tipNew',a['NewBadge'],53)
    table=pkg('DA_Tips')
    data=dict(table.ex)['DA_Tips']
    count,=struct.unpack_from('<i',data,2)
    keys=[];ofs=6
    for _ in range(count):
        assert data[ofs:ofs+2]==b'\x80\x0f'
        key=table.names[struct.unpack_from('<I',data,ofs+3)[0]]
        if key.startswith('PaintingMemo'):
            assert data[ofs+2]==0x20
            keys.append(15+int(key[12:]))
            ofs+=54
        else:
            assert key.startswith('Memo') and data[ofs+2]==0x28 and int(key[4:])%10==0
            keys.append(int(key[4:])//10)
            ofs+=46
    assert ofs+4==len(data) and len(set(keys))==count<=pageSize
    assert set(keys)==set(range(19))-{13,15}
    out.append('constexpr int tipOrder[]={'+','.join(map(str,keys))+'};')
    # The trick inventory and the battle hand are distinct widgets. A
    # marked battle card has a 60 percent mask below the red check image.
    q=pkg('WB_MainGame_SkillCard');a=dict(q.ex)
    assert ref(q,a['DiscardCheck'],21)=='T_CardCheck'
    checkW,checkH=floats(a['DiscardCheck'],13,2)
    cardW,cardH=floats(a['DiscardShade'],12,2)
    assert (cardW,cardH)==floats(a['Image'],10,2)
    hand=pkg('WB_ChoiseHandItem_Right')
    w,h=floats(dict(hand.ex)['Obi_Right_2W'],11,2)
    f('markRibbonW',w*.5);f('markRibbonH',h*.5)
    font(hand,'TextBox_Right','Font_Main',76,'markText',False)
    f('markW',checkW*.5);f('markH',checkH*.5)
    f('markShade',floats(a['DiscardShade'],32)[0])
    f('handCardW',cardW*.5);f('handCardH',cardH*.5)
    # WB_CommonDialogue is also used for reading a card under a bottle
    # or rule offer. The obi artwork already has its original green ink.
    q=pkg('WB_CommonDialogue');a=dict(q.ex)
    w,h=floats(a['DialogueBox'],11,2)
    f('cardInfoW',w*.5);f('cardInfoH',h*.5)
    w,h=floats(a['DialogueBox_Obi'],9,2)
    f('cardRibbonW',w*.5);f('cardRibbonH',h*.5)
    w,h=floats(a['Image_Line'],11,2)
    f('cardDividerW',w*.5);f('cardDividerH',h*.5)
    font(q,'00_Text_Main','Font_Main',34,'cardBody',False)
    font(q,'00_Text_NeedValue_00','Font_Main',49,'cardNeed',False)
    assert floats(a['00_Text_NeedValue_00'],61)==floats(a['00_Text_NeedValue_01'],24)
    font(q,'Text_Type','Font_Main',72,'cardType',False)
    font(q,'Text_Heading','Font_Heading',34,'cardName',False)
    rgb('cardInk',a['00_Text_Main'],14)
    scale=struct.unpack_from('<dd',a['Text_Heading'],57)
    assert abs(scale[0]-1)<.01 and .7<scale[1]<1
    f('cardNameScale',scale[1])
    assert ref(q,a['Image_TrickCostCoin'],18).endswith('Hand_money_coin')
    w,h=floats(a['Image_TrickCostCoin'],10,2)
    assert w==h
    f('taxCoin',w*.5)
    labelY,pad=floats(a['OverlaySlot_4'],6,2)
    f('taxTop',labelY*.5);f('taxRight',pad*.5)
    f('taxSpace',floats(q.ex[15][1],6)[0]*.5)
    assert ref(q,q.ex[15][1],len(q.ex[15][1])-8)=='Image_TrickCostCoin'
    font(q,'Text_TrickCost','Font_Main',48,'tax',False)
    rgb('taxColour',a['Text_TrickCost'],28)
    q=pkg('WB_TrickList');a=dict(q.ex)
    row,=[raw for k,raw in q.ex if k=='CanvasPanelSlot_1' and ref(q,raw,len(raw)-8)=='CardArea']
    l,t,r,b=floats(a['OverlaySlot_2'],5,4)
    gap=floats(a['VerticalBoxSlot_0'],6)[0]
    start=t+floats(row,9)[0]
    q=pkg('WB_TrickList_Card');a=dict(q.ex)
    sw,sh=floats(a['SizeBox_Root'],6,2)
    w,h=floats(a['CardImage'],12,2)
    assert w<=sw and h<=sh
    f('trickX',480-sw*1.5);f('trickY',2+start*.5+sh*.25)
    f('trickDX',sw*.5);f('trickDY',(sh+gap)*.5)
    f('trickW',w*.5);f('trickH',h*.5)
    q=pkg('WB_Ending');a=dict(q.ex)
    y,w,h=slot(q,1,'PictureSizeBox',3)
    assert floats(a['PictureSizeBox'],6,2)==(w,h)
    f('imageY',272+y*.5);f('imageW',w*.5);f('imageH',h*.5)
    x,y,w,h=slot(q,3,'FullPictureScaleBox',4)
    f('fullX',480+x*.5);f('fullY',272+y*.5);f('fullW',w*.5);f('fullH',h*.5)
    x,y,w,h=slot(q,4,'FullVoiceBand',4)
    f('voiceL',480+x*.5-w*.25);f('voiceY',2+y*.5);f('voiceW',w*.5);f('voiceH',h*.5)
    f('voiceAlpha',floats(a['FullVoiceBand'],24)[0])
    x,y=slot(q,7,'FullVoiceText',2)
    f('voiceCX',480+x*.5);f('voiceCY',2+y*.5)
    y,w,h=slot(q,5,'FullNameBand',3)
    f('bandX',480-w*.25);f('bandY',2+y*.5-h*.25)
    f('bandW',w*.5);f('bandH',h*.5)
    y,w,h=slot(q,6,'NameText',3)
    f('nameCY',2+y*.5);f('nameW',w*.5)
    font(q,'NameText','Font_Heading',93,'name')
    rgb('nameInk',a['NameText'],73)
    # WB_Choise has separate hand and lettering origins. The left
    # one-line label has a 4 degree tilt, mirrored on the right.
    q=pkg('WB_Choise')
    font(q,'TextBox_Left','Font_Main',74,'handText',False)
    hand=dict(q.ex)
    assert floats(hand['TextBox_Left'],86)==floats(hand['TextBox_Right'],86)
    import math
    f('handSlant',math.radians(floats(hand['TextBox_Left'],96)[0]))
    w,h=floats(hand['Obi_Left_1W'],8,2)
    f('handWidth',w/2);f('handHeight',h/2)
    for k,j in [('left','Root_Hand_Left_text'),('right','Root_Hand_text_Right')]:
        x,y=struct.unpack_from('<dd',hand[j],24)
        assert y==-50
        f(k+'TextX',x/2)
    q=pkg('WB_MainGame_Board_Score')
    for k,i,label in [('Name',69,'side'),('Score',68,'score'),('MAX',68,'limit')]:
        font(q,'TextBlock_'+k,'Font_Heading' if k=='Name' else 'Amarante-Regular_Font',i,label,False)
    a=dict(pkg('WB_MainGame_Board').ex)
    f('boxW',floats(a['SizeBox_0'],10)[0]*.5)
    c=dict(pkg('WB_MainGame_Board_Score').ex)['Image_135']
    assert ref(pkg('WB_MainGame_Board_Score'),c,19)=='Bacchus_GUI_09_BOARDlayout_02_line_Dup_0'
    w,h=floats(c,11,2)
    f('lineW',w*.5);f('lineH',h*.5)
    # The two tube colours come from their material instances, in the
    # same background colour space as the third stage light sources.
    import numpy as np
    from lighting import instance_colour
    from looks import map_rgb
    for name,param in [('Ink','Color'),('Vein','VeinColor'),('Glow','GlowColor')]:
        rgb=np.array([instance_colour('MI_BoardLiquid_'+k,param)for k in ('Fam','Player')])
        assert rgb.shape==(2,3)
        tone=map_rgb(rgb.reshape((1,2,3)),'L3_BG',1.0)[0]
        out.append('constexpr u32 red'+name+'[]={'+','.join('rgb(%d,%d,%d)'%tuple(z) for z in tone)+'};')
    # ShowEnding specifies its own texture, zoom and normalised centre
    # after the preceding T_EVENT_060_040 dialogue, even in the same scene.
    from chobi import script
    q=pkg('CS_EVENT_END10_00')
    [end]=[r for r in script(q) if r[2]=='ShowEnding']
    assert end[3]=='T_ENDING_090'
    command=q.ex[end[0]-1][1]
    enabled,zoom,cx,cy,tail=struct.unpack_from('<BfffI',command,len(command)-17)
    assert enabled==1 and zoom>=1 and 0<cx<1 and 0<cy<1 and tail==0
    f('toastZoom',zoom);f('toastCenterX',cx);f('toastCenterY',cy)
    out+=['}}','']
    dst.write_text('\n'.join(out),encoding='utf8')
    print('Checked PC ending, heading, notebook, panel and two-column score widgets.')

if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/panel_layout.inc')
