"""Build the three fixed-camera score poses from the supplied two-layer sheets.

Keep the original BACK + FRONT assets for every other camera, including the
first two frames of a deal. On this camera all moving pixels are opaque in
both drawings, so the smaller eye/mouth tiles replace the base losslessly.
"""
import struct,os
from pathlib import Path
from bank import tag,write
from validate_assets import entries,ROOT,lz
from movie import relight
from art import texture
import numpy as np
from PIL import Image

SETS={'A':(1,10,13),'B':(1,10,13),'C':(1,2,3,4)}

def src(letter,frame):
 w,top=(1444,-110) if letter=='B' else (1404,-99)
 h=round(w*9/16)
 x,y=w//2-180,-top
 # Combine at the source registration while the layers are still 1920x1080.
 b,f=[texture('T_FAM_RESULT_A_TYPE%s_01_%s_%04d'%(letter,s,frame))for s in ('BACK','FRONT')]
 assert b.size==f.size==(1920,1080)
 a=Image.alpha_composite(b,f).resize((w,h),Image.Resampling.LANCZOS)
 z=np.array(a);z[:,:,:3]=relight(z[:,:,:3])
 out=np.zeros((544,960,4),dtype='u1')
 out[:,:w-x]=z[y:y+544,x:]
 return out

def rect(mask):
 y,x=np.where(mask)
 return max(0,int(x.min()-2)),max(0,int(y.min()-2)),min(960,int(x.max()+3)),min(544,int(y.max()+3))

def tiles():
 for letter,frames in SETS.items():
  for i in frames:
   a=src(letter,i)
   if i==1:
    base=a;mask=a[:,:,3]>0
   else:
    mask=np.any(a!=base,axis=2)&((a[:,:,3]>0)|(base[:,:,3]>0))
    assert np.all(a[mask,3]==255) and np.all(base[mask,3]==255)
   x,y,u,v=rect(mask)
   tile=a[y:v,x:u].copy()
   if i!=1:
    # Preserve the static outline where the updated bounding box reaches
    # a transparent hair edge. No alpha is added twice at that boundary.
    tile[tile[:,:,3]!=255]=0
   proof=np.zeros_like(a) if i==1 else base.copy()
   np.copyto(proof[y:v,x:u],tile,where=tile[:,:,3:]>0)
   assert np.array_equal(a[:,:,3],proof[:,:,3])
   assert np.array_equal(proof[a[:,:,3]>0],a[a[:,:,3]>0])
   yield letter,i,'scorePose%s%02d'%(letter,i),x,y,tile


def edges(items):
 # Bake only the fixed shades above the two chin-on-hand shots.
 # Keep grain, moving smoke, dynamic lenses and counter lights live.
 from fill import decode,sample
 shade,soft,edge=(decode(items[k]) for k in ('shade','soft','stageEdge2'))
 y,x=np.mgrid[1:544:2,1:960:2]
 for room in (1,2):
  u=x if room==1 else np.interp(x,[0,164,480,960],[0,320,480,960])
  tint=sample(edge,u/960,y/544)
  alpha=tint[:,:,3:]/255
  colour=tint[:,:,:3]*alpha
  def add(tex,u,v,col,weight):
   value=sample(tex,u,v)[:,:,3]/255
   k=(weight*value*((u>=0)&(u<=1)&(v>=0)&(v<=1)))[:,:,None]
   colour[:]=colour*(1-k)+np.array(col)*k
   alpha[:]=k+alpha*(1-k)
  add(shade,x/960,(y-402)/142,(16,0,12),41/255)
  add(soft,.5+(x-125)/825,.5+(y-2)/355,(0,0,4),193/255)
  # Locations of the window falloff measured on the two 1.2 score
  # cameras. The second room leaves the right cheek in brighter light.
  falloff=((32,44,198,276,.97),(-12,438,150,371,.97),
           (87,547,489,99,.99),(252,239,300,492,.065)) if room==1 else (
           (70,70,209,218,.97),(18,438,164,696,.97),
           (167,520,302,108,.99),(48,264,306,1261,.06))
  for cx,cy,radius,height,weight in falloff:
   add(soft,.5+(x-cx)/(2*radius),.5+(y-cy)/(2*height),(5,0,4),weight)
  rgb=colour/np.maximum(alpha,1e-8)
  yield 'sleeveEdge%d'%room,np.rint(np.dstack((rgb,alpha*255))).clip(0,255).astype('u1')

def build():
 from tempfile import TemporaryDirectory
 labels=ROOT/'packaging/art-names.txt'
 names={tag(x):x for x in labels.read_text('utf8').splitlines()}
 before={names[k]:v for k,v in entries('art')}
 items=dict(before)
 header=['// Generated from the native score camera by tools/score_art.py.']
 arrays={l:[] for l in SETS}
 for letter,i,name,x,y,tile in tiles():
  h,w,_=tile.shape
  items[name]=struct.pack('<HHI',w,h,0)+lz.compress(tile.tobytes(),store_size=False)
  assert lz.decompress(items[name][8:],w*h*4)==tile.tobytes()
  old='T_FAM_RESULT_A_TYPE%s_01_BACK_%04d'%(letter,i)
  assert old in before and old.replace('BACK','FRONT') in before
  arrays[letter].append(' {tag("%s"),tag("%s"),%d,%d},'%(old,name,x,y))
  print(name,(x,y),w,h,len(items[name]))
 for name,e in edges(before):
  items[name]=struct.pack('<HHI',480,272,0)+lz.compress(e.tobytes(),store_size=False)
 assert len(items)==900 and len({tag(k) for k in items})==len(items)
 for letter,poses in arrays.items():
  header+=['inline constexpr Pose poses'+letter+'[] = {',*poses,'};']
 with TemporaryDirectory(dir=ROOT/'work') as stage:
  path=Path(stage)
  write('art',items,path)
  with (path/'art.bin').open('rb') as f:
   assert f.read(8)==struct.pack('<4sI',b'PGV1',len(items))
   table=[struct.unpack('<III',f.read(12)) for _ in items]
   for (key,off,n),name in zip(table,sorted(items,key=tag)):
    f.seek(off)
    assert tag(name)==key and f.read(n)==items[name]
  if items!=before:os.replace(path/'art.bin',ROOT/'assets/art.bin')
 labels.write_text('\n'.join(sorted(items))+'\n',encoding='utf8')
 (ROOT/'src/score_poses.inc').write_text('\n'.join(header)+'\n',encoding='utf8')
if __name__=='__main__':build()
