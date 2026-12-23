from pathlib import Path
import struct
from ue import ROOT
def tag(s):
 h=2166136261
 for b in s.lower().encode(): h=((h^b)*16777619)&0xffffffff
 return h
def write(name,items,folder=None):
 assert len(items)==len(set(map(tag,items.keys())))
 out=(folder or ROOT/'assets')/(name+'.bin')
 with out.open('wb') as f:
  f.write(b'PGV1'+struct.pack('<I',len(items)))
  f.write(bytes(len(items)*12))
  desc=[]
  for key in sorted(items,key=tag):
   b=items[key]
   if isinstance(b,Path): b=b.read_bytes()
   f.write(bytes((-f.tell())%16))
   desc.append((tag(key),f.tell(),len(b)))
   f.write(b)
  f.seek(8)
  for v in desc:f.write(struct.pack('<3I',*v))
 print(name,len(items),round(out.stat().st_size/1048576,2),'MiB')
