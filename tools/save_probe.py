"""Build the standalone PGST90002 storage diagnostic with VitaSDK and Pillow."""
from pathlib import Path
import hashlib, os, re, sys, zipfile
from vita import root, run
sys.path.insert(0,str(root/'work/pylib'))
from PIL import Image,ImageDraw,ImageFont
R=Path('tests/save_probe.cpp')
APPID='PGST90002'
VERSION=re.search(r'appVersion\[\]="([0-9.]+)"',Path('src/base.hpp').read_text('utf8'))[1]
def font(size,weight=550):
 path=Path(os.environ.get('PGST_CJK_FONT','C:/Windows/Fonts/NotoSansSC-VF.ttf'))
 if not path.is_file():raise SystemExit('Set PGST_CJK_FONT to NotoSansSC-VF.ttf')
 f=ImageFont.truetype(str(path),size)
 f.set_variation_by_axes([weight])
 return f

def labels(folder):
 # Only UI raster masks for the diagnostic. No typeface file is packaged.
 raw=bytearray();descriptors=[]
 source=R.read_text('utf8')
 for size,weight in [(18,500),(22,540),(30,670)]:
  f=font(size,weight)
  for ch in sorted(set(source)|set(map(chr,range(32,127)))):
   if ord(ch)<32:continue
   mask,(x,y)=f.getmask2(ch,mode='L',anchor='ls')
   w,h=mask.size
   assert max(w,h,abs(x),abs(y))<100
   fields=[(size<<21)|ord(ch),len(raw),x,y,w,h,round(f.getlength(ch))]
   descriptors.append('{'+','.join(map(str,fields))+'}')
   raw.extend(bytes(mask))
 with (folder/'probe_text.inc').open('w',encoding='ascii') as fp:
  fp.write('struct Letter{unsigned key,off;int left,top,width,height,advance;};\n')
  fp.write('static const Letter letters[]={\n'+',\n'.join(descriptors)+'};\n')
  fp.write('static const unsigned char glyphMask[]={\n')
  for i in range(0,len(raw),128):
   fp.write(','.join(map(str,raw[i:i+128]))+',\n')
  fp.write('};\n')
 print('Probe UI masks',len(raw),'bytes')

def live(sysdir):
 d=sysdir/'livearea/contents';d.mkdir(parents=True,exist_ok=True)
 navy='#0b1523';aqua='#56e5c1';light='#f0f7fc';dim='#b1c7d9'
 def panel(size,fn,draw):
  im=Image.new('RGB',size,navy)
  draw(ImageDraw.Draw(im))
  im.quantize(colors=192,dither=Image.Dither.NONE).save(fn,'PNG',optimize=True)
  with Image.open(fn) as p:assert p.mode=='P' and p.size==size
 def mark(p,x,y):
  p.rounded_rectangle((x,y,x+72,y+81),radius=10,fill=aqua)
  p.rounded_rectangle((x+12,y+40,x+60,y+70),radius=5,fill=navy)
  for i in range(4):p.rounded_rectangle((x+13+i*13,y+9,x+19+i*13,y+29),radius=2,fill=navy)
  p.line([(x+25,y+55),(x+34,y+62),(x+49,y+48)],fill=aqua,width=5)
 def title(p):
  mark(p,104,22)
  p.text((140,126),'存档检测',font=font(23,620),anchor='mm',fill=light)
 def background(p):
  p.rounded_rectangle((36,41,803,458),radius=29,fill='#16273a')
  mark(p,78,94)
  p.text((80,215),'自动存档检测',font=font(39,670),anchor='lm',fill=light)
  p.text((80,279),'检测连续保存和唤醒后的文件访问',font=font(22),anchor='lm',fill=dim)
  p.text((80,320),'使用独立目录，不读取游戏存档',font=font(22),anchor='lm',fill=dim)
  p.text((80,409),'PGST90002     /     '+VERSION,font=font(18,580),anchor='lm',fill=aqua)
 panel((128,128),sysdir/'icon0.png',lambda p:mark(p,28,23))
 panel((280,158),d/'startup.png',title)
 panel((840,500),d/'bg.png',background)
 (d/'template.xml').write_bytes(Path('packaging/sce_sys/livearea/contents/template.xml').read_bytes())

