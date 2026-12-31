"""Sample the game's T_LevelLook colour cubes into a low-cost Vita representation."""
from art import *
import numpy as np
from bank import tag
from scipy.ndimage import map_coordinates
@lru_cache(maxsize=7)
def lut(kind):
 x=np.asarray(texture('T_LevelLook_LUT_'+kind))[:,:,:3]
 assert x.shape==(512,512,3)
 # 8 x 8 tiles of 64 x 64. Red advances across one tile, green down it.
 return x.reshape(8,64,8,64,3).transpose(0,2,1,3,4).reshape(64,64,64,3)
def map_rgb(src,kind,gain):
 coords=np.moveaxis(src[:,:,[2,1,0]].astype(np.float32),2,0)*(63*gain/255)
 table=lut(kind)
 return np.stack([map_coordinates(table[:,:,:,c],coords,order=1,mode='nearest') for c in range(3)],axis=2)
def counter(src,stage):
 # The direct colour lookup clips more of a baked room than the PC HDR
 # pipeline. Keep part of the ungraded plate for shadow detail on the Vita.
 gain=(1.,1.,1.,1.1)[stage]
 colour=map_rgb(src,'L%d_BG'%(stage+1),gain)
 return np.uint8(np.clip(src*.30+colour*.70+.5,0,255))
def actor():
 lines=['// Derived from the original T_LevelLook_LUT_Fam maps by tools/looks.py.']
 def table(dtype,name,nums,width=32):
  nums=list(nums)
  lines.append('static constexpr '+dtype+' '+name+'[]={')
  for i in range(0,len(nums),width):
   lines.append(' '+','.join(map(str,nums[i:i+width]))+',')
  lines.append('};')
 grad=[]
 for stage in (2,3):
  a=lut('L%d_Fam'%stage)
  for c in range(3):
   assert np.max(a[:,:,:,c].std(tuple(ax for ax in range(3) if ax!=2-c)))<.01
  tone=np.arange(256,dtype=np.uint8).reshape((1,256,1)).repeat(3,axis=2)
  dest=map_rgb(tone,'L%d_Fam'%stage,1.05 if stage==3 else 1.)
  grad.extend(dest[0].T.flatten())
 table('u8','actorCurves',grad)
 # Keep the original greyscale lookup for the source audit. The level-four
 # character is in colour in the PC footage and does not apply this table.
 assert np.all(np.ptp(lut('L4_Fam'),axis=3)==0)
 blue,green,red=np.mgrid[0:32,0:32,0:32]
 full=(np.stack([red,green,blue],axis=3)*8+3.5).reshape((1024,32,3))
 table('u8','actorL4',map_rgb(full,'L4_Fam',1.06)[:,:,0].flatten(),48)
 keys=[line.split(' ')[0] for line in (WORK/'sprites.txt').read_text('utf8').splitlines()]
 keys+= [k for k in (ROOT/'packaging/art-names.txt').read_text('utf8').splitlines() if k.startswith('scorePose') and k not in keys]
 want=[x for x in keys if x.startswith(('wave','stand','T_FamMouth_','T_FAM_','scorePose')) and 'TRICK_TYPE-' not in x]
 ids=sorted(tag(x)for x in want)
 allkeys=[tag(k) for k in keys]+[x^((level*0x3c6ef365)&0xffffffff) for x in ids for level in (1,2,3,4,5,6,8,9,12,14)]
 assert len(allkeys)==len(set(allkeys))
 table('u32','actorLookIds',('0x%08xu'%x for x in ids),8)
 (ROOT/'src/looks.inc').write_text('\n'.join(lines)+'\n',encoding='utf8')
 print('Stage colour targets',len(ids),'plus the keyed character clips')
if __name__=='__main__':actor()
