"""Convert PC pre-rendered animation into individually seekable Vita frames.
Chroma-keying is done here once. On device the player reads a JPEG and an LZ4 alpha plane.
"""
from art import *
import numpy as np
from concurrent.futures import ThreadPoolExecutor
from bank import write
from fractions import Fraction
import subprocess as sp
import lz4.block as lz
OUT=WORK/'movies-v092'
OUT.mkdir(exist_ok=True)
def key(rgb):
 rgb=rgb.astype(np.int16)
 r,g,b=rgb[:,:,0],rgb[:,:,1],rgb[:,:,2]
 excess=g-np.maximum(r,b)
 alpha=np.clip((245-excess)*1.17,0,255).astype('uint8')
 # Only remove spill at the actual matte. Keep lower-saturation foregrounds,
 # including cool hair shadows and reflections, unchanged.
 mask=(excess>26)&(g>65)
 g[mask]=np.minimum(g[mask],((r[mask]+b[mask])>>1))
 rgb[alpha==0]=[23,12,24]
 return rgb.astype('uint8'),alpha

@lru_cache(maxsize=6)
def lamp_rows(height):
 # Sample the original character light and shadow maps before compression.
 # Bake a small 1D LUT per row, retaining black ink and white highlights.
 c=np.arange(256,dtype=np.float32)[None,:,None]/255.
 tint=c.copy()
 for key_,power in [('FILTER_FAM_Light',.44),('FILTER_FAM_Shadow',.36)]:
  m=np.array(texture(key_).resize((1,height),Image.Resampling.BOX),np.float32)/255.
  tint=tint+(1-tint)*m[:,:,:3]*m[:,:,3,None]*power*np.minimum(1,c*3.1)
 tint=tint+.34*tint*(1-tint)
 return np.uint8(np.clip(tint*255+.5,0,255))
def relight(im):
 h=im.shape[0]
 lut=lamp_rows(h)
 return lut[np.arange(h)[:,None,None],im,np.arange(3)[None,None,:]]
def video(p):
 actor=p.stem.startswith('T_FAM_')
 keyed=actor or p.stem.startswith('T_PLAYER_') or p.stem in ('T_PRERENDER_CRIME','T_PRERENDER_PUNISHMENT','T_EVENT_030_030')
 previous=OUT/(p.stem+'.pv')
 if previous.exists():
  with previous.open('rb') as cache:head=cache.read(16)
  if len(head)==16 and struct.unpack_from('<I',head,12)[0]==int(keyed):return
 w=768
 h=w*9//16
 fps=Fraction(sp.check_output(['ffprobe','-v','error','-select_streams','v','-of','csv=p=0','-show_entries','stream=r_frame_rate',str(p)]).strip().decode())
 if fps>24:fps=Fraction(24)
 # The HD green backing decodes to (0,254,0) in BT.709. The unspecified
 # SD default produces (18,255,8), leaving a grey veil over the entire scene.
 matrix=':in_color_matrix=bt709:out_color_matrix=bt709' if keyed else ''
 cmd=['ffmpeg','-nostdin','-v','error','-threads','2','-filter_threads','1','-i',str(p),'-vf',f'fps={fps},scale={w}:{h}:flags=lanczos{matrix}','-an','-f','rawvideo','-pix_fmt','rgb24','-']
 body=bytearray();head=[];last=None
 with sp.Popen(cmd,stdout=sp.PIPE,bufsize=2*w*h*3) as proc:
  while True:
   data=proc.stdout.read(w*h*3)
   if not data:break
   im=np.frombuffer(data,dtype=np.uint8).reshape((h,w,3))
   # Suppress codec noise in held animation frames, while keeping blinks & mouth movement.
   small=im[::3,::3].astype(np.int16)
   if last is not None and np.count_nonzero(np.abs(last-small)>14)<(48 if keyed else 18):
    head.append(head[-1]);continue
   last=small
   x,y,tw,th=0,0,w,h
   mask=b''
   if keyed:
    im,a=key(im)
    if actor and p.stem!='T_FAM_RULE_CUTIN':im=relight(im)
    cols=np.flatnonzero((a>25).any(axis=0));rows=np.flatnonzero((a>25).any(axis=1))
    if len(cols):
     x=max(0,(int(cols[0])-4)&~7);y=max(0,(int(rows[0])-4)&~1)
     tw=min(w,(int(cols[-1])+12)&~7)-x;th=min(h,(int(rows[-1])+6)&~1)-y
    else:tw=th=8
    mask=lz.compress(a[y:y+th,x:x+tw].tobytes(),store_size=False)
   jpeg=io.BytesIO()
   Image.fromarray(im[y:y+th,x:x+tw]).save(jpeg,format='JPEG',quality=92 if actor else (89 if keyed else 86),subsampling=0 if actor else 2,optimize=False)
   col=jpeg.getvalue()
   head.append((len(body),len(col),len(mask),x,y,tw,th))
   body.extend(col);body.extend(mask)
  assert proc.wait()==0 and head,p
 op=OUT/(p.stem+'.pv')
 tmp=op.with_suffix('.tmp')
 with tmp.open('wb') as f:
  f.write(struct.pack('<HHIII',w,h,round(float(fps)*1000),len(head),int(keyed)))
  for v in head:f.write(struct.pack('<IIIHHHH',*v))
  f.write(body)
 tmp.replace(op)
 print(p.stem,len(head),len(set(head)),f'{len(body)/1048576:.2f}MiB',flush=True)
def run():
 files=sorted((RAW/'Movie').rglob('*.mp4'))
 with ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(video,files))
 write('movie',{p.stem:OUT/(p.stem+'.pv') for p in files})
if __name__=='__main__':run()
