"""Read the authored UMG transform and opacity channels used during pickup and dealing.
The first two channels are held keys. The remaining two-point channels
are cubic with zero tangents. Validate these assumptions on conversion.
"""
from pathlib import Path
from cooked import Package,index
idx=index()
def pkg(k):return Package(idx[k])
import struct
def tracks(path):
 obj=pkg(path)
 for i,(name,raw,*r) in enumerate(obj.ex):
  if not name.startswith(('MovieSceneFloatSection','MovieScene2DTransformSection')):continue
  for a in range(len(raw)-28):
   if raw[a:a+4]!=b'\x04\x00\x00\x00':continue
   n,=struct.unpack_from('<I',raw,a+4)
   if not 0<n<60 or a+4*n+n*28+16>=len(raw):continue
   off=a+8+n*4
   if struct.unpack_from("<II",raw,off)!=(28,n):continue
   frames=struct.unpack_from('<%di'%n,raw,a+8)
   points=[struct.unpack_from('<5f4xBB2x',raw,off+8+k*28) for k in range(n)]
   yield i,frames,points
def generate(out):
 channels={}
 for name in ('WB_MainGame_SkillCard_Draw','WB_MainGame_DrawCard','WB_PlayerAnimation','WB_MainGame_SkillCard','WB_Common_Frame','WB_MainGame_RunSkill'):
  for section,t,values in tracks(name):
   if len(t)<2:continue
   channels.setdefault((name,section),[]).append((t,values))
 def channel(name,index,layer=0):
  return channels[name,index][layer]
 def ends(name,index,start,end):
  t,v=channel(name,index)
  assert len(t)==2 and len(v)==2 and t[0]==0
  assert abs(v[0][0]-start)<.00001 and abs(v[1][0]-end)<.00001
  assert all(w[5]==2 and all(r==0 for r in w[1:5]) for w in v)
  return t[-1]/60000.
 t,x=channel('WB_MainGame_SkillCard_Draw',11)
 ty,y=channel('WB_MainGame_SkillCard_Draw',11,1)
 assert t==ty==tuple(range(0,20000,2000))
 assert all(w[5]==1 for w in x+y)
 metrics={
  'openDuration':ends('WB_MainGame_DrawCard',28,0,1),
  'closeDuration':ends('WB_MainGame_DrawCard',29,1,0),
  'fallDuration':ends('WB_MainGame_SkillCard_Draw',12,0,450),
  'liftDuration':ends('WB_PlayerAnimation',22,200,0),
  'enterDuration':ends('WB_MainGame_SkillCard',23,300,0),
  'edgeDuration':ends('WB_Common_Frame',24,0,1)
 }
 data=['// Original UMG timing. Regenerate with tools/table_motion.py.','#pragma once','namespace pg {namespace tableMotion {']
 data.extend('constexpr float '+n+'=%.3ff;'%v for n,v in metrics.items())
 for name,section in [('softFocus',50),('lensCurve',51)]:
  when,keys=channel('WB_MainGame_RunSkill',section)
  assert len(keys)==4 and 0==keys[0][0]==keys[3][0] and keys[1][0]==keys[2][0]>0
  assert all(w[5]==2 and all(r==0 for r in w[1:5]) for w in keys)
  data.append('constexpr float '+name+'[]={' + ','.join('%.7ff'%(m/60000.) for m in when) + '};')
 data.extend(['constexpr float liftY=100.f,fallY=225.f,enterY=150.f;',
               'constexpr float cardScale[][2]={'])
 data.extend(' {%.2ff,%.2ff},'%(a[0],b[0]) for a,b in zip(x,y))
 data.extend(['};','}}',''])
 out.write_text('\n'.join(data),encoding='utf8')
 print('Sampled 10 pairs of held scale keys and 8 cubic UMG tracks.',metrics)
if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'src/table_motion.inc')

