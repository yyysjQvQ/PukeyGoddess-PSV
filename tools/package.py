"""Produce a safe PS Vita VPK with an indexed LiveArea, then verify every byte."""
from pathlib import Path
import struct,hashlib,zipfile,io,sys,shutil,os,datetime
from bank import tag
from ue import ROOT,GAME,GAMEID
sys.path.insert(0,str(ROOT/'work/pylib'))
os.chdir(ROOT)
build=ROOT/'build'
def bankentry(kind,key):
 with (ROOT/f'assets/{kind}.bin').open('rb') as f:
  magic,n=struct.unpack('<4sI',f.read(8))
  assert magic==b'PGV1'
  entries={a:(b,c)for a,b,c in(struct.unpack('<III',f.read(12))for _ in range(n))}
  pos,size=entries[tag(key)]
  f.seek(pos);b=f.read(size)
  assert len(b)==size
  return b
def image(key):
 from PIL import Image
 import lz4.block as lz
 b=bankentry('art',key);w,h=struct.unpack_from('<HH',b)
 return Image.frombytes('RGBA',(w,h),lz.decompress(b[8:],w*h*4))
def title():
 from PIL import Image
 b=bankentry('movie','T_PRERENDER_TITLE')
 w,h,rate,n,keyed=struct.unpack_from('<HHIII',b)
 offset,cb=struct.unpack_from('<II',b,16+20*(n//2))
 offset+=16+20*n
 return Image.open(io.BytesIO(b[offset:offset+cb])).convert('RGB')
def icon():
 from PIL import Image
 import pefile
 pe=pefile.PE(str(GAME/(GAMEID+'.exe')),fast_load=True)
 pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE']])
 for group in pe.DIRECTORY_ENTRY_RESOURCE.entries:
  if group.id!=3:continue
  for item in group.directory.entries:
   d=item.directory.entries[0].data.struct
   b=pe.get_data(d.OffsetToData,d.Size)
   if len(b)>=40 and b[:4]==b'(\0\0\0' and struct.unpack_from('<I',b,4)[0]==128:
    pe.close()
    return Image.frombytes('RGBA',(128,128),b[40:40+65536],'raw','BGRA',0,-1).convert('RGB')
 raise ValueError('Missing application icon')
def indexed(im,path,wh):
 from PIL import Image
 im=im.resize(wh,Image.Resampling.LANCZOS)
 im.quantize(colors=256,dither=Image.Dither.FLOYDSTEINBERG).save(path,'PNG',optimize=True)
 with Image.open(path) as check:assert check.size==wh and check.mode=='P'
def livearea(mode):
 sysdir=build/mode/'app/sce_sys'
 live=sysdir/'livearea/contents';live.mkdir(exist_ok=True,parents=True)
 template=ROOT/'packaging'/'sce_sys'
 if (template/'icon0.png').is_file():
  for item in ('icon0.png','livearea/contents/bg.png','livearea/contents/startup.png','livearea/contents/template.xml'):
   shutil.copyfile(template/item,sysdir/item)
  if mode=='meter':
   from meter_icon import decorate
   decorate(sysdir)
  return
 from PIL import Image
 indexed(icon(),sysdir/'icon0.png',(128,128))
 indexed(title(),live/'bg.png',(840,500))
 startup=Image.new('RGBA',(280,158))
 mark=image('logo')
 mark.thumbnail((275,147),Image.Resampling.LANCZOS)
 startup.alpha_composite(mark,((280-mark.width)//2,(158-mark.height)//2))
 indexed(startup,live/'startup.png',(280,158))
 (live/'template.xml').write_bytes(b'''<?xml version="1.0" encoding="utf-8"?>
<livearea style="a1" format-ver="01.00" content-rev="1">
 <livearea-background><image>bg.png</image></livearea-background>
 <gate><startup-image>startup.png</startup-image></gate>
</livearea>
''')
def verify(path,mode="release"):
 expected={'eboot.bin','sce_sys/param.sfo','sce_sys/icon0.png','sce_sys/livearea/contents/template.xml','sce_sys/livearea/contents/startup.png','sce_sys/livearea/contents/bg.png'}
 expected.update('assets/'+a+'.bin'for a in ['art','strings','sound','world','movie','materials','nav','fonts','credits','credits2','speech'])
 expected.update('notices/'+p.name for p in (ROOT/'docs/licenses').glob('*.txt'))
 with zipfile.ZipFile(path) as z:
  names=z.namelist()
  assert z.testzip() is None
  assert len(set(names))==len(names)
  assert set(names)==expected,sorted(set(names)^expected)
  assert all(not n.startswith('/') and '\\' not in n and '..' not in Path(n).parts for n in names)
  sfo=z.read('sce_sys/param.sfo')
  app_id,title=(b'PGST90001\0','酒鬼女神 性能检查') if mode=='meter' else (b'PGST00001\0','酒鬼女神的酒诡')
  assert sfo.startswith(b'\0PSF') and app_id in sfo and title.encode() in sfo and b'01.17\0' in sfo
  if mode=='meter':
   exe=z.read('eboot.bin')
   assert b'PGST00001' not in sfo and b'PGST00001' not in exe
   assert z.read('sce_sys/icon0.png')!=(ROOT/'packaging/sce_sys/icon0.png').read_bytes()
  app=build/mode/'app'
  for name in expected:
   source=ROOT/'docs/licenses'/Path(name).name if name.startswith('notices/') else (ROOT/name) if name.startswith('assets/') else app/name
   with source.open('rb') as a,z.open(name,'r') as b:
    while True:
     x=a.read(1048576);y=b.read(1048576)
     assert x==y,name
     if not x:break
  with z.open('eboot.bin') as exe:assert exe.read(4)==b'SCE\0'
  print("Verified",len(names),"members /",sum(x.file_size for x in z.infolist()),"unpacked bytes")
def package(mode='release'):
 app=build/mode/'app'
 livearea(mode)
 dest=ROOT/'dist';dest.mkdir(exist_ok=True)
 out=dest/('PukeyGoddess-PSV-0.9.27.vpk' if mode=='release' else 'test-'+mode+'.vpk')
 if mode=='meter':
  dest=ROOT/'diagnostic';dest.mkdir(exist_ok=True)
  out=dest/'PGST-FPS-Test-0.9.27.vpk'
 temp=build/(out.name+'.tmp')
 with zipfile.ZipFile(temp,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=5,allowZip64=False) as z:
  files=[(f,f.relative_to(app).as_posix())for f in app.rglob('*')if f.is_file()and (f.name=='eboot.bin'or 'sce_sys' in f.parts)]
  files+=[(f,'assets/'+f.name) for f in Path("assets").glob("*.bin")]

  files+=[(f,'notices/'+f.name)for f in Path("docs/licenses").glob('*.txt')]
  for file,name in sorted(files,key=lambda pair:pair[1]):
   entry=zipfile.ZipInfo(name,(2026,12,20,0,0,0))
   entry.compress_type=zipfile.ZIP_STORED if name=='assets/movie.bin' else zipfile.ZIP_DEFLATED
   entry.create_system=0;entry.external_attr=32
   with file.open('rb')as a,z.open(entry,'w')as b:shutil.copyfileobj(a,b,1048576)
 verify(temp,mode)
 temp.replace(out)
 with out.open("rb")as f:digest=hashlib.file_digest(f,"sha256").hexdigest()
 (out.with_suffix(".sha256")).write_text(f'{digest}  {out.name}\n',encoding='ascii')
 print('Package',out.name,out.stat().st_size,"bytes\nSHA256",digest)
if __name__=='__main__':package(*sys.argv[1:])
