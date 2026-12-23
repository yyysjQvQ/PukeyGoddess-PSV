"""Check the colour and painting layers of actual host --lighting frames."""
from pathlib import Path
import numpy as np
from PIL import Image
ROOT = Path(__file__).resolve().parents[1]
def read(camera, fx, stage, paintings):
 path=ROOT/'build/screens'/f'stage-{camera}-{fx}-{stage}-{paintings}.ppm'
 with Image.open(path) as src:
  assert src.mode=='RGB' and src.size==(960,544),path
  return np.asarray(src,dtype=np.int16)
def check():
 pairs=0
 for camera in ['pick','cup','counter']:
  lo,hi=960*544,0
  for setting in range(3):
   for look in range(5):
    a=read(camera,setting,look,0);b=read(camera,setting,look,2)
    if setting==0:
     # With effects disabled the two painting states must still be distinct.
     assert np.array_equal(a,read(camera,0,0,0)),(camera,setting,look)
     assert np.array_equal(b,read(camera,0,0,2)),(camera,setting,look)
    count=int(np.any(a!=b,axis=2).sum())
    assert 500<count<11000,(camera,setting,look,count)
    lo=min(lo,count);hi=max(hi,count);pairs+=1
    if camera=='cup':
     # Compare the same central section of the character in every view.
     for image in (a,b):
      actor=image[95:198,376:586]
      diff=abs(actor[:,:,0]-actor[:,:,1])
      assert diff.mean()>20 and (diff>30).sum()>4000,(setting,look)
  print(camera,'15 painting pairs, affected pixels',lo,'to',hi)
 assert pairs==45
 print('90 frames. All cup scenes keep character colour, including the fourth stage with the optional filter.')
if __name__=='__main__':check()
