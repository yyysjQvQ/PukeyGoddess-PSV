"""Read the unencrypted, cooked PC containers used by PGST 1.0.2.
Only the supplied game directory is read. No executable patching or game process is used.
"""
from pathlib import Path
import struct,os,ctypes as ct,sys,io,collections,json,mmap,bisect
ROOT=Path(__file__).resolve().parents[1]
WORK=ROOT/'work'
GAMEID='PUKEY_GODDESS_SHOT_TRICK'
# Allow an explicit location or an adjacent copy. Keep the existing same-drive Steam default.
def game_path():
 if os.environ.get('PGST_GAME'):return Path(os.environ['PGST_GAME'])
 adjacent=ROOT.parent/GAMEID
 if adjacent.is_dir():return adjacent
 return Path(ROOT.anchor)/'SteamLibrary/steamapps/common'/GAMEID
GAME=game_path()
PAKS=GAME/GAMEID/'Content/Paks'
class Read(io.BytesIO):
 def num(self,fmt='I'):
  n=struct.calcsize('<'+fmt)
  return struct.unpack('<'+fmt,self.read(n))[0]
 def tup(self,fmt):
  return struct.unpack('<'+fmt,self.read(struct.calcsize('<'+fmt)))
 def string(self):
  n=self.num('i')
  if abs(n)>20_000_000:raise ValueError((n,self.tell()))
  return self.read(-2*n if n<0 else n).decode('utf-16le' if n<0 else 'utf8','replace').rstrip('\0')
def decomp(b,sz):
 if not hasattr(decomp,'dll'):
  path=os.environ.get('PGST_OODLE')
  if not path:
   for base in [GAME.parent,ROOT/'work']:
    path=next(base.rglob('oo2core_9_win64.dll'),None)
    if path:break
  if not path: raise FileNotFoundError('Set PGST_OODLE to the path of a local Oodle 9 decompression library.')
  decomp.dll=ct.CDLL(str(path)).OodleLZ_Decompress
  decomp.dll.argtypes=[ct.c_char_p,ct.c_ssize_t,ct.c_void_p,ct.c_ssize_t,ct.c_int,ct.c_int,ct.c_int,ct.c_void_p,ct.c_ssize_t,ct.c_void_p,ct.c_void_p,ct.c_void_p,ct.c_ssize_t,ct.c_int]
  decomp.dll.restype=ct.c_ssize_t
 dst=ct.create_string_buffer(sz+64)
 ret=decomp.dll(b,len(b),dst,sz,1,0,0,None,0,None,None,None,0,3)
 if ret!=sz:raise ValueError(('codec',len(b),sz,ret))
 return dst.raw[:sz]
