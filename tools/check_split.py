"""Verify the full VPK, small VPK and extracted data against the same manifest."""
from pathlib import Path
import argparse,hashlib,io,json,re,zipfile
from restore import ROOT,BANKS,digest

VERSION=re.search(r'appVersion\[\]="([0-9.]+)"',(ROOT/'src/base.hpp').read_text('utf8'))[1]
NAME='PukeyGoddess-PSV-'+VERSION
BUNDLE=NAME+'-VPK+Data'
SMALL=NAME+'-Data.vpk'
PREFIX='data/PukeyGoddess/'
GUIDE='安装说明.txt'
SUMS='SHA256SUMS.txt'
SYS={'eboot.bin','sce_sys/param.sfo','sce_sys/icon0.png','sce_sys/livearea/contents/template.xml',
     'sce_sys/livearea/contents/startup.png','sce_sys/livearea/contents/bg.png'}
def require(condition,message):
 if not condition:raise ValueError(message)
def manifest():
 m=json.loads((ROOT/'packaging/assets.json').read_text('utf-8-sig'))
 require(set(m)=={k+'.bin'for k in BANKS},'Incorrect asset list')
 return m
def check_files(folder,m):
 for n,x in m.items():
  p=folder/n
  require(p.is_file()and not p.is_symlink()and p.stat().st_size==x['bytes']and digest(p)==x['sha256'],'Wrong or absent bank '+str(p))
 print('Data verified',len(m),'banks',sum(x['bytes']for x in m.values()),'bytes')
def names(z,expected):
 a=z.namelist()
 require(len(a)==len(expected)and set(a)==expected,'Unexpected/missing or duplicate members '+str(set(a)^expected))
def verify(full,archive,folder):
 m=manifest()
 fixed=SYS|{'notices/'+p.name for p in (ROOT/'docs/licenses').glob('*.txt')}
 require(archive.is_file(),'Missing VPK + Data ZIP: '+str(archive))
 with zipfile.ZipFile(full)as old,zipfile.ZipFile(archive)as out:
  names(old,fixed|{'assets/'+n for n in m})
  names(out,{SMALL,GUIDE,SUMS}|{PREFIX+n for n in m})
  for name in [SMALL,GUIDE,SUMS]:
   require(out.read(name)==(folder/name).read_bytes(),'Staging mismatch '+name)
  raw=out.read(SMALL)
  require(0<len(raw)<10*1024*1024,'Not a small VPK')
  with zipfile.ZipFile(io.BytesIO(raw))as v:
   names(v,fixed)
   for n in fixed-{'eboot.bin'}:require(old.read(n)==v.read(n),'Changed application metadata or notices '+n)
   a,b=old.read('eboot.bin'),v.read('eboot.bin')
   require(a[:4]==b[:4]==b'SCE\0' and a!=b,'Executable was not rebuilt for external data')
   require(b'PGST00001\0'in v.read('sce_sys/param.sfo'),'Wrong game ID')
  hashes={SMALL:hashlib.sha256(raw).hexdigest()}
  for n,item in m.items():
   for z,p in ((old,'assets/'+n),(out,PREFIX+n)):
    require(z.getinfo(p).file_size==item['bytes'],'Size mismatch '+p)
    with z.open(p)as f:require(hashlib.file_digest(f,'sha256').hexdigest()==item['sha256'],'Corrupt asset '+p)
   hashes[PREFIX+n]=item['sha256']
  require(out.read(SUMS).decode('ascii').splitlines()==[h+'  '+n for n,h in sorted(hashes.items())],'Incorrect checksums')
  guide=out.read(GUIDE).decode('utf-8-sig')
  require('从 '+VERSION+' 分离版更新时' not in guide,'Unexpected same-version upgrade note')
  require('ux0:/data/PukeyGoddess/movie.bin' in guide and '仅安装小 VPK 会提示资源版本不匹配' in guide,'Missing movie update instructions')
  for key in [SMALL,'ux0:/'+PREFIX,'ux0:/data/PGST00001/',VERSION]:require(key in guide,'Missing instruction '+key)
 check_files(folder/PREFIX,m)
 print('PASS game identity, notices, LiveArea and all '+str(len(fixed))+' small VPK entries.')
 print('PASS full VPK, split ZIP and loose data match the source manifest.')
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--data-dir',type=Path,help='Only check an installed data/PukeyGoddess directory (read-only).')
 a=p.parse_args()
 if a.data_dir:check_files(a.data_dir,manifest());return
 d=ROOT/'dist'
 full=d/(NAME+'.vpk');archive=d/(BUNDLE+'.zip')
 verify(full,archive,d/BUNDLE)
 for path in [full,archive]:
  require(path.with_suffix('.sha256').read_text('ascii').strip()==digest(path)+'  '+path.name,'Wrong SHA-256 '+path.name)
 print('PASS published SHA-256 files')
if __name__=='__main__':main()
