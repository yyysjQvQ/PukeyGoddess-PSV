"""Inspect both normal and 2x score close-ups in real 960x544 captures."""
from pathlib import Path
import numpy as np
from PIL import Image
import sys
ROOT=Path(__file__).resolve().parents[1]
def read(folder,name):
 path=next((folder/(name+ext)for ext in ('.ppm','.png')if (folder/(name+ext)).exists()),None)
 assert path, (folder,name)
 with Image.open(path)as im:
  assert im.size==(960,544)and im.mode=='RGB',path
  return np.array(im).astype(np.float32)
def edge(im):
 # Compare the same inside area of the hair, eyes and cheek. The PC
 # samples at 29.20s measure 39.7 RMS at viewport size, the old crop 27.3.
 l=im[137:342,77:283].mean(axis=2)
 d=np.maximum(abs(np.diff(l,axis=0))[:,1:],abs(np.diff(l,axis=1))[1:])
 return np.mean(d*d)**.5
def main(folder):
 a,b,c=(read(folder,k)for k in ('ref-bored','ref-bored-double','ref-judge3'))
 sharp=[round(float(edge(x)),2) for x in (a,b,c)]
 print('Chin-rest edge RMS',sharp)
 samples=[]
 for name,(x,y,u,v),colour in [
     ('hair',(266,220,292,263),(244,132,171)),
     ('glove',(193,386,228,417),(204,183,201)),
     ('sleeve',(181,462,244,480),(2,0,1)),
     ('chin',(147,322,181,345),(245,141,164)),
     ('horn',(292,123,340,141),(159,138,158))]:
  value=np.median(a[y:v,x:u],axis=(0,1))
  delta=np.abs(value-colour).mean();samples.append(delta)
  print(name,value.round().astype(int).tolist(),'mean absolute error %.2f'%delta)
 # Exclude lens, score number and bottle animations.
 face=float(np.abs(a[80:425,144:298]-b[80:425,144:298]).mean())
 print('Mean colour error %.2f, normal/2x face difference %.2f'%(np.mean(samples),face))
 assert min(sharp)>=31 and face<=1.5,'soft or inconsistent pose'
 assert max(samples)<14 and np.mean(samples)<9,'check second-room exposure'
 print('PASS native chin-rest pose, both amounts and original colours')
if __name__=='__main__':main(Path(sys.argv[1])if len(sys.argv)>1 else ROOT/'docs/screens')