class Io:
 def __init__(self):
  p=next(PAKS.glob('*Windows.utoc'))

  with p.with_suffix('.ucas').open('rb') as f:self.f=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
  b=p.read_bytes()
  assert b[:16]==b'-==--==--==--==-' and b[16]==8 and b[80]==9
  start,n,nblock,bs,nmethod,ms,self.blocksize,di,_=struct.unpack_from('<9I',b,20)
  ids=b[start:start+12*n]
  self.ids=[ids[i:i+12] for i in range(0,len(ids),12)]
  start+=12*n
  self.reg=[(int.from_bytes(b[i:i+5],'big'),int.from_bytes(b[i+5:i+10],'big')) for i in range(start,start+10*n,10)]
  start+=10*n+struct.unpack_from('<I',b,84)[0]*4+struct.unpack_from('<I',b,96)[0]*4
  self.blocks=[(int.from_bytes(b[i:i+5],'little'),int.from_bytes(b[i+5:i+8],'little'),int.from_bytes(b[i+8:i+11],'little'),b[i+11]) for i in range(start,start+nblock*bs,bs)]
  start+=nblock*bs
  assert b[start:start+5]==b'Oodle'
  d=Read(b[start+nmethod*ms:start+nmethod*ms+di])
  self.root=d.string()
  dirs=[d.tup('4i') for _ in range(d.num())]; files=[d.tup('3i') for _ in range(d.num())]
  names=[d.string() for _ in range(d.num())]
  self.index={}
  def each(i,pre):
   while i>=0:
    name,child,i,f=dirs[i]
    prefix=pre+(names[name]+'/' if name!=-1 else '')
    if child!=-1:each(child,prefix)
    while f>=0:
     nm,f,user=files[f]
     self.index[prefix+names[nm]]=user
  each(0,'')
  self.byid={id[:8]:i for i,id in enumerate(self.ids) if id[-1]==1}
 def get(self,name):
  i=self.index[name] if isinstance(name,str) else name
  off,sz=self.reg[i]; bs=self.blocksize
  buf=bytearray()
  for bi in range(off//bs,(off+sz+bs-1)//bs):
   start,csize,usize,method=self.blocks[bi]
   b=self.f[start:start+csize]
   if method:b=decomp(b,usize)
   buf.extend(b)
  out=bytes(buf[off%bs:off%bs+sz])
  assert len(out)==sz
  return out
class Pak:
 def __init__(self):
  p=next(PAKS.glob('*Windows.pak'))
  with p.open('rb') as f:self.f=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ)
  magic,ver,ind,ln=struct.unpack_from('<IIQQ',self.f,len(self.f)-204)
  assert magic==0x5a6f12e1 and ver==12 and not self.f[-205]
  d=Read(self.f[ind:ind+ln]); self.root=d.string(); n=d.num(); seed=d.num('Q')
  for _ in range(2):
   assert d.num()==1
   offset,size=d.tup('QQ'); d.read(20)
  self.desc=d.read(d.num()); self.unencoded=d.read()
  d=Read(self.f[offset:offset+size])
  self.index={}
  for _ in range(d.num()):
   prefix=d.string()
   for _ in range(d.num()):
    name=d.string(); idx=d.num('i')
    self.index[(prefix+name).lstrip('/')]=idx
  assert len(self.index)==n,(len(self.index),n)
 def info(self,name):
  idx=self.index[name]
  if idx<0:raise ValueError((name,idx))
  d=Read(self.desc[idx:idx+32]); flags=d.num(); method=(flags>>23)&63
  assert not flags&0x400000
  bsize=(flags&63)<<11
  if (flags&63)==63:bsize=d.num()
  off=d.num('I' if flags&0x80000000 else 'Q')
  size=d.num('I' if flags&0x40000000 else 'Q')
  compressed=d.num('I' if flags&0x20000000 else 'Q') if method else size
  nb=(flags>>6)&65535
  header=53+(4+16*nb if method else 0)
  return off,size,compressed,method,nb,bsize,header
 def get(self,name):
  off,size,compressed,method,nb,bsize,header=self.info(name)
  start=off+header
  if not method:return self.f[start:start+size]
  assert nb==struct.unpack_from('<I',self.f,off+48)[0]
  buf=bytearray()
  for i in range(nb):
   s,e=struct.unpack_from('<QQ',self.f,off+52+16*i)
   b=self.f[off+s:off+e]
   buf.extend(decomp(b,min(bsize,size-len(buf)) if nb>1 else size))
  assert len(buf)==size
  return bytes(buf)
if __name__=='__main__':
 WORK.mkdir(exist_ok=True)
 for typ in (Io,Pak):
  obj=typ()
  print(typ.__name__,len(obj.index),obj.root)
  print(collections.Counter(Path(s).suffix for s in obj.index).most_common(40))
  (WORK/(typ.__name__+'.txt')).write_text('\n'.join(sorted(obj.index)),encoding='utf8')
  for path in sorted(obj.index):
   if path.startswith(GAMEID+'/Content/') and (path.endswith(('.umap','.locres','.mp4','.bk2','.csv','.json'))):
    print(path, obj.reg[obj.index[path]][1] if typ==Io else obj.info(path)[1])
  test=next(s for s in obj.index if s.startswith(GAMEID+'/Content/') and s.endswith(('.uasset','.mp4')))
  print(test,obj.get(test)[:80])

