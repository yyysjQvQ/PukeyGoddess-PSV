"""Probe the ink in 960 x 544 simplified Chinese exploration captures."""
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
from PIL import Image
import numpy as np

def measure(folder,name,box,expect,width_min=0,light=False):
 path=next(p for p in (folder/(name+ext) for ext in ('.ppm','.png')) if p.is_file())
 with Image.open(path) as im:
  assert im.size==(960,544)
  pixels=np.asarray(im.convert('RGB'),dtype=np.int16)
 x,y,x2,y2=box
 r,g,b=pixels[y:y2,x:x2].transpose(2,0,1)
 ink=np.minimum(np.minimum(r,g),b)>139 if light else (g>128)&(g-r>56)&(b>58)&(g-b>15)
 ys=np.where(ink.any(axis=1))[0]+y;xs=np.where(ink.any(axis=0))[0]+x
 spans=[a for a in np.split(ys,np.where(np.diff(ys)>1)[0]+1) if len(a)>4]
 heights=[len(a)for a in spans]
 width=0 if not len(xs)else int(xs[-1]-xs[0]+1)
 print('%s visible rows %s, ink width %d'%(name,heights,width))
 return len(spans)==expect and min(heights)>=16 and width>=width_min and ys[0]>y and ys[-1]<y2-1

def main(folder):
 checks=[measure(folder,'ref-soul',(246,342,713,411),2,355),
         measure(folder,'ref-trick-detail',(166,66,796,113),1,445),
         measure(folder,'ref-trick-book',(80,454,287,493),1,55,True)]
 if not all(checks):raise SystemExit('Reward text too small or outside its reserved area: '+str(checks))
 print('PASS soul description, received trick detail and detail hint')

if __name__=='__main__':main(Path(sys.argv[1])if len(sys.argv)>1 else ROOT/'docs/screens')
