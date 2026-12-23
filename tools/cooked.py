from ue import *
import re
RAW=WORK/'raw'
class Package:
 def __init__(self,path):
  self.path=path
  b=path.read_bytes()
  self.data=b
  _,self.hd,ni,n2,fl,cs,imp,immap,exm,exb,dep,dh,nm=struct.unpack_from('<13I',b)
  n,l=struct.unpack_from('<II',b,60)
  start=76+8*n
  d=Read(b[start+n*2:start+n*2+l])
  self.names=[]
  for i in range(n):
   z=int.from_bytes(b[start+2*i:start+2*i+2],'big')
   self.names.append((d.read((z&32767)*2).decode('utf-16le') if z&32768 else d.read(z).decode('utf8')))
  self.imports=[struct.unpack_from('<Q',b,o)[0] for o in range(immap,exm,8)]
  self.ex=[]
  for o in range(exm,exb,72):
   offset,size,idx,k,outer,cls,sup,tmp,h,flags,fil=struct.unpack_from('<QQIIQQQQQIB3x',b,o)
   self.ex.append((self.fname(idx,k),b[self.hd+offset:self.hd+offset+size]))
  self.content=b[self.hd:]
  self.width=(nm,dep)
  self.refs=[]
  if nm+16<=self.hd:
   rn,rl=struct.unpack_from('<II',b,nm)
   if rn>0:
    start=nm+16+rn*8
    rd=Read(b[start+rn*2:start+rn*2+rl])
    for i in range(rn):
     z=int.from_bytes(b[start+i*2:start+i*2+2],'big')
     self.refs.append(rd.read((z&32767)*2).decode('utf-16le') if z&32768 else rd.read(z).decode('utf8'))
    postfix=start+rn*2+rl
    for i in range(rn):
     suffix=struct.unpack_from('<I',b,postfix+4*i)[0]
     if suffix:self.refs[i]+='_'+str(suffix-1)
 def ref(self,i):
  if i>=0:return self.lookup(i)
  ptr=self.imports[-i-1]
  if ptr>>62==2:
   return self.refs[(ptr>>32)&0x3fffffff].split('/')[-1]
  return self.lookup(i)
 def fname(self,idx,k=0):
  return self.names[idx]+('_'+str(k-1) if k else '')
 def lookup(self,num):
  return self.ex[num-1][0] if num>0 else ('null' if num==0 else '%016x'%self.imports[-num-1])
def attrs(d):
 """UE's FUnversionedHeader. Return the indices with nonzero values."""
 frag=[];masks=0;idx=0
 while True:
  f=d.num('H')
  idx+=f&127
  for _ in range(f>>9):
   frag.append((idx,masks if f&128 else -1));idx+=1
   if f&128:masks+=1
  if f&256:break
 mask=int.from_bytes(d.read(0 if not masks else (1 if masks<=8 else (2 if masks<=16 else ((masks+31)//32)*4))),'little')
 return [i for i,j in frag if j<0 or not mask&(1<<j)]
def localized():
 langs={}
 for p in (RAW/'Text').glob('*.uasset'):
  pkg=Package(p);d=Read(pkg.content)
  a=attrs(d)
  if a!=[1,2]:print(p,a)
  keys=[d.string() for _ in range(d.num())];n=d.num()
  for i in range(n):
   entry=attrs(d)
   if entry!=[0,1]:print(p,i,entry)
   key=d.string()
   vals=[d.string() for _ in range(d.num())]
   for lang,txt in zip(keys,vals):
    langs.setdefault(lang.lower(),{}).setdefault(p.stem.split('TextData_')[-1],{})[key]=txt
 return langs
def write_text():
 loc=localized()
 for k in ['zh-hans','ja','en']:
  out=WORK/k;out.mkdir(exist_ok=True)
  for cat,rows in loc[k].items():
   (out/(cat+'.txt')).write_text('\n'.join(f'{key}  {v.replace(chr(10)," / ")}' for key,v in rows.items()),encoding='utf8')
  (out/'text.json').write_text(json.dumps(loc[k],ensure_ascii=False,indent=1),encoding='utf8')
 print({k:len(v) for k,v in loc['zh-hans'].items()})
def index():
 return {p.stem:p for p in RAW.rglob('*.uasset')}
if __name__=='__main__':write_text()


