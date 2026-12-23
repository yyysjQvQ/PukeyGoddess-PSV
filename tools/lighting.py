"""Read the material instance colours and lights from the shipped scene.
The render pass stays fixed-function on Vita. Quantise incident lighting on
the build machine and emit the same kind of colour batches as the other meshes.
"""
from functools import lru_cache
import struct
import numpy as np
from mesh import Package, Read, attrs, paths, matrix, mapfile

@lru_cache(maxsize=256)
def instance_colour(mat,parameter):
 if mat not in paths or not mat.startswith('MI_'):return None
 p=Package(paths[mat])
 if parameter not in p.names:return None
 b=dict(p.ex).get(mat)
 if not b:return None
 # FMaterialParameterInfo, global association, no layer. Four linear floats.
 needle=struct.pack('<IIBi',p.names.index(parameter),0,2,-1)
 start=b.find(needle)
 if start<0 or start+len(needle)+16>len(b):return None
 v=np.array(struct.unpack_from('<4f',b,start+len(needle)))
 if not np.all(np.isfinite(v)) or v.min()<0 or v.max()>5 or v[3]<=0:return None
 srgb=np.where(v[:3]<=.0031308,12.92*v[:3],1.055*v[:3]**(1/2.4)-.055)
 return np.clip(srgb*255,0,255)

@lru_cache(maxsize=8)
def lamps(level):
 source=mapfile(level)
 lights=[]
 for name,b in source.ex:
  if name!='LightComponent0':continue
  r=Read(b);f=attrs(r)
  if 79 not in f:continue # directional light has no source point
  values={}
  for k in f:
   if k>=79:break
   if k in (0,1,5,6,13,21,56,72):values[k]=r.num('f')
   elif k==57:values[k]=np.array(list(r.read(4)[:3][::-1]))/255.
   elif k in (53,54):r.read(16)   # build and component GUIDs
   elif k in (2,7,59):values[k]=r.num('B')
   else:raise ValueError((level,f))
  xyz=np.array(r.tup('3d'))
  direction=matrix(r.tup('3d'))[:,0] if 80 in f else np.array([1.,0.,0.])
  if 81 in f:r.read(24)
  if 100 in f:r.read(1)
  assert len(b)-r.tell()==8 and abs(xyz).max()<2000,(level,f)
  cone=np.cos(np.deg2rad([min(89.9,values.get(k,default))for k,default in ((0,0),(1,44))]))
  lights.append((xyz,direction,cone,values.get(56,8),values.get(6,1000),values.get(57,np.ones(3))))
 return lights

def sample_lighting(points,norms,level):
 # Use the authored positions, rotations, cone limits, attenuation radii,
 # colours and relative powers. Exposure and falloff approximate the UE pass.
 light=np.zeros_like(points,dtype=np.float64)
 for pos,direction,cone,power,radius,colour in lamps(level):
  if power<=0:continue
  delta=pos-points
  d=np.maximum(np.linalg.norm(delta,axis=1),1)
  delta/=d[:,None]
  inside=np.clip((-delta@direction-cone[1])/max(.001,cone[0]-cone[1]),0.,1.)
  inside=inside*inside*(3-2*inside)
  att=np.maximum(0.,1.-(d/radius)**4)**2
  face=np.clip((delta*norms).sum(1)*.86+.14,0,1)
  energy=inside*att*face*(power/180.)**.62/(1+(d/180.)**2)
  light+=energy[:,None]*colour
 return light/(1+light*.83)

def palette(k,override,base):
 # A tint is an albedo multiplier, not the finished room colour.
 if 'Dice' in k:
  c=instance_colour(override,'Color')
  if c is not None:return c
 if 'Knight' in k:
  c=instance_colour(override,'Base Color Tint')
  if c is not None:return c
 if 'Shelf' not in k and 'Table' not in k:
  c=instance_colour(override,'Base Color Tint')
  if c is not None:return c*(np.mean(base)/224.)
 if override in ('MI_Door04','MI_Ceiling02','MI_WoodWall01','MI_Table01'):
  c=instance_colour(override,'Color Map Tint')
  if c is not None:
   strength=.76 if override!='MI_Table01' else .45
   scaled=c*(np.mean(base)/max(1,np.mean(c)))
   return base*(1-strength)+scaled*strength
 return base

