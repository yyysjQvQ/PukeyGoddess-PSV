"""Convert PC rotation, drink board, hand and bonus widget animation tracks.
Only data from the supplied PC installation is used. Render anchors have
a separate calibration in the game and are not baked into the samples.
"""
from pathlib import Path
import math, struct
from table_motion import pkg, tracks

def timeline(key,name,section,mode):
    obj=pkg(key)
    template=next(b for n,b,*_ in obj.ex if n==name)
    line=next(b for n,b,*_ in obj.ex if n==section)
    assert len(line)==66 and len(template)==91
    assert struct.unpack_from('<I',line,4)==(2,)
    assert line[8]==line[35]==mode
    a,b=struct.unpack_from('<6f',line,11),struct.unpack_from('<6f',line,38)
    assert a==(0,)*6 and b[1:]==(1,0,0,0,0)
    assert math.isclose(b[0],struct.unpack_from('<f',template,8)[0])
    return b[0]

def named_sections(obj):
    # The export table points from a section to a track to its MovieScene.
    # Similar durations don't imply the same action (Error vs Focus, etc.).
    table=struct.unpack_from('<I',obj.data,32)[0]
    def outer(i):
        j=struct.unpack_from('<Q',obj.data,table+i*72+24)[0]
        assert j<len(obj.ex)
        return j
    return {i:obj.ex[outer(outer(i))][0] for i,(name,_) in enumerate(obj.ex)
            if name.startswith(('MovieSceneFloatSection','MovieScene2DTransformSection'))}

def bindings():
    expected={
      'WB_MainGame_SkillCard':dict(Error=[21],Focus=[22],Start=[23],UnFocus=[24]),
      'WB_Choise':dict(FadeIn=[73],FadeOut=[126],Focus_HandLeft=[74,75],Focus_HandRight=[76,77],
                       No=[78,79,127],No_Loop=[80],Yes=[81,82,128]),
      'WB_ChoiseHandItem_Right':dict(FadeIn=[19],Focus=[20,21],Yes=[22],FadeOut=[41]),
      'WB_MainGame_DrinkDeckBonus':dict(FadeIn=[24,34],FadeOut=[35]),
      'WB_MainGame_RountTurnCount':dict(In=[15,16],Out=[17,18,43],RoundUp=[19]),
      'WB_Coin':dict(In=[14,38],ShowChangeValue=[15,39],Update=[16]),
      'WB_AutoSaveToast':dict(In=[6,20],Out=[7,21]),
      'WB_GameOver':dict(FadeIn=[25,43,44],FadeOut=[26,45,46]),
      'WB_Common_Frame':dict(FadeIn=[10,24],FadeOut=[11,25]),
      'WB_MainGame_DrinkResult':dict(FadeIn_Fam=[24],FadeIn=[25],FadeIn_Player=[26]),
      'WB_MainGame_DrinkResult_Number':dict(FadeIn=[16]),
      'WB_MainGame_SelectGlassGuide':dict(In=[12],Out=[13]),
      'WB_MainGame_DrawCard':dict(FadeIn=[28],FadeOut=[29]),
      'WB_MainGame_SkillCard_Draw':dict(ChangeToCard=[11],Draw=[12]),
      'WB_MainGame_RunSkill':dict(Fade=[46],Finish=[47,48,49],Start_Full=[50,51],Start=[52,53]),
      'WB_PlayerAnimation':dict(FadeIn=[22]),
      'WB_CommonDialogue':dict(In=[29],Out=[30])
    }
    total=0
    for name,pairs in expected.items():
        labels=named_sections(pkg(name))
        for kind,numbers in pairs.items():
            for n in numbers:
                assert labels[n]==kind,(name,n,labels[n],kind)
                total+=1
    print('Verified',total,'section bindings in',len(expected),'cooked widgets.')

