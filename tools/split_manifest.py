"""Generate a small read-only checklist for the external data edition."""
from pathlib import Path
from check_split import manifest,require
from restore import ROOT,digest

def fingerprint(data):
 h=2166136261
 for b in data:h=((h^b)*16777619)&0xffffffff
 return h

def generate(folder):
 m=manifest()
 rows=[]
 for name,item in sorted(m.items()):
  path=ROOT/'assets'/name
  require(path.is_file()and not path.is_symlink()and path.stat().st_size==item['bytes']and digest(path)==item['sha256'],'Wrong asset '+name)
  with path.open('rb') as f:
   a=f.read(256);f.seek(-256,2);b=f.read(256)
  require(len(a)==len(b)==256,'Bank too small')
  rows.append(' {"%s",%du,0x%08xu,0x%08xu},'%(name,item['bytes'],fingerprint(a),fingerprint(b)))
 data=('\n'.join(rows)+'\n').encode('ascii')
 p=Path(folder)/'split_banks.inc'
 if not p.exists()or p.read_bytes()!=data:p.write_bytes(data)
 print('Verified',len(rows),'source banks for external data.')
