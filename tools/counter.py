"""Pack the projective counter render and the optional painting layer.

The input comes from tests/bake.cpp, a supersampled desktop render of the
actual scene from the fixed position used for dialogue and matches.
"""
from pathlib import Path
import struct,sys,os
from ue import ROOT,WORK
from bank import tag,write
sys.path.insert(0,str(WORK/'pylib'))
import lz4.block as lz
import numpy as np
def encode(rgb):
 h,w,_=rgb.shape
 b=np.full((h,w,4),255,dtype='uint8')
 b[:,:,:3]=rgb
 return struct.pack('<HHI',w,h,0)+lz.compress(b.tobytes(),mode='high_compression',compression=8,store_size=False)
def main():
 scene=ROOT/'assets'/'materials.bin'
 names={tag(k):k for k in (ROOT/'packaging/materials.txt').read_text('utf8').splitlines()}
 output={}
 with scene.open('rb') as f:
  magic,count=struct.unpack('<4sI',f.read(8))
  assert magic==b'PGV1'
  entries=[struct.unpack('<III',f.read(12)) for i in range(count)]
  variants={tag('counter_'+part+suffix) for part in ('surface','reveal') for suffix in ('','1','2','3')}
  variants.update(tag(part+suffix) for part in ('shelf','shelfPatch','shelfSoft','shelfSoftPatch') for suffix in ('','1','2','3'))
  for key,at,size in entries:
   if key in variants:continue
   f.seek(at)
   output[names[key]]=f.read(size)
   assert len(output[names[key]])==size
 assert len(output)==len(names)
 def read(id):
  path=WORK/f'counter/hd/build/counter{id}.ppm'
  buf=path.read_bytes()
  header=b'P6\n1600 1200\n255\n'
  assert buf.startswith(header)
  return np.frombuffer(buf,np.uint8,offset=len(header)).reshape(1200,1600,3)
 def lights(src):
  # A wide pool of reflected colour plus a narrow highlight, evaluated once
  # at build time instead of sampling a blur kernel on every frame on Vita.
  from scipy.ndimage import gaussian_filter
  y,x=np.ogrid[:1200,:1600]
  a=src.astype(np.float32)/255
  luminosity=.28*a[:,:,0]+.45*a[:,:,1]+.27*a[:,:,2]
  rack=(1-np.clip((np.abs(x-800)-360)/60,0,1))*np.clip((715-y)/50,0,1)
  bright=np.clip((luminosity-.32)*1.7,0,1)*rack
  halos=np.zeros_like(bright)
  for sigma,weight in [(5,.58),(19,.47),(65,.34)]:
   halos+=gaussian_filter(bright,sigma)*weight
  a+=(1-a)*halos[:,:,None]*[1.09,.39,1]
  # Retain bottle labels and dark cage bars against the emission.
  sky=np.clip((luminosity-.52)*2,0,1)*rack
  a+=(1-a)*sky[:,:,None]*[.46,.11,.44]
  a*=np.array([.977,.932,.995])
  return np.uint8(np.clip(a*255+.5,0,255))
 a,b=read(0),read(3)
 y,x=np.where(np.any(a!=b,axis=2))
 assert len(x)>3000 and x.min()>=1240 and x.max()<1464 and y.min()>=248 and y.max()<472,(x.min(),x.max(),y.min(),y.max())
 a=lights(a);b=lights(b)
 output['counter_surface']=encode(a)
 output['counter_reveal']=encode(b[248:472,1240:1464])
 from looks import counter
 for stage in range(1,4):
  output['counter_surface%d'%stage]=encode(counter(a,stage))
  output['counter_reveal%d'%stage]=encode(counter(b[248:472,1240:1464],stage))
 write('materials',output,ROOT/'build')
 os.replace(ROOT/'build/materials.bin',scene)
 print('Counter bytes:',len(output['counter_surface']),len(output['counter_reveal']))
if __name__=='__main__':main()
