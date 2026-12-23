"""Convert the supplied UE sounds to a seekable 24kHz IMA-ADPCM bank."""
from cooked import *
from concurrent.futures import ThreadPoolExecutor
import subprocess as sp,wave,math
OUT=WORK/'sound'
OUT.mkdir(exist_ok=True)
def binka(p):
 b=p.read_bytes()
 start=b.index(b'ABEU')
 data=bytearray(b[start:start+28])
 bulk=p.with_suffix('.ubulk').read_bytes()
 # Chunk descriptors are (flags, index, audio size, data size, seek time).
 if b.count(b'ABEU')==2:bulk=bulk[:struct.unpack_from('<I',b,start+44)[0]]
 d=Read(b[start+36:-4]);at=0
 while at<len(bulk):
  flags,idx,size,asize,seek=d.tup('5I')
  c=bulk[at:at+size];at+=size
  assert c.startswith(b'SEEK') and len(c)==size,(p,size,idx,len(c))
  n=struct.unpack_from('<I',c,11)[0]
  assert c[15+n*2:17+n*2]==b'\x99\x99',(p,n)
  data.extend(c[15+n*2:])
 assert at==len(bulk)
 struct.pack_into('<I',data,20,len(data))
 return data
def key(p):
 return ('SE_' if p.parent.name=='SE' and p.stem.startswith('BATTLE_TRICK_PUKEYKISS_') else '')+p.stem
def convert(p):
 name=key(p)
 movie=p.suffix=='.mp4'
 stereo=movie or p.parent.name in ['BGM','ME']
 out=OUT/(name+'.ima')
 if out.exists() and out.stat().st_size>12:return
 tmp=OUT/(name+'.binka');wav=OUT/(name+'.wav');ima=OUT/(name+'.adpcm.wav')
 if not movie:
  data=binka(p)
  tmp.write_bytes(data)
  sp.run([str(WORK/'vgmstream/vgmstream-cli.exe'),'-o',str(wav),str(tmp)],check=True,stdout=sp.DEVNULL,stderr=sp.PIPE)
  n=struct.unpack_from('<I',data,12)[0];sr=struct.unpack_from('<I',data,8)[0]
  frames=round(n*24000/sr)
  inp=wav
 else:
  inp=p; frames=0
 ch=2 if stereo else 1
 sp.run(['ffmpeg','-loglevel','error','-y','-threads','1','-i',str(inp),'-vn','-map','0:a:0','-ac',str(ch),'-ar','24000','-c:a','adpcm_ima_wav','-block_size','1024','-threads','1',str(ima)],check=True)
 b=ima.read_bytes()
 i=b.index(b'data');size=struct.unpack_from('<I',b,i+4)[0]
 assert size%1024==0 and b[20:22]==b'\x11\x00' and struct.unpack_from('<H',b,32)[0]==1024
 limit=(size//1024)*(2048//ch-7)
 if not frames:frames=limit
 assert limit+2>=frames,(name,limit,frames)
 out.write_bytes(struct.pack('<III',ch,min(frames,limit),size)+b[i+8:i+8+size])
 for f in [tmp,wav,ima]:f.unlink(missing_ok=True)
def safe(p):
 try:convert(p)
 except Exception as e:
  print(p.name,repr(e),flush=True);return False
 return True
def run():
 files=[p for p in (RAW/'Audio').rglob('*.uasset') if p.with_suffix('.ubulk').exists()]
 files+=list((RAW/'Movie').rglob('T_PRERENDER_OP_SC.mp4'))
 with ThreadPoolExecutor(max_workers=5) as pool:
  ok=list(pool.map(safe,files))
 print('sounds',sum(ok),len(files));assert all(ok)
 from bank import write
 write('sound',{key(p):(OUT/(key(p)+'.ima')) for p in files})
if __name__=='__main__':run()


