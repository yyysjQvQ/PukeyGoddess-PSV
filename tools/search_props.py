"""Read the entry event's trigger, spawn and authored light sources from the game.
No video content is embedded. The tile transform is fitted to the converted
floor's top face, avoiding a second texture or a screen-space light overlay.
"""
from pathlib import Path
import math,struct
import numpy as np
from mesh import RAW,Package,Read,attrs
from cooked import index
from lighting import lamps
from validate_assets import tag

def floor_uv():
 with open('assets/world.bin','rb') as f:
  count,sz=struct.unpack('<II',f.read(8))
  for j in range(count):
   key,clr,nv,ni,flags,*pos=struct.unpack('<5I4f',f.read(36))
   v=np.frombuffer(f.read(nv*20),'<f4').reshape(nv,5)
   tri=np.frombuffer(f.read(ni*2),'<u2').reshape(-1,3)
   if ni%2:f.read(2)
   if key!=tag('T_Floor01_C'):continue
   ids=tri[np.max(np.abs(v[tri,2]),axis=1)<.01]
   top=v[np.unique(ids)]
   points=np.c_[top[:,:2],np.ones(len(top))]
   uv=np.linalg.lstsq(points,top[:,3:],rcond=None)[0]
   error=abs(points@uv-top[:,3:]).max()
   assert len(top)==8 and error<.002,(error,top)
   return uv.T
 raise ValueError('missing floor')
def generate(dest):
 idx=index()
 def asset(name):return Package(idx[name])
 def scene(name):return Package(next((RAW/'Maps').rglob('*'+name+'.umap')))
 def read(p,i,name,expected,fmt):
  label,data=p.ex[i]
  r=Read(data);props=attrs(r)
  assert label==name and props==expected,(label,props)
  return np.array(r.tup(fmt),dtype=float)
 event=asset('CS_EVENT_000_00')
 assert event.ex[32][0]=='BCS_ChobiCommand_WaitEvent_3'
 signal=event.names[struct.unpack_from('<I',event.ex[32][1],4)[0]]
 assert signal=='Bacchus.Event.Script.Event010.00' and signal in asset('BP_SendEventVolume').names
 fam=scene('SearchMode_Fam')
 box,root=read(fam,3,'BP_SendEventVolume_C_1',[1,2,60,82],'2i').astype(int)
 assert fam.ex[box-1][0]=='Box'
 center=read(fam,root-1,'DefaultSceneRoot',[5,7,33,41],'6d')
 extent=read(asset('BP_SendEventVolume'),1,'Box_GEN_VARIABLE',[0,104],'3d')*center[3:]
 spawn=read(scene('MainGame_GamePlay'),65,'DefaultSceneRoot',[5,6,33,41],'6d')
 standing=read(fam,9,'DefaultSceneRoot',[5,7,33,41],'6d')
 assert np.allclose(standing[3:],.5)
 assert event.ex[26][0]=='BCS_ChobiCommand_SpawnActor_3'
 plane=struct.unpack_from('<6d',event.ex[26][1],32)
 scale=struct.unpack_from('<3d',asset('BP_Event000_FamWave').ex[8][1],88)
 assert scale[0]==scale[1] and plane[4]==-90
 wait=[struct.unpack_from('<f',event.ex[i][1],2)[0]for i in [72,73]]
 spot=read(asset('BP_Player_Search'),31,'SpotLight_GEN_VARIABLE',[1,2,5,10,59,79,80,87],'fBffB6dB')
 fov=read(asset('CSV_PlayerCamera_Search'),2,'FloatCameraVariable_2',[0,1,4],'f')[0]
 uv=floor_uv()
 def num(x):
  s=f'{float(x):.9f}'.rstrip('0').rstrip('.')
  return s+('.0f' if '.' not in s else 'f')
 def values(v):return ','.join(num(round(float(x),9)) for x in v)
 out=['// Generated from CS_EVENT_000_00, SearchMode_Fam and the two bar lighting maps.',
      '#pragma once','namespace pg { namespace entry {']
 def vec(name,v):out.append('inline constexpr Vec '+name+'{'+values(v)+'};')
 def scalar(name,v):out.append('inline constexpr float '+name+'='+num(float(v))+';')
 scalar('fov',fov);vec('spawn',spawn[:3]);scalar('yaw',spawn[4]);vec('center',center[:3]);vec('extent',extent)
 out+=['// Fitted against the horizon, seat and square tiles in the entrance shot.', 'inline constexpr float eyeHeight=188.f;']
 vec('standing',standing[:3]);vec('hand',plane[:3]);scalar('handSize',scale[0]*100)
 scalar('lead',wait[0]);scalar('tail',wait[1]);scalar('feetRadius',spot[7]*math.tan(math.radians(spot[0])))
 vec('tileU',uv[0]);vec('tileV',uv[1])
 for name,level,i in [('event','Light_Event000',9),('seat','Light_Search',9),('rear','Light_Search',8),('front','Light_Search',0)]:
  origin,direction,cone,power,distance,colour=lamps(level)[i]
  target=origin+direction*(origin[2]/-direction[2]) if direction[2]<-.01 else origin
  # The very wide rear and front lamps are attenuated by distance. Use a
  # half-light radius for these and the outer cone for the overhead spots.
  radius=origin[2]*np.tan(np.arccos(cone[1])) if cone[1]>.5 else np.linalg.norm(origin-[*target[:2],0])*1.25
  vec(name+'Pool',(*target[:2],radius));vec(name+'Tint',colour)
 out+=['}}','']
 Path(dest).write_text('\n'.join(out),encoding='utf8')
if __name__=='__main__':generate('src/search_props.inc')

