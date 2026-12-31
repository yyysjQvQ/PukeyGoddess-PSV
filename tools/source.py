"""Assemble the small rebuild kit. No converted game banks, saves or host programs."""
from pathlib import Path
import zipfile,json,os,sys,hashlib
from restore import BANKS,ROOT,digest
from captures import SHOTS
VERSION='0.9.38'
def manifest():
 m={}
 for key in BANKS:
  f=ROOT/'assets'/(key+'.bin')
  m[f.name]={'bytes':f.stat().st_size,'sha256':digest(f)}
 (ROOT/'packaging/assets.json').write_text(json.dumps(m,indent=2,sort_keys=True)+'\n',encoding='utf8')
 return m
def source():
 out=ROOT/'dist'/('PukeyGoddess-PSV-'+VERSION+'-source.zip')
 out.parent.mkdir(exist_ok=True)
 files=[ROOT/'README.md',ROOT/'work/stb_image.h',ROOT/'dist/安装和操作说明.txt',ROOT/'dist/PSV快速上手.html',ROOT/'dist/画面与素材核对.html',ROOT/'diagnostic/性能检查说明.txt',ROOT/'diagnostic/真机帧率查看.html',ROOT/'diagnostic/存档自检.html',ROOT/'diagnostic/模拟器限额对照-0.9.28.txt',ROOT/'diagnostic/模拟器限额对照-0.9.30.txt']
 files.extend([ROOT/'docs/screens/detail-smile.png',ROOT/'docs/screens/v0927/detail-smile.png'])
 files.extend(ROOT/'docs/screens'/(name+'.png') for name in SHOTS)
 files.append(ROOT/'diagnostic'/'模拟器限额对照-0.9.31.txt')
 files.append(ROOT/'diagnostic'/'自动存档检测说明.txt')
 files.append(ROOT/'docs/qa/0.9.36/disclaimer.png')
 files.append(ROOT/'docs/qa/0.9.36/战斗帧率对照.html')
 files.extend(ROOT/'docs/qa/0.9.32'/(name+'.png') for name in (
   'arm-quit-access','arm-quit-full','probe-first','probe-stale'))
 files.extend(ROOT/'docs/qa/0.9.31'/(name+'.png') for name in (
   'save-failed-quit','save-full','arm-quit-access','arm-quit-full',
   'frame-150-prev','frame-150-arm','frame-150-control','frame-150-host'))
 files.extend(ROOT/'docs/qa/0.9.28'/('blink-'+s+'.png') for s in ('open','closed','back'))
 files.extend(ROOT/'docs/screens/v0928'/(name+'.png') for name in ('ref-judge3','ref-soul','ref-trick-book','ref-trick-detail'))
 files.extend(ROOT/'docs/screens/v091'/(name+'.png') for name in ('bottles','hand','locations'))
 for folder,extensions in {
   'src':{'.cpp','.hpp','.inc'},'tests':{'.cpp','.hpp'},
   'tools':{'.py','.ps1'},'packaging':{'.txt','.xml','.png','.json'},
   'docs':{'.md','.txt','.csv'}
 }.items():
  files.extend(x for x in (ROOT/folder).rglob('*') if x.is_file() and x.suffix in extensions)
 assert len(files)==len(set(files))
 tmp=out.with_suffix('.tmp')
 with zipfile.ZipFile(tmp,'w',compression=zipfile.ZIP_DEFLATED) as z:
  for f in sorted(files):
   if f.is_symlink() or not f.resolve().is_relative_to(ROOT):raise ValueError(f)
   path=f.relative_to(ROOT).as_posix()
   entry=zipfile.ZipInfo(path,(2026,12,20,0,0,0))
   entry.create_system=0;entry.external_attr=32
   z.writestr(entry,f.read_bytes(),zipfile.ZIP_DEFLATED,compresslevel=9)
 with zipfile.ZipFile(tmp) as z:
  assert z.testzip() is None
  assert len(z.infolist())==len(files)
  for f in files:
   assert z.read(f.relative_to(ROOT).as_posix())==f.read_bytes()
 os.replace(tmp,out)
 print('Source',out.name,len(files),'members',out.stat().st_size,'bytes',digest(out))
if __name__=='__main__':
 manifest()
 if '--manifest' not in sys.argv:source()