def generate(filename):
    bindings()
    curves={}
    for path in ('WB_Choise','WB_ChoiseHandItem_Right','WB_MainGame_DrinkDeckBonus',
                 'WB_MainGame_RountTurnCount','WB_Coin','WB_MainGame_SkillCard','WB_Common_Frame',
                 'WB_AutoSaveToast','WB_GameOver',
                 'WB_MainGame_DrinkResult','WB_MainGame_DrinkResult_Number','WB_MainGame_SelectGlassGuide'):
        for i,t,v in tracks(path):
            if len(t)<2:continue
            assert all(p[5]==2 and all(r==0 for r in p[1:5]) for p in v)
            curves.setdefault((path,i),[]).append(([a/60000 for a in t],[p[0] for p in v]))
    def span(k,i):
        times,values=curves[k,i][0]
        assert len(times)==2
        return times[1]-times[0]
    both='WB_Choise';right='WB_ChoiseHandItem_Right';bonus='WB_MainGame_DrinkDeckBonus'
    assert all(curves[both,k]==curves[right,20] for k in range(74,78))
    assert curves[both,78]==curves[both,82] and curves[both,73]==curves[right,19]
    assert curves[bonus,34][0][0][0]==curves[bonus,35][0][0][0]==0
    turn='WB_MainGame_RountTurnCount';coin='WB_Coin';card='WB_MainGame_SkillCard';decor='WB_Common_Frame'
    assert curves[turn,15]==curves[turn,16] and curves[turn,17]==curves[turn,18]
    assert curves[decor,10][0]==curves[decor,10][1]
    assert curves[decor,10][0][0]==curves[decor,24][0][0]==curves[decor,25][0][0]
    assert curves[card,22][0][1]==list(reversed(curves[card,24][0][1]))
    errorTimes,errorY=curves[card,21][0]
    assert curves[both,127]==curves[both,128]
    assert curves[both,128][0][1]==[1.,0.] and span(both,128)==span(both,82)
    assert curves[both,80][0][1]==[-60.,-70.,-55.,-60.]
    assert len(errorTimes)==3 and errorTimes[0]==0 and 0<errorTimes[1]<errorTimes[2]
    assert errorY[0]==errorY[2]==0 and errorY[1]>0
    slot='WB_MainGame_DrinkResult';digits=slot+'_Number';guide='WB_MainGame_SelectGlassGuide'
    assert curves[slot,24]==curves[slot,25]==curves[slot,26]
    assert curves[slot,24][1][1]==[100.,0.]
    delay,values=curves[digits,16][0]
    assert values==[0.,0.,1.] and delay[0]==0.
    assert curves[guide,12][0][1]==[0.,1.] and curves[guide,13][0][1]==[1.,0.]
    assert curves[turn,43][0][1]==[1.,0.]
    labels={n:b for n,b,*_ in pkg('WB_MainGame_DialogueText').ex}
    shear=struct.unpack_from('<f',labels['TextBlock_1Line'],39)[0]
    assert math.isclose(shear,.15,abs_tol=1.e-6)
    assert all(struct.unpack_from('<f',labels['TextBlock_2Line_'+str(j)],41)[0]==shear for j in (0,1))
    data=['// Regenerate with tools/choice_motion.py. Durations in seconds, offsets in Vita pixels.',
          '#pragma once','namespace pg {namespace choice {']
    # WB_CoinFlipResult has an authored two-key opacity curve and a
    # four-key vertical motion (the second key has a nonzero tangent).
    reveal='WB_CoinFlipResult'
    assert named_sections(pkg(reveal))=={11:'Start',18:'Start'}
    move,fade=[(t,v)for i,t,v in tracks(reveal) if len(t)>1]
    times,vs=move
    assert len(times)==4 and times[:2]==fade[0] and [x[0]for x in fade[1]]==[0.,1.]
    assert all(v[5]==2 and v[1]==v[2] for v in vs+fade[1])
    q=pkg(reveal);parts=dict(q.ex)
    w,h=struct.unpack_from('<ff',parts['Image_Coin'],7)
    from sprites import texture
    sizes=[]
    for side in ['A','B']:
        raw=texture('T_COINFLIP_I_TYPE'+side)
        l,t,r,b=raw.getbbox()
        sizes.append((w*(r-l)/raw.width*.5,h*(b-t)/raw.height*.5))
    assert sizes[0]==sizes[1]
    data.append('constexpr float flipWidth=%.6ff,flipHeight=%.6ff;'%sizes[0])
    data.append('constexpr float flipDim=%.6ff;'%struct.unpack_from('<f',parts['Image_36'],18))
    data.append('struct CoinKey {float t,y,slope;};')
    data.append('constexpr CoinKey resultMotion[]={')
    for t,v in zip(times,vs):
        data.append(' {%.6ff,%.6ff,%.6ff},'%(t/60000,v[0]*.5,v[1]*30000))
    data.append('};')
    # WB_Coin uses a 20 ms timer. It calculates a positive step first
    # and applies the sign only when moving Current toward Goal.
    q=pkg(coin);fields=dict(q.ex);blueprint=fields['ExecuteUbergraph_WB_Coin']
    assert {'Count Timer','Step','Goal','IsLose','Current','CallFunc_Abs_Int_ReturnValue',
            'CallFunc_Divide_IntInt_ReturnValue','CallFunc_Clamp_ReturnValue'}<=set(q.names)
    assert blueprint[2684]==blueprint[2746]==0x1d and blueprint[4443]==0x1e
    add,div=(struct.unpack_from('<i',blueprint,i)[0]for i in [2685,2747])
    assert add+1==div==25
    tick=struct.unpack_from('<f',blueprint,4444)[0]
    assert math.isclose(tick,.02,abs_tol=1.e-6)
    dX,dY=struct.unpack_from('<dd',fields['Money_text_ChangeValue'],96)
    width,height=struct.unpack_from('<ff',fields['Money_obi'],12)
    font=struct.unpack_from('<f',fields['Money_text'],83)[0]
    assert font==struct.unpack_from('<f',fields['Money_text_ChangeValue'],85)[0]
    for name,i in [('Money_text',71),('Money_text_ChangeValue',73)]:
        assert q.ref(struct.unpack_from('<i',fields[name],i)[0])=='Amarante-Regular_Font'
    (posTime,posY),(zoomTime,zoomX),(zoomTimeY,zoomY)=curves[coin,16]
    assert zoomX==zoomY and zoomTime==zoomTimeY and zoomX[1]==1 and posY[1]==0
    fadeTimes,opacity=curves[coin,39][0]
    assert opacity==[0.,1.,1.,0.] and fadeTimes[1]==span(coin,15)
    data.append('constexpr int coinMaxTicks='+str(div)+';')
    toast='WB_AutoSaveToast';growth='WB_GameOver'
    assert span(toast,6)==span(toast,20)
    assert curves[growth,25][0]==curves[growth,25][1]
    assert curves[growth,26][0]==curves[growth,26][1]
    assert curves[growth,25][0]==curves[decor,10][0]
    scalars={'saveIn':span(toast,6),'saveOut':span(toast,7),'saveFade':span(toast,21),
             'saveFrom':curves[toast,6][0][1][0]*.5,'saveTo':curves[toast,7][0][1][-1]*.5,
             'growthFade':span(growth,43),'growthOut':span(growth,46),
             'shear':shear,'turn':timeline('BP_Board','Timeline Rotate_Template','CurveFloat_2',2),
             'travel':timeline('BP_DrinkBoard','Timeline_Template','CurveFloat_0',0),
             'focus':span(both,74),'lift':-curves[both,74][0][1][1]*.5,
             'leave':span(both,78),'drop':curves[both,78][0][1][1]*.5,
             'enter':span(both,73),'arrive':curves[both,73][0][1][0]*.5,
             'plateIn':span(bonus,34),'plateOut':span(bonus,35),
             'plateLift':curves[bonus,24][0][1][0]*.5,
             # The round/turn widget lives inside a half-size overlay.
             'turnEnter':span(turn,15),'turnLeave':span(turn,17),'turnX':curves[turn,15][0][1][0]*.25,
             'turnOutX':curves[turn,17][0][1][1]*.25,'turnFade':span(turn,43),
             'slotIn':span(slot,24),'slotY':curves[slot,24][1][1][0]*.5,
             'digitDelay':delay[1],'digitFade':delay[2]-delay[1],
             'guideIn':span(guide,12),'guideOut':span(guide,13),
             'coinDelay':curves[coin,14][0][0][0],'coinDuration':span(coin,14),'coinX':curves[coin,14][0][1][0]*.5,
             'coinFade':curves[coin,38][0][0][1]-curves[coin,38][0][0][0],
             'coinTick':tick,'coinAmountX':dX*.5,'coinAmountY':dY*.5,'coinSize':font*2/3,
             'coinW':width*.5,'coinH':height*.5,'coinOffset':curves[coin,15][0][1][0]*.5,
             'coinRaise':fadeTimes[1],'coinHold':fadeTimes[2],'coinEnd':fadeTimes[3],
             'coinKick':posY[0]*.5,'coinReturn':posTime[1],'coinScale':zoomX[0],'coinSettle':zoomTime[1],
             'cardFocus':span(card,22),'cardLift':-curves[card,22][0][1][1]*.5,
             'otherFade':span(both,128),'errorDepth':errorY[1]*.5,'errorPeak':errorTimes[1],'errorDuration':errorTimes[2],
             'frameScale':curves[decor,10][0][1][0],'frameDuration':span(decor,10)}
    for k,v in scalars.items():data.append('constexpr float '+k+'=%.6ff;'%v)
    data+=['struct Slide { float start,span,x,y; };']
    for label,k,i in [('left',both,79),('right',both,81),('duel',right,22)]:
        (tx,x),(ty,y)=curves[k,i]
        assert tx==ty and len(tx)==2 and len(x)==len(y)==2
        data.append('constexpr Slide '+label+'={%.6ff,%.6ff,%.2ff,%.2ff};'%(tx[0],span(k,i),(x[1]-x[0])*.5,(y[1]-y[0])*.5))
    data+=['}}','']
    filename.write_text('\n'.join(data),encoding='utf8')
    print('Two actor timelines, three hand exits, focus, arrival, drop, coin panel, tier, active card, frame, bonus plate, glass guide and three score slot timings verified.')
if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/choice_motion.inc')
