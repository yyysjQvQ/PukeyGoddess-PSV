"""Count non-grey pixels on PC plates BEFORE resizing, then verify every packed pixel."""
from sprites import texture, fit, np, paths, WORK, lz, struct, tag
from validate_assets import entries
import csv, hashlib

def counts(pixels):
 rgb=np.asarray(pixels,dtype=np.uint8).reshape((-1,4))
 mask=rgb[:,3]!=0
 span=np.ptp(rgb[:,:3],axis=1)[mask]
 # Keep both the raw maximum and tiny differences in the audit. DXT and
 # resizing can differ by one or two steps even on near-neutral plates.
 return len(span),int((span>4).sum()),int(span.max()),int((span>0).sum())

def main():
 labels=[n for n in paths if n.startswith(('T_EVENT_','T_ENDING_','T_SPECIALART_')) and n not in ('T_EVENT_010_090','T_EVENT_030_030','T_SPECIALART_030')]
 by_id={tag(n):n for n in labels}
 assert len(by_id)==len(labels)
 out=[]
 for k,data in entries('art'):
  if k not in by_id: continue
  name=by_id.pop(k)
  original=texture(name).convert('RGBA')
  before=counts(original)
  w,h,pad=struct.unpack_from('<HHI',data)
  after=lz.decompress(data[8:],4*w*h)
  assert pad==0
  scaled=fit(original.copy(),960,540).convert('RGBA')
  assert scaled.size==(w,h) and scaled.tobytes()==after
  result=counts(scaled)
  assert bool(before[1])==bool(result[1]),name
  out.append([name,*original.size,*before,w,h,*result,hashlib.sha256(original.tobytes()).hexdigest(),hashlib.sha256(after).hexdigest()])
 assert not by_id
 greys=[r[0] for r in sorted(out) if r[4]==0]
 for prefix in ('T_ENDING_','T_EVENT_','T_SPECIALART_'):
  rows=[r for r in out if r[0].startswith(prefix)]
  print(prefix,len(rows),'originals,',sum(bool(r[4]) for r in rows),'non-grey.')
 print('Source plates with maximum RGB channel range <= 4:',', '.join(greys))
 assert max(r[5] for r in out if r[0].startswith('T_ENDING_') and r[4]==0)<=2
 assert [r for r in greys if r.startswith('T_ENDING_')]==['T_ENDING_%03d'%i for i in (0,10,20,30,40,50,70,80)]
 with (WORK/'original-colour.csv').open('w',encoding='utf-8-sig',newline='') as stream:
  writer=csv.writer(stream)
  writer.writerow(['entry','source width','source height','visible PC','PC spread >4','max PC spread','PC spread >0','Vita width','Vita height','visible Vita','Vita spread >4','max Vita spread','Vita spread >0','SHA-256 decoded PC RGBA','SHA-256 packed RGBA'])
  writer.writerows(sorted(out))
 print(len(out),'plates. Exact resized RGBA verified. No changes in colour classification.')
if __name__=='__main__':main()
