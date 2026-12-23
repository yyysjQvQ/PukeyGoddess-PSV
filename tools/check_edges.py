"""Verify actual rasterized frames before and after the uniform-edge optimization."""
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
import numpy as np
def check(folder):
 worst=0;err=0;unique=set()
 for n in range(12):
  frames=[]
  for comp in [0,1]:
   file=folder/f'edge-{n:02d}-{comp}.ppm'
   data=file.read_bytes().split(b'\n',3)[3]
   a=np.frombuffer(data,dtype=np.uint8).reshape((544,960,3)).astype(np.int16)
   assert np.max(np.abs(a[40,30]-[5,63,142]))<=1,(n,comp,a[40,30])
   assert np.max(np.abs(a[40,100]-[192,96,60]))<=1,(n,comp,a[40,100])
   frames.append(a)
   if not comp:unique.add(hash(data))
  delta=np.abs(frames[0]-frames[1])
  worst=max(worst,int(delta.max()));err+=int(delta.sum())
  assert delta.mean()<.012 and delta.max()<=6,(n,delta.mean(),delta.max())
  assert np.max(delta[:325])==0,n
 assert len(unique)==12,len(unique)
 print('12 held/drinking frames compared to a full-canvas upload with the uniform background keyed out. Both background colours verified in each image. Max channel error',worst,'mean %.8f'%(err/(12*544*960*3)))
if __name__=='__main__':check(ROOT/('work/emulator/portable/fs/ux0/data/PGST00001' if '--vita' in sys.argv else 'build/screens'))
