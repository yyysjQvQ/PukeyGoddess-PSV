"""Convert the launch sequence, menu and dialogue widget data on the PC release."""
import struct
from pathlib import Path
from table_motion import pkg,tracks
def generate(path):
 lines=['// Generated from the provided WB_Boot, WB_Title and WB_Setting_Confirm assets.',
        '#pragma once','namespace pg {namespace entrance {']
 def f(n,x):lines.append('constexpr float '+n+'=%.6ff;'%x)
 def event(w,i,ch=0):
  pairs=[(t,[x[0]for x in values])for index,t,values in tracks(w)if index==i]
  t,v=pairs[ch]
  return [x/60000 for x in t],v
 def fs(b,i,n=1):return struct.unpack_from('<%df'%n,b,i)
 def name(p,b,i):return p.ref(struct.unpack_from('<i',b,i)[0])
 def font(p,n,i):
  b=dict(p.ex)[n]
  assert name(p,b,i)=='Font_Main'
  return fs(b,i+12)[0]*2/3
 def slot(p,i,target,o,n):
  b=dict(p.ex)['CanvasPanelSlot_'+str(i)]
  assert name(p,b,len(b)-8)==target
  return fs(b,o,n)
 boot=pkg('WB_Boot')
 assert 'T_FAM_STANDBY_A_TYPEC_07' in {boot.ref(-i-1) for i in range(len(boot.imports))}
 u=dict(boot.ex)
 assert name(boot,u['Fam'],23)=='MI_Boot_Fam_ChromaKey'
 x,w,h=slot(boot,2,'Attention',10,3)
 f('textLeft',480+x*.5);f('textWidth',w/2)
 f('headSize',font(boot,'TextBlock_Heading',71))
 f('lineHeight',fs(u['TextBlock_Body'],62)[0])
 x,y,w,h=slot(boot,4,'Fam',8,4)
 f('famCX',960+x*.5+w*.25);f('famCY',542+y*.5+h*.25);f('famW',w*.5);f('famH',h*.5)
 t,v=event('WB_Boot',17,2)
 assert v==[0,0,90] and event('WB_Boot',17,3)[1]==[1,1,0]
 assert event('WB_Boot',26)==([0]+t,[0,1,1,0]) and event('WB_Boot',26)==event('WB_Boot',27)
 f('fadeIn',t[0]);f('spinAt',t[1]);f('noticeTime',t[2]);f('spinDegrees',v[-1])
 x,y,w,h=slot(boot,3,'SkipButton',6,4)
 f('skipLeft',960+(x-w)*.5);f('skipTop',542+(y-h)*.5);f('skipW',w*.5);f('skipH',h*.5)
 f('skipSize',font(pkg('WB_Common_SkipButton'),'LabelText',93))
 def slide(id_,ch,value):
  t,v=event('WB_Title',id_,ch)
  assert v[-2:]==[value,0] and abs(t[-1]-t[-2]-.2)<1e-5
  return t[-2]
 def seq(n,seq):lines.append('constexpr float '+n+'[]={'+','.join('%.4ff'%v for v in seq)+'};')
 seq('mainSlots',[slide(i,1,50)for i in [72,71,77,74,76]])
 seq('sideSlots',[slide(i,0,-100)for i in [78,79,75,73,80]])
 f('slideTime',event('WB_Title',72,1)[0][-1]-event('WB_Title',72,1)[0][-2])
 f('versionSize',font(pkg('WB_Title'),'Version',70))
 e=pkg('WB_Setting_Confirm')
 t,v=event('WB_Setting_Confirm',14)
 assert v==[0,1] and event('WB_Setting_Confirm',15)==(t,v)
 f('dialogIn',t[1]);f('dim',fs(dict(e.ex)['Dim'],40)[0]);f('dialogText',font(e,'MessageText',49))
 d=pkg('WB_DifficultyCard')
 f('diffTitle',font(d,'Text_Title',86));f('diffDetail',font(d,'Text_Description',65))
 f('diffH',fs(dict(d.ex)['SizeBox_Root'],4)[0]*.5)
 f('diffValue',font(pkg('WB_DifficultySelect'),'Label_AlcoholMax',45))
 lines.append('}}')
 path.write_text('\n'.join(lines)+'\n',encoding='utf8')
if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/entrance.inc')
