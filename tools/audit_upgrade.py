"""Compare old PS Vita VPKs to the unpacked banks or to a new VPK, read-only.

Keys are the actual PGV1 directory IDs. The digest includes the payload
header, compression, frame data and offsets within that entry. Text uses
the original UTF-8 bytes, not a localised display value.
"""
import argparse,hashlib,struct,zipfile
from pathlib import Path
from contextlib import ExitStack
from restore import ROOT

def get(data,kind):
 view=memoryview(data)
 values={}
 if kind=='strings':
  n=struct.unpack_from('<I',view)[0]
  start=4
  for i in range(n):
   kn,vn=struct.unpack_from('<HH',view,start)
   start+=4
   k=bytes(view[start:start+kn]).decode('utf-8')
   start+=kn
   assert k not in values
   values[k]=hashlib.sha256(view[start:start+vn]).digest()
   start+=vn
  assert start==len(view)
 else:
  assert data[:4]==b'PGV1'
  n=struct.unpack_from('<I',view,4)[0]
  last=8+n*12
  for k,o,s in struct.iter_unpack('<III',view[8:last]):
   assert last<=o<len(view) and 0<s<=len(view)-o and k not in values
   last=o+s
   values[k]=hashlib.sha256(view[o:last]).digest()
 assert n==len(values)
 return values

def entries(z,kind):
 path='assets/'+kind+'.bin'
 return get(z.read(path) if z else (ROOT/path).read_bytes(),kind)

def audit(releases,current):
 kinds='art strings sound speech movie fonts materials'.split()
 with ExitStack() as stack:
  new=stack.enter_context(zipfile.ZipFile(current)) if current else None
  current_banks={kind:entries(new,kind) for kind in kinds}
  print('Target:',current.name if current else 'assets/ (work tree)')
  print('package,bank,previous,now,unchanged,updated,added,removed')
  failures=0
  for p in releases:
   with zipfile.ZipFile(p) as old:
    for kind in kinds:
     a=entries(old,kind)
     b=current_banks[kind]
     same=sum(a[k]==b[k] for k in a.keys()&b.keys())
     missing=a.keys()-b.keys()
     updated=len(a)-same-len(missing)
     print(','.join(map(str,(p.stem,kind,len(a),len(b),same,updated,len(b.keys()-a.keys()),len(missing)))))
     if missing:
      print('Missing keys:',', '.join('%08x'%k if isinstance(k,int) else k for k in sorted(missing)))
      failures+=len(missing)
     if kind in ('art','strings','sound','speech','movie') and p.stem.endswith('0.9.2'):
      failures+=updated
  if failures:raise SystemExit('Unexpected losses or replaced 0.9.2 media entries: %d'%failures)
  print('No prior entry IDs lost. This compares packed assets, not story reachability.')
if __name__=='__main__':
 ap=argparse.ArgumentParser(description=__doc__)
 ap.add_argument('old',nargs='+',type=Path)
 ap.add_argument('--current',type=Path)
 args=ap.parse_args()
 audit(args.old,args.current)
