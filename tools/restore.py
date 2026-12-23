"""Restore only the asset banks for this source version from the matching local VPK."""
from pathlib import Path
import argparse,hashlib,json,shutil,tempfile,zipfile,os
ROOT=Path(__file__).resolve().parents[1]
BANKS='art credits credits2 fonts materials movie nav sound speech strings world'.split()

def digest(path):
 with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def valid(file,item):
 return (file.is_file() and not file.is_symlink() and file.stat().st_size==item['bytes']
         and digest(file)==item['sha256'])
def restore(package):
 manifest=json.loads((ROOT/'packaging/assets.json').read_text('utf-8-sig'))
 assets=ROOT/'assets'
 if assets.is_symlink() or assets.resolve()!=assets:raise ValueError('Refusing to follow an asset directory link')
 assets.mkdir(exist_ok=True)
 expected={name+'.bin'for name in BANKS}
 if set(manifest)!=expected:raise ValueError('Unknown asset manifest')
 with zipfile.ZipFile(package) as vpk,tempfile.TemporaryDirectory(dir=assets,prefix='restore-') as tmp:
  queue=[]
  for name in sorted(expected):
   item=manifest[name]
   member='assets/'+name
   if vpk.namelist().count(member)!=1:raise ValueError('Missing or duplicated bank '+name)
   record=vpk.getinfo(member)
   if record.file_size!=item['bytes']:raise ValueError('Wrong VPK version for '+name)
   out=assets/name
   if out.exists() or out.is_symlink():
    if not valid(out,item):raise FileExistsError('Refusing to replace modified bank '+str(out))
    print('Already verified',name);continue
   stage=Path(tmp)/name
   with vpk.open(record) as src,stage.open('xb') as dest:shutil.copyfileobj(src,dest,1024*1024)
   if not valid(stage,item):raise ValueError('SHA-256 mismatch for '+name)
   queue.append((stage,out))
  # All files passed CRC and digest checks. The destination directory is on
  # the same volume. Never replace a file that appeared during validation.
  for stage,out in queue:
   if os.name=='nt':stage.rename(out)
   else:os.link(stage,out)
   print('Restored',out.name)
 print('Verified',len(expected),'banks,',sum(x['bytes'] for x in manifest.values()),'bytes.')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('vpk',type=Path)
 restore(p.parse_args().vpk.resolve(strict=True))
