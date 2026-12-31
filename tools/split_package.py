"""Create the VPK + Data edition. Run vita.py split first. Never edit the original VPK."""
from pathlib import Path
import tempfile,zipfile,shutil,hashlib,os
from check_split import (ROOT,NAME,BUNDLE,SMALL,PREFIX,SUMS,GUIDE,VERSION,manifest,
                         verify,require,digest)

def instructions():
 return f"""酒鬼女神的酒诡   PS Vita   {VERSION}   VPK + Data 分离版

安装

1. 在电脑上解压整个 ZIP。将 data 中的 PukeyGoddess 文件夹复制到 PSV 的 ux0:/data/ 下。
2. 确认 {('ux0:/'+PREFIX)} 下直接放有 11 个 .bin 文件，例如 movie.bin 和 sound.bin。
   正确位置    {('ux0:/'+PREFIX)}movie.bin
   请勿多套一层 data 或 PukeyGoddess 文件夹。
3. 将 {SMALL} 复制到 ux0:/download/，用 VitaShell 安装这个小 VPK。
4. 安装完成后从气泡启动游戏。若提示资源缺失，请按 × 退出，核对屏幕上显示的文件路径和文件名。

请保留 {('ux0:/'+PREFIX)} 下的全部资源。它们是游戏运行时必需的文件。
无需将 ZIP 复制到掌机。解压后的资源约 606 MiB，另需预留安装、存档和系统使用的空间。
分离版可省去在掌机上同时存放大 VPK 和解包数据的步骤。两版的游戏资源和画质相同。

已有存档

完整 VPK 和分离版二选一。两版均为 PGST00001，VitaShell 显示 01.28，共用一个气泡和存档。
切换前请从游戏内正常退出，并将整个 ux0:/data/PGST00001/ 目录备份到电脑。
本版更新了动画资源 movie.bin。仅安装小 VPK 会提示资源版本不匹配。
从 0.9.37 分离版更新时，11 个资源文件保持不变，直接安装本版小 VPK 即可。
已使用 0.9.32 至 0.9.36 分离版、其余文件完整的玩家，可以只替换 ux0:/data/PukeyGoddess/movie.bin，然后安装本版小 VPK。
不确定旧版本或资源完整性时，请按上面的步骤复制全部 11 个文件。
首次安装或从完整版切换时，先复制资源，再安装小 VPK。请单独复制 PukeyGoddess 文件夹，保留原有 data 目录。
如果安装器提示同版本，请核对要安装的版本和上述备份。无需先删除存档或卸载游戏。
已在使用完整 VPK 的玩家可以继续使用原包。覆盖安装分离版不保证能自动回收原安装占用的空间。

核对文件

{SUMS} 列出小 VPK 和 11 个资源文件的 SHA-256。它和这份说明都无需复制到掌机。
启动时会检查资源文件的大小和首尾片段。若复制中断或读盘异常，请保留存档，检查资源后重试。

Quick start

Extract this ZIP on a computer. Copy data/PukeyGoddess to ux0:/data/ so that the eleven
.bin files are directly inside ux0:/data/PukeyGoddess/. Install the small VPK in VitaShell.
Keep the external data folder. Back up ux0:/data/PGST00001/ before switching editions.
Use one edition at a time. Both editions share the same application ID and saves.
"""

def add(z,n,stream):
 e=zipfile.ZipInfo(n,(2026,12,20,0,0,0))
 e.create_system=0;e.external_attr=32
 e.compress_type=zipfile.ZIP_STORED if n in [SMALL,PREFIX+'movie.bin']else zipfile.ZIP_DEFLATED
 with z.open(e,'w')as dst:shutil.copyfileobj(stream,dst,1024*1024)

def equal_tree(a,b):
 names=lambda base:{f.relative_to(base)for f in base.rglob('*')if f.is_file()}
 files=names(b)
 return a.resolve()==a and not any(p.is_symlink()or p.resolve()!=p for p in a.rglob('*'))and names(a)==files and all(digest(a/n)==digest(b/n)for n in files)

def make():
 dist=ROOT/'dist';full=dist/(NAME+'.vpk');archive=dist/(BUNDLE+'.zip')
 target=dist/BUNDLE
 require(full.is_file()and full.with_suffix('.sha256').read_text('ascii').strip()==digest(full)+'  '+full.name,'Build the matching full VPK first')
 stage=ROOT/'build/split/app'
 elf=(stage.parent/'port.elf').read_bytes()
 for key in [b'ux0:data/PukeyGoddess/',b'ux0:data/PGST00001/',VERSION.encode(),b'External data ready:']:
  require(key in elf,'Split executable is missing a required path or version')
 for key in [b'app0:assets/',b'PGST90001',b'PGST90002',b'QA preview complete',b'Autosave ARM PASS']:
  require(key not in elf,'Unexpected asset path or test build')
 m=manifest()
 with tempfile.TemporaryDirectory(dir=dist,prefix='.split-')as scratch:
  tmp=Path(scratch);folder=tmp/BUNDLE
  (folder/PREFIX).mkdir(parents=True)
  small=folder/SMALL
  with zipfile.ZipFile(full)as old,zipfile.ZipFile(small,'w',allowZip64=False)as v:
   require(old.read('sce_sys/param.sfo')==(stage/'sce_sys/param.sfo').read_bytes(),'SFO must match original')
   for name in sorted(old.namelist()):
    if name.startswith('assets/'):continue
    with ((stage/name).open('rb')if name=='eboot.bin'else old.open(name))as stream:add(v,name,stream)
  sums={SMALL:digest(small)}
  for n,item in m.items():
   out=folder/PREFIX/n
   shutil.copyfile(ROOT/'assets'/n,out)
   sums[PREFIX+n]=item['sha256']
  (folder/GUIDE).write_bytes(instructions().replace('\n','\r\n').encode('utf-8-sig'))
  (folder/SUMS).write_bytes(''.join(h+'  '+n+'\n' for n,h in sorted(sums.items())).encode('ascii'))
  zpath=tmp/archive.name
  with zipfile.ZipFile(zpath,'w',allowZip64=False)as z:
   for n in [SMALL,GUIDE,SUMS]+[PREFIX+n for n in sorted(m)]:
    with (folder/n).open('rb')as f:add(z,n,f)
  verify(full,zpath,folder)
  checksum=digest(zpath)
  report=archive.with_suffix('.sha256')
  text=checksum+'  '+archive.name+'\n'
  require(not any(p.is_symlink()or p.resolve()!=p for p in [archive,report,target]),'Output cannot be a link')
  if target.exists():require(equal_tree(target,folder),'Existing unpacked folder differs. Keep a backup before rebuilding.')
  if archive.exists():require(digest(archive)==checksum,'Existing ZIP differs. Use a new version or preserve the previous package.')
  if report.exists():require(report.read_text('ascii')==text,'Existing digest differs')
  if not target.exists():folder.rename(target)
  if not archive.exists():zpath.rename(archive)
  if not report.exists():
   with report.open('x',encoding='ascii',newline='\n')as f:f.write(text)
 print('Small VPK',SMALL,(target/SMALL).stat().st_size,'bytes',sums[SMALL])
 print('Bundle',archive.name,archive.stat().st_size,'bytes',checksum)
if __name__=='__main__':make()
