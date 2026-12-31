"""Verify the GPU readbacks of all ten unlit score poses, including patch edges."""
from validate_assets import ROOT,entries,tag,lz
from PIL import Image
import sys,struct,re,numpy as np
from pathlib import Path
def main(folder):
 data=dict(entries("art"))
 positions=(ROOT/'src/score_poses.inc').read_text('utf8')
 sheets=(ROOT/'src/flipbooks.inc').read_text('utf8')
 def canvas(key):
  raw=data[tag(key)]
  w,h,pad=struct.unpack_from('<HHI',raw)
  assert pad==0
  return np.frombuffer(lz.decompress(raw[8:],4*w*h),np.uint8).reshape((h,w,4))
 for letter,count in zip("ABC",(3,3,4)):
  items=re.findall(r'tag\("(T_FAM_RESULT_A_TYPE'+letter+r'_01_BACK_\d+)"\),tag\("(scorePose\w+)"\),(\d+),(\d+)',positions)
  assert len(items)==count
  back,front=[re.findall(r'T_FAM_RESULT_A_TYPE'+letter+r'_01_'+s+r'_(\d+)"',sheets) for s in ('BACK','FRONT')]
  assert front==back and set(back)=={name[-4:]for name,*_ in items},letter
  for index,(_,key,x,y) in enumerate(items):
   x,y=int(x),int(y)
   tile=canvas(key).astype(np.int32)
   h,w=tile.shape[:2]
   if index==0:
    base=np.empty((544,960,3),np.int32)
    base[:]=(42,27,51)
   else:assert np.all((tile[:,:,3]==0)|(tile[:,:,3]==255))
   expected=base.copy()
   target=expected[y:y+h,x:x+w]
   alpha=tile[:,:,3:]
   target[:]=(tile[:,:,:3]*alpha+target*(255-alpha)+127)//255
   if index==0:base=expected
   with Image.open(folder/f'score-native-{letter}-{index}.ppm')as im:
    assert im.size==(960,544)and im.mode=='RGB'
    delta=np.abs(expected-np.array(im,dtype=np.int32))
   print(key,'max',delta.max(),'mean %.6f'%delta.mean(),'above1',np.count_nonzero(delta>1))
   assert delta.max()<=1 and delta.mean()<.01,key
 print("PASS 10 native score poses, 5222400 pixels, matching source clocks")
if __name__=='__main__':main(Path(sys.argv[1])if len(sys.argv)>1 else ROOT/'build/screens')
