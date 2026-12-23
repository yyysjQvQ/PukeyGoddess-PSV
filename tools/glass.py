"""Resample the actual XYZ and ShuffleBrightness curves from LS_GlassShuffle."""
from cooked import *
from scipy.interpolate import CubicHermiteSpline
import numpy as np
def channel(d,light=False):
 d.read(2)
 assert d.num()==4
 times=[d.num('i')/24000 for _ in range(d.num())]
 size,count=d.tup('2I')
 assert size==32 and count==len(times)
 keys=[struct.unpack_from('<d4f4B',d.read(size)) for _ in times]
 default,has,rate,den,last=d.tup('d4I')
 if light:
  # No default. The keys are in the sequence's 24,000 ticks/sec just
  # like the transforms. The float channel's unused rate is 60,000.
  assert (rate,den,has)==(60000,1,0) and all(q[1]==q[2]==0 for q in keys)
  assert len(times)==4 and np.allclose(times,[0,11/30,14/30,35/30])
 else:assert rate==24000 and den==1 and has
 if len(times)<2:return lambda t:float(keys[0][0] if keys else default)
 assert all(abs(q[1]-q[2])<1e-6 for q in keys)
 curve=CubicHermiteSpline(times,[q[0] for q in keys],[q[1]*rate for q in keys])
 return lambda t:float(curve(min(times[-1],max(times[0],t))))
def make(dest=None):
 p=Package(index()['LS_GlassShuffle'])
 cups=[];glow=[]
 for n,b in p.ex:
  if n.startswith('MovieSceneDoubleSection_'):
   d=Read(b);assert attrs(d)==[0,1,2,3,22]
   glow.append(channel(d,True))
  if not n.startswith('MovieScene3DTransformSection_'):continue
  d=Read(b);fields=attrs(d)
  if fields[0]==0:continue
  cups.append([channel(d)for _ in range(3)])
 assert len(cups)==3
 cups.sort(key=lambda c:c[0](0))
 body=['// LS_GlassShuffle sampled at 60 Hz. Original UE world units. See tools/glass.py.',
       'static constexpr Vec shufflePose[71][3]={']
 for i in range(71):
  frames=['{'+','.join('%.5ff'%f(i/60) for f in c)+'}' for c in cups]
  body.append(' {'+','.join(frames)+'},')
 body.append('};')
 assert len(glow)==3 and 'ShuffleBrightness' in p.names
 samples=[]
 for i in range(71):
  v=[float(f(i/60)) for f in glow]
  assert max(v)-min(v)<.00001
  samples.append(v[0])
 assert samples[0]==1 and abs(samples[22])<.00001 and abs(samples[28])<.00001 and abs(samples[70]-1)<.00001
 body.append('static constexpr float shuffleBrightness[71]={')
 for i in range(0,71,8):body.append(' '+','.join('%.7ff'%x for x in samples[i:i+8])+',')
 body.append('};')
 (Path(dest) if dest else ROOT/'src/shuffle.inc').write_text('\n'.join(body)+'\n',encoding='utf8')
 print('Glass tracks:',len(cups),'poses:',71)
if __name__=='__main__':make()