def batches(V,tri,norms,level,base,k,light):
 lit=sample_lighting(V[tri].mean(1),norms,level)
 knight='Knight' in k
 if knight:
  # Recover the rim of the armour where it meets the lit bottle rack.
  rim=1-np.clip(abs(norms[:,1]),0,1)
  shade=(.50+.47*np.clip(light-.50,0,1))[:,None]+lit*.80+rim[:,None]**4*np.array([.40,.26,.38])
  steps=6
 else:
  shade=light[:,None]*.88+.20*lit
  steps=4
 gain=shade.mean(axis=1)
 bins=np.minimum(steps-1,np.maximum(0,np.rint((gain-(.58 if knight else .70))/.222))).astype(int)
 for n in np.unique(bins):
  ids=bins==n
  yield base*shade[ids].mean(0),tri[ids]


def board_constants():
 from cooked import ROOT
 output=['// Generated from the two MI_BoardLiquid instances by tools/lighting.py.']
 for name,prop in [('liquidInk','Color'),('liquidVein','VeinColor'),('liquidGlow','GlowColor')]:
  c=[instance_colour('MI_BoardLiquid_'+actor,prop) for actor in ('Fam','Player')]
  inks=','.join('rgb(%d,%d,%d)'%tuple(np.rint(v)) for v in c)
  output.append('static constexpr u32 '+name+'[2]={'+inks+'};')
 for prop in ['FlowScale','FlowSpeed','FlowStrength','WaveFreq','WaveLength']:
  vals=[]
  for actor in ('Fam','Player'):
   name='MI_BoardLiquid_'+actor
   p=Package(paths[name]);b=dict(p.ex)[name]
   needle=struct.pack('<IIBi',p.names.index(prop),0,2,-1)
   off=b.index(needle)
   vals.append(struct.unpack_from('<f',b,off+len(needle))[0])
  assert vals[0]==vals[1]
  output.append('static constexpr float bar'+prop+'=%.4ff;'%vals[0])
 # The animated sockets on BP_Board are spheres with material instances,
 # not independent PC sprites. Keep the colour and timing parameters.
 eye='MI_BoardEye_P1_R1'
 halo='MI_BoardEyeHalo'
 output.append('// Eye sphere, glint and halo parameters from BP_Board.')
 for name,mat,prop in [('eyeCentre',eye,'CenterColor'),('eyeCore',eye,'CoreColor'),
                      ('eyeEdge',eye,'EdgeColor'),('eyeLight',eye,'HighlightColor'),
                      ('eyeGlow',halo,'HaloColor')]:
  c=instance_colour(mat,prop)
  assert c is not None
  output.append('static constexpr u32 '+name+'=rgb(%d,%d,%d);'%tuple(np.rint(c)))
 for name,mat,key,indices in [('eyeTimes',eye,'AppearT',(1,2,3)),('eyeScale',eye,'AppearScale',range(4)),
                              ('haloTimes',halo,'HaloT',(1,2,3))]:
  p=Package(paths[mat]);b=dict(p.ex)[mat]
  values=[]
  for i in indices:
   needle=struct.pack('<IIBi',p.names.index(key+str(i)),0,2,-1)
   val=struct.unpack_from('<f',b,b.index(needle)+len(needle))[0]
   assert 0<val<2
   values.append('%.4ff'%val)
  output.append('static constexpr float '+name+'[]={'+','.join(values)+'};')
 (ROOT/'src/board.inc').write_text('\n'.join(output)+'\n',encoding='utf-8')
 if __name__=='__main__':print('\n'.join(output))
if __name__=='__main__':board_constants()

