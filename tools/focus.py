"""Separate rack render for the translated PC match cameras.
Run world.py --match-lights, then tests/bake.cpp --shelf from work/counter/match.
Run this after counter.py. No frames from PC recordings go into the asset banks.
Only the distant cabinet is defocused. Foreground geometry remains live.
"""
import cv2,numpy as np,struct,os
from counter import encode,ROOT,WORK,tag,write
from looks import counter,map_rgb

def rack(i,third=False):
 path=WORK/f'counter/match/build/shelf{i}.ppm'
 src=cv2.imread(str(path))
 assert src.shape==(1200,1600,3)
 rgb=src[:,:,::-1].astype(np.float32)/255
 # Defocus the bottle labels but retain the separation of the iron bars.
 # Keep the lateral spill below the dynamic range of the light boxes.
 y,x=np.ogrid[:1200,:1600]
 center=np.clip((440-np.abs(x-800))/130.,0,1)*np.clip((800-y)/130.,0,1)
 luma=rgb@[.30,.42,.28]
 mask=(np.clip((luma-.27)*1.8,0,1)*center).astype(np.float32)
 light=np.zeros(mask.shape,dtype=np.float32)
 for sigma,weight in [(7,.64),(25,.54),(82,.50)]:
  reduced=cv2.resize(mask,None,fx=.25,fy=.25,interpolation=cv2.INTER_AREA)
  light+=cv2.resize(cv2.GaussianBlur(reduced,(0,0),sigma*.25),(1600,1200))*weight
 a=cv2.GaussianBlur(rgb,(0,0),.48 if third else 1.52)
 a=a*[.92,.92,.89]+.037*center[:,:,None]*[1,.79,.53]
 a+=(1-a)*np.minimum(.97,light[:,:,None]*[.89,.40,.65])
 a+=np.clip((a-.59)*1.4,0,.7)*[.10,.44,.28]
 # The openings saturate at the crest of the light, not across the whole
 # row. Lift both highlights and pink spill without whitening the ironwork.
 peak=np.clip((a[:,:,0]-.68)*3.2,0,1)*center
 a+=peak[:,:,None]*[.26,.29,.145]
 a+=light[:,:,None]*[.049,.030,.026]
 # The PC match camera meters for the luminous bottle cabinet. Retain
 # colour in the peripheral door and armour while lowering exposure.
 edge=np.clip((np.abs(x-800)-303)/178.,0,1)
 a*=1-.56*(edge*edge*(3-2*edge))[:,:,None]
 img=np.uint8(np.clip(cv2.resize(a,(800,600),interpolation=cv2.INTER_AREA)*255+.5,0,255))
 if third:
  # MI_PP_LevelLook_L3 applies the background lookup independently
  # of the face. Keep the ironwork and restore the hotter window
  # highlights in the limited-range bake. No change to room materials.
  toned=map_rgb(img,'L3_BG',1.).astype(np.float32)/255
  red,green,blue=toned.transpose(2,0,1)
  pink=np.clip((red-.23)*3.1,0,1)*np.clip((.78-green)*3.2,0,1)
  toned=np.stack([red*1.065+.032*pink,
                  green*(1.145-.36*pink),
                  blue*(1.06-.22*pink)],axis=2)
  img=np.uint8(np.clip(toned*255+.5,0,255))
 return img

def main():
 scene=ROOT/'assets/materials.bin'
 names=(ROOT/'packaging/materials.txt').read_text('utf8').splitlines()
 names.extend('counter_'+part+suffix for part in ('surface','reveal') for suffix in ('','1','2','3'))
 names={tag(k):k for k in names}
 variants={tag(part+suffix) for part in ('shelf','shelfPatch','shelfSoft','shelfSoftPatch') for suffix in ('','1','2','3')}
 data=scene.read_bytes()
 magic,n=struct.unpack_from('<4sI',data)
 assert magic==b'PGV1'
 out={names[k]:data[o:o+s] for k,o,s in struct.iter_unpack('<III',data[8:8+n*12]) if k not in variants}
 assert len(out)==len(names)
 a,b=rack(0),rack(3)
 y,x=np.where(np.any(a!=b,axis=2))
 assert len(x)>700 and x.min()>=588 and x.max()<700 and y.min()>=128 and y.max()<240,(x.min(),x.max(),y.min(),y.max())
 for i in range(4):
  suffix=str(i) if i else ''
  normal=rack(0,True) if i==2 else counter(a,i) if i else a
  unveiled=rack(3,True) if i==2 else counter(b,i) if i else b
  if i==2:
   v,u=np.where(np.any(normal!=unveiled,axis=2))
   assert len(u)>700 and u.min()>=588 and u.max()<700 and v.min()>=128 and v.max()<240
  out['shelf'+suffix]=encode(normal)
  out['shelfPatch'+suffix]=encode(unveiled[128:240,588:700])
  # The close cameras focus on the rim of a glass or the score digits.
  # Bake the depth of field once, keeping the near geometry at full size.
  def defocus(img):
   return cv2.resize(cv2.GaussianBlur(img,(0,0),1.85),(400,300),interpolation=cv2.INTER_AREA)
  out['shelfSoft'+suffix]=encode(defocus(normal))
  out['shelfSoftPatch'+suffix]=encode(defocus(unveiled)[64:120,294:350])
 write('materials',out,ROOT/'build')
 os.replace(ROOT/'build/materials.bin',scene)
 print('Rack bytes',len(out['shelf']),len(out['shelfPatch']))
if __name__=='__main__':main()
