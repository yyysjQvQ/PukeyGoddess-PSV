"""Verify rendered composites. Only compare shots at a matching movie frame."""
from mouth_light import ROOT,np,poses
import sys
def verify(folder):
 skin=unchanged=ink=0;worst=0;before=[];after=[]
 lit={stage:[]for stage in (1,2,4,5,6)}
 for face,level,left,w,h,top,variants in poses():
  for alt in sorted(set(variants)):
   i=variants.index(alt)
   key='lip-%02d-%d-%d'%(face,level,alt)
   pair=[]
   for n in range(2):
    buf=(folder/(key+'-%d.ppm'%n)).read_bytes()
    assert buf.startswith(b'P6\n960 544\n255\n')
    pair.append(np.frombuffer(buf.split(b'\n',3)[-1],dtype=np.uint8).reshape((544,960,3)).astype(np.int16))
   old,new=pair
   changed=np.max(np.abs(old-new),axis=2)
   x0,y0=left//2-481,top[i]//2-165
   x1,y1=x0+w//2+3,y0+h//2+3
   mask=changed>0
   if face>5:
    assert not mask.any(),key
    unchanged+=1;continue
   assert mask.sum()==np.sum(mask[y0:y1,x0:x1]),key
   window=old[y0:y1,x0:x1]
   solid=np.max(window,axis=2)==0
   assert solid.sum()>10 and np.max(new[y0:y1,x0:x1][solid])==0,key
   ink+=int(solid.sum())
   # The two side strips are visible skin in the film, outside the lip cel.
   surround=np.concatenate([old[253:287,x0-12:x0],old[253:287,x1:x1+12]],axis=1)
   ref=np.median(surround[(surround[:,:,0]>205)&(surround[:,:,0]<250)&(surround[:,:,1]>120)],axis=0)
   block=(old[:,:,0]>193)&(new[:,:,0]>208)&(changed>=7)
   assert block.sum()>35,key
   d0=np.max(np.abs(np.median(old[block],axis=0)-ref))
   d1=np.max(np.abs(np.median(new[block],axis=0)-ref))
   assert d1<=4 and d1<d0,(key,ref,d0,d1)
   before.append(d0);after.append(d1)
   tone=(surround[:,:,0]>205)&(surround[:,:,0]<250)&(surround[:,:,1]>120)
   for stage,records in lit.items():
    buf=(folder/(key+'-g%d.ppm'%stage)).read_bytes()
    assert buf.startswith(b'P6\n960 544\n255\n')
    image=np.frombuffer(buf.split(b'\n',3)[-1],dtype=np.uint8).reshape((544,960,3)).astype(np.int16)
    sides=np.concatenate([image[253:287,x0-12:x0],image[253:287,x1:x1+12]],axis=1)
    target=np.median(sides[tone],axis=0)
    local=np.median(image[block],axis=0)
    assert np.isfinite(target).all() and len(sides[tone])>45
    records.append((float(np.max(np.abs(local-target))),key))
   worst=max(worst,d1);skin+=1
 assert skin==14 and unchanged==10
 print('24 rendered mouth pairs: 10 ink-only frames unchanged, 14 skin-backed variants improved.')
 print('Median skin vs local film, maximum RGB distance %.1f -> %.1f out of 255.'%(max(before),worst))
 print(ink,'black pixels unchanged. No changed pixels outside the active mouth rectangle.')
 for stage,records in lit.items():
  assert len(records)==14
  print(f'Light {stage}: {len(records)} rendered variants. Max median channel difference {max(records)[0]:.1f} in {max(records)[1]}')
 assert max(max(records)[0]for records in lit.values())<=5
if __name__=='__main__':verify(ROOT/('work/emulator/portable/fs/ux0/data/PGST00001' if '--vita' in sys.argv else 'build/screens'))
