from cooked import *
from bank import write
import math
def build():
 idx=index();p=Package(idx['DA_FamMouthTable']);d=Read(p.content);attrs(d)
 lines=['// Per-frame offsets and sprite variants from DA_FamMouthTable.',
        'struct MouthShape{int face,level,left,width,height;u16 y[48];u8 alt[48];};','static const MouthShape shapes[]={']
 for i in range(d.num()):
  attrs(d);key=d.string();d.string();w,h,n,fps=d.tup('4I')
  assert (w,h,fps)==(3840,2160,24)
  for j in range(2):
   a=attrs(d);idx0=d.num('i')
   names=[p.ref(d.num("i"))for _ in range(d.num())]
   x,y,s,t,x2,y2,w2,h2=d.tup('8I')
   ys=[d.num()+y2-y for _ in range(d.num())]
   arr=list(d.read(d.num()))
   if n!=48:continue
   assert len(ys)==48 and (not arr or max(arr)<=len(names))
   lines.append(' {%d,%d,%d,%d,%d,{%s},{%s}},'%(int(key[-2:]),j+1,x2,w2,h2,','.join(map(str,ys)),','.join(map(str,arr))))
 assert d.tell()+8==len(p.content)
 (ROOT/'src/mouth.inc').write_text('\n'.join(lines+['};'])+'\n',encoding='utf8')
 envelopes={}
 for path in (RAW/'Audio').rglob("*.uasset"):
  if not path.with_suffix('.ubulk').exists():continue
  if path.parent.name in ('BGM','ME','SE'):continue
  p=Package(path);d=Read(p.content)
  if 12 not in attrs(d):continue
  count=d.num()
  if count>8000:continue
  values=[]
  for i in range(count):
   a={j:d.num("f") for j in attrs(d)}
   values.append(a.get(0,0))
  if not values:continue
  peak=max(.25,max(values))
  curve=bytearray()
  for i,v in enumerate(values):
   smooth=max(values[max(0,i-1):min(count,i+3)])
   curve.append(2 if smooth>=peak*.39 else 1 if smooth>peak*.082 else 0)
  envelopes[path.stem]=bytes(curve)
 print('Voice curves',len(envelopes))
 write('speech',envelopes)
if __name__=='__main__':build()
