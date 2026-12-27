"""Material and timing checks against all three shuffles in the supplied PC recording.
Run after --pairs. Does not read the recording, a user profile or installed saves.
"""
from pathlib import Path
import argparse,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
from PIL import Image
import numpy as np

def measure(folder):
 errors=[]
 total=0
 def check(condition,event):
  nonlocal total
  total+=1
  if not condition:errors.append(event)
 def pic(n):
  with Image.open(folder/('shot%04d.ppm'%(n-540))) as image:
   assert image.size==(960,544)
   return np.asarray(image,dtype=np.int16)[2:542,:,:3]
 # Time is relative to the coin payout, in frames at 30 Hz. Frame 34 is
 # marginal on PC (the second spin is one tick less dark). Use 35..38.
 for n in (949,2027,3016):
  imgs={k:pic(n+k) for k in range(32,49)}
  def yellow(k):
   r,g,b=imgs[k][262:465,330:634].transpose(2,0,1)
   return np.count_nonzero((g>130)&(r>150)&(b<148))
  def tint(k):
   return np.median(imgs[k][347:383,471:488],axis=(0,1))
  def panel(k):
   r,g,b=imgs[k][426:530,240:691].transpose(2,0,1)
   return np.count_nonzero((g-r>26)&(g>65))
  for k in (32,33,40,41,42,43,44):
   value=yellow(k)
   check(value>(780 if k<34 else 600),f'{n+k} yellow label area {value}')
  for k in range(35,39):
   check(max(tint(k))<25,f'{n+k} silhouette {tint(k)}')
  r,g,b=tint(41)
  check(120<r<163 and r-g>54 and r-b>41,f'{n+41} pink glass {(r,g,b)}')
  check(panel(46)<300,f'{n+46} hand covers the table too early')
  if n!=3016:check(panel(47)>5000,f'{n+47} late card description')
  else:check(panel(48)<300,f'{n+48} card description over duel focus')
  print(f'Shuffle {n} | black R {[int(tint(k)[0]) for k in range(35,39)]} | tint {tint(41)} | yellow {[int(yellow(k)) for k in (32,33,40,41,42,43,44)]} | panel {panel(47)}')
  # The two B-CONFIRM recordings both go through the partial mouth pose
  # before and after the wide vowel. Do not compare the colour of the skin
  # here, that has its own coverage for all poses in check_mouth.py.
  def opening(offset):
   r,g,b=pic(n+offset)[215:234,469:492].transpose(2,0,1)
   return int(np.count_nonzero((r<110)&(g<80)&(b<97)))
  for k in (-3,-2,-1):
   area=opening(k)
   check(43<area<90,f'{n+k} onset area {area}')
  for k in (0,1,2):
   area=opening(k)
   check(92<area<136,f'{n+k} vowel area {area}')
  for k in ((30,31,32,33,34,35) if n==949 else (8,9,10,11)):
   area=opening(k)
   check(43<area<90,f'{n+k} lip release area {area}')
  check(opening(40 if n==949 else 18)<20,f'{n} mouth left open')
  # A separate layer of the original glass art stays luminous as the
  # liquid goes dark. A grey multiply over the whole RGBA cell loses it.
  shine=imgs[41][360:370,474:487]
  check(shine[:,:,1].max()>167,f'{n+41} glass glint {shine[:,:,1].max()}')
 # Match recorded RGB means across several poses. These small regions
 # avoid captions, input glyphs, transient effects and the blinking eyes.
 def spot(name,frames,x,y,w,h,goal,tol):
  samples=[pic(n)[y:y+h,x:x+w].mean((0,1)) for n in frames]
  value=np.mean(samples,axis=0).round().astype(int)
  diff=max(abs(value-goal))
  print(f'{name} RGB {value} target {goal} max diff {diff}')
  check(diff<=tol,f'{name} exposure {diff} > {tol}')
 spot('idle reflection',(960,975,1140,1725,1740),399,361,140,51,[146,104,119],12)
 spot('toast reflection',(1290,1320,1485,1500,1515,1530),500,409,91,36,[153,103,127],15)
 spot('glass face',(1215,1230,1245,1260,2430),393,105,143,65,[170,108,118],12)
 judge=(1560,1575,1620,2775,2790)
 spot('judge upper window',judge,401,64,77,62,[174,117,151],18)
 spot('judge lower window',judge,345,478,173,52,[181,144,167],18)
 # Compare the lit panes and the adjacent dark mullion separately. They
 # can average to the right value even when the light spills over the bar.
 spot('judge reflection',judge,344,478,155,22,[236,196,222],13)
 spot('judge right pane',judge,480,478,32,28,[232,181,216],24)
 spot('judge dark post',judge,524,482,46,39,[63,37,45],12)
 spot('judge sill',judge,416,495,172,44,[97,71,86],12)
 # The slumped pose occupies the left side of the same window.
 sleeve=(3420,3480)
 spot('sleeve upper window',sleeve,401,64,77,62,[176,116,150],12)
 spot('sleeve lower window',sleeve,345,478,173,52,[127,82,96],12)
 spot('sleeve dark post',sleeve,524,482,46,39,[53,34,39],14)
 spot('board',judge,504,217,60,79,[24,18,23],7)
 spot('scoreboard edge',judge,783,170,96,189,[36,26,30],9)
 # Resting bottles are independent of the animated numbers above them.
 # Fit the supplied art with an opacity mask, free of any background.
 import struct
 import lz4.block as lz
 from bank import tag
 import cv2
 with (ROOT/'assets/art.bin').open('rb') as f:
  magic,count=struct.unpack('<4sI',f.read(8))
  assert magic==b'PGV1'
  entries={key:(pos,n) for key,pos,n in struct.iter_unpack('<III',f.read(12*count))}
  shot=cv2.cvtColor(pic(1995).astype(np.uint8),cv2.COLOR_RGB2GRAY).astype(np.float32)
  for kind,cx,height,bottom in ((2,423,155,323),(2,480,155,323),(1,537.5,115,324)):
   pos,n=entries[tag('bottle%d'%kind)]
   f.seek(pos)
   w,h,trim=struct.unpack('<HHI',f.read(8))
   assert trim==0
   data=lz.decompress(f.read(n-8),uncompressed_size=w*h*4)
   im=np.frombuffer(data,np.uint8).reshape((h,w,4))
   left=int(cx)-38
   best=[]
   for scaled in range(height-8,height+9):
    t=cv2.resize(im,(round(w*scaled/h),scaled),interpolation=cv2.INTER_AREA)
    ink=cv2.cvtColor(t[:,:,:3],cv2.COLOR_RGB2GRAY).astype(np.float32)
    score=cv2.matchTemplate(shot[150:334,left:left+76],ink,cv2.TM_CCOEFF_NORMED,mask=(t[:,:,3]>170).astype(np.uint8))
    _,strength,_,(x,y)=cv2.minMaxLoc(score)
    best.append((strength,x+left+t.shape[1]/2,y+150+scaled,scaled))
   strength,x,y,size=max(best)
   print(f'Bottle {cx} centre {x} bottom {y} size {size} score {strength:.3f}')
   check(abs(x-cx)<=1 and abs(y-bottom)<=1 and abs(size-height)<=2 and strength>.56,f'bottle {cx} extent {(x,y,size)}')
 for e in errors:print('FAIL',e)
 print(f'{total} turn checks, {len(errors)} failures')
 return len(errors)>0

if __name__=='__main__':
 parser=argparse.ArgumentParser()
 where=parser.add_mutually_exclusive_group(required=True)
 where.add_argument('--host',action='store_true')
 where.add_argument('--vita',action='store_true')
 where.add_argument('--folder',type=Path,help='Read a samples or comparison capture directory.')
 args=parser.parse_args()
 sys.exit(measure(args.folder or ROOT/('build/pairs' if args.host else 'work/emulator/portable/fs/ux0/data/PGST00001/comparison')))
