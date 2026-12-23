"""Verify lossless edge extension for every frame of the held drinking action.

The source art bank stays untouched. The renderer can store a smaller view
in GPU memory because all pixels around the hand are the exact same RGBA.
"""
from pathlib import Path
import struct
from validate_assets import entries,tag,ROOT,WORK,lz,np

def main():
 selected={tag('Player_Drink%d'%n):n for n in range(12)}
 cells={}
 total=0;after=0;clear=0;kept=0
 for key,packed in entries('art'):
  if key not in selected:continue
  w,h,pivot=struct.unpack_from('<HHI',packed)
  assert (w,h,pivot)==(800,450,0x80000000)
  image=np.frombuffer(lz.decompress(packed[8:],4*w*h),dtype=np.uint8).reshape((h,w,4))
  yy,xx=np.where(np.any(image!=image[0,0],axis=2))
  if len(xx):
   left=max(0,(int(xx.min())-3)//8*8)
   top=max(0,(int(yy.min())-3)//2*2)
   right=min(w,(int(xx.max())+11)//8*8)
   bottom=min(h,(int(yy.max())+5)//2*2)
  else:left=top=0;right=bottom=8
  crop=image[top:bottom,left:right]
  restored=np.pad(crop,((top,h-bottom),(left,w-right),(0,0)),mode='edge')
  assert np.array_equal(image,restored)
  assert tuple(image[0,0])==(0,15,39,32),selected[key]
  field=np.all(image==[0,15,39,32],axis=2)
  preview=restored.copy()
  preview[field,3]=0
  assert np.array_equal(image[~field],preview[~field])
  assert np.array_equal(image[:,:,:3],preview[:,:,:3])
  assert not preview[field,3].any()
  clear+=int(field.sum());kept+=int((~field).sum())
  assert crop.nbytes<=4*(w*top+left) or left==top==0
  match=selected[key]
  cells[match]=f' {{0x{key:08x}u,{left},{top},{right-left},{bottom-top}}}, // Player_Drink{match}'
  total+=image.nbytes;after+=crop.nbytes
 assert len(cells)==12
 code=['// Exact clamped windows verified by tools/drink_roi.py.',
       'struct EdgeCell {u32 id;u16 x,y,w,h;};',
       'static constexpr EdgeCell drinkCells[]={']+[cells[k]for k in sorted(cells)]+['};']
 (ROOT/'src/drink.inc').write_text('\n'.join(code)+'\n',encoding='utf8')
 print('All 12 clamped frames restore exactly,',total//4,'RGBA pixels.')
 print("Exact background samples made clear at upload:",clear,"other RGBA texels unchanged:",kept)
 print('Texture bytes',total,'to',after,'reduction %.2f MiB'%((total-after)/(1024**2)))
if __name__=='__main__':main()
