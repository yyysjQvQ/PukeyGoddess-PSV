"""Read the search level's actor components. Positions are UE world centimetres."""
from mesh import *
def anchors():
 level=mapfile('InteractObject')
 def location(i):
  name,b=level.ex[i-1]
  assert name in ['InteractBox','DefaultSceneRoot']
  d=Read(b);a=attrs(d)
  if name=='InteractBox':
   if 0 in a:d.read(24)  # box half-extents precede the relative position
   assert 129 in a
  else:assert 5 in a
  return d.tup('3d')
 rewards={};rabbits={}
 for name,b in level.ex:
  if not name.startswith(('BP_InteractObjectReward_C_','BP_InteractObject_Rabbit_C_')):continue
  index=int(name.split('_')[-1])
  d=Read(b);a=attrs(d)
  rabbit='_Rabbit_' in name
  if not rabbit:
   assert a[:6]==[1,2,3,4,5,6]
   d.read(20)
  xyz=location(d.num())
  title=next((s.decode() for s in re.findall(rb'[A-Za-z0-9_]{5,}',b) if s.startswith((b'Rabbit',b'Soul_',b'BP_InteractObject',b'BarPaint',b'ToiletPaint',b'FamRoom',b'BackRoom'))),'')
  (rabbits if rabbit else rewards)[index]=(xyz,title)
 assert len(rewards)==21 and len(rabbits)==8
 return rewards,rabbits
def run():
 lines=['// Generated from LV_Sandbox_MainGame_InteractObject by tools/anchors.py.']
 for label,a in zip(['searchSpot','rabbitSpot'],anchors()):
  lines.append('static constexpr Vec '+label+'[]={')
  for i in range(max(a)+1):
   if i in a:
    v,name=a[i]
    lines.append(' {'+', '.join('%.2ff'%x for x in v)+'}, // %d %s'%(i,name))
   else:lines.append(' {}, // unused actor index %d'%i)
  lines.append('};')
 # Visible faces of the special pictures are displaced from their interactive
 # boxes. Anchor the reticle to the actual picture, not the box's centre.
 frames=sorted((int(mats[0][-3:]),pos) for name,m,k,pos,rot,scale,mats in instances()
               if name=='InteractObject' and k=='Plane' and mats[0].startswith('MI_SPECIALART_'))
 assert [i for i,_ in frames]==[0,10,20]
 lines.append('static constexpr Vec paintingSpot[]={')
 for i,pos in frames:lines.append(' {%.3ff,%.3ff,%.3ff},'%pos)
 lines.append('};')
 # Loss shot, including its camera rail, fade keyframes and scripted cue.
 candles=sorted(life_candles())
 assert [n for n,_,_,_ in candles]==[1,2,3]
 lines.append('static constexpr Vec candleFire[]={')
 for number,pos,rot,scale in candles:
  lines.append(' {'+', '.join('%.3ff'%z for z in (*pos[:2],pos[2]+6.125*scale[2]))+'},')
 lines.append('};')
 p=Package(paths['LS_PukePlayer'])
 def section(name):
  return next(b for n,b in p.ex if n.startswith(name))
 b=section('MovieScene3DTransformSection_')
 rate=24000
 axes=[]
 for channel in (0,1,2,5,4):
  offset=8+186*channel
  stride,count,*times=struct.unpack_from('<6I',b,offset)
  assert stride==4 and count==4 and struct.unpack_from('<I',b,offset+172)[0]==rate
  axes.append([struct.unpack_from('<d',b,offset+32+32*i)[0]for i in range(count)])
 lines.append('static constexpr float lossCamera[][6]={')
 for t,*row in zip(times,*axes):
  lines.append(' {'+', '.join('%.6ff'%v for v in [t/rate]+row)+'},')
 lines.append('};')
 b=section('MovieSceneFadeSection_')
 assert struct.unpack_from('<2I',b,8)==(4,8)
 lines.append('static constexpr float lossFade[][2]={')
 for j in range(8):
  t=struct.unpack_from('<I',b,16+4*j)[0]/rate
  value=struct.unpack_from('<f',b,56+28*j)[0]
  lines.append(' {%.6ff,%.4ff},'%(t,value))
 lines.append('};')
 e=struct.unpack_from('<I',section('MovieSceneEventTriggerSection_'),12)[0]
 lines.append('static constexpr float extinguishAt=%.6ff;'%(e/rate))
 (ROOT/'src/anchors.inc').write_text('\n'.join(lines)+'\n',encoding='utf-8')
if __name__=='__main__':run()