def build(qa=False):
 folder=Path('build')/('save-probe-qa' if qa else 'save-probe')
 stage=folder/'app';sysdir=stage/'sce_sys';sysdir.mkdir(parents=True,exist_ok=True)
 labels(folder)
 cxx='arm-vita-eabi-g++.exe'
 flags=['-Os','-g0','-std=c++17','-fno-exceptions','-fno-rtti','-ffunction-sections',
        '-fdata-sections','-mfpu=neon','-mfloat-abi=hard','-march=armv7-a','-mtune=cortex-a9',
        '-Wall','-Wextra','-Wno-psabi','-Wno-unused-parameter','-Isrc','-I'+str(folder),'-DPGST_SAVE_PROBE=1']
 if qa:flags+=['-DPGST_PROBE_QA=1']
 elf=folder/'check.elf';velf=folder/'check.velf'
 objects=[]
 for source in [Path('src/base.cpp'),Path('src/store.cpp'),R]:
  obj=folder/(source.stem+'.o')
  run(cxx,*flags,'-c',source,'-o',obj);objects.append(obj)
 run(cxx,*objects,'-Wl,-q,--gc-sections','-Wl,--start-group','-lSceDisplay_stub','-lSceCtrl_stub',
     '-lSceAppMgr_stub','-lSceLibKernel_stub','-lm','-Wl,--end-group','-o',elf)
 run('arm-vita-eabi-size.exe',elf)
 run('vita-elf-create.exe','-s',elf,velf)
 run('vita-make-fself.exe','-s',velf,stage/'eboot.bin')
 sfo=sysdir/'param.sfo';cn='自动存档检测'.encode('utf8');hold='Z'*len(cn)
 run('vita-mksfoex.exe','-s','TITLE_ID='+APPID,'-s','APP_VER=01.00','-s','TITLE_11='+hold,'-s','STITLE_11='+hold,'PGST SAVE TEST',sfo)
 blob=sfo.read_bytes();assert blob.count(hold.encode())==2
 sfo.write_bytes(blob.replace(hold.encode(),cn))
 live(sysdir)
 binary=elf.read_bytes()
 assert b'ux0:data/PGST90002/' in binary and VERSION.encode() in binary
 assert (b'QA preview complete' in binary)==qa
 expected=['eboot.bin','sce_sys/param.sfo','sce_sys/icon0.png']
 expected+=['sce_sys/livearea/contents/'+k for k in ['template.xml','bg.png','startup.png']]
 assert sorted(x.relative_to(stage).as_posix() for x in stage.rglob('*') if x.is_file())==sorted(expected)
 assert all(k not in binary for k in [b'PGST00001',b'PGST90001',b'app0:assets/'])
 out=folder/'test-only.vpk' if qa else Path('diagnostic')/('PGST-Save-Test-'+VERSION+'.vpk')
 out.parent.mkdir(exist_ok=True)
 tmp=folder/'test.tmp'
 with zipfile.ZipFile(tmp,'w') as archive:
  for name in sorted(expected):
   data=(stage/name).read_bytes()
   assert b'PGST00001' not in data and b'PGST90001' not in data
   entry=zipfile.ZipInfo(name,(2026,12,29,0,0,0));entry.create_system=0;entry.external_attr=32
   archive.writestr(entry,data,zipfile.ZIP_DEFLATED,compresslevel=9)
 with zipfile.ZipFile(tmp) as z:
  assert z.testzip() is None and z.namelist()==sorted(expected)
  assert z.read('eboot.bin')[:4]==b'SCE\0' and APPID.encode() in z.read('sce_sys/param.sfo')
  for f in expected:assert z.read(f)==(stage/f).read_bytes()
 os.replace(tmp,out)
 digest=hashlib.sha256(out.read_bytes()).hexdigest()
 out.with_suffix('.sha256').write_text(digest+'  '+out.name+'\n',encoding='ascii')
 print('Verified',len(expected),'members;',APPID,'only.')
 print(out,out.stat().st_size,'bytes',digest)
if __name__=='__main__':build('--qa' in sys.argv)
