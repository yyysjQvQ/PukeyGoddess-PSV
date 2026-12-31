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
def key(rgb,*,outline=False):
 rgb=rgb.astype(np.int16)
 r,g,b=rgb[:,:,0],rgb[:,:,1],rgb[:,:,2]
 excess=g-np.maximum(r,b)
 alpha=np.clip((245-excess)*1.17,0,255).astype('uint8')
 # Only remove spill at the actual matte. Keep lower-saturation foregrounds,
 # including cool hair shadows and reflections, unchanged.
 mask=(excess>26)&(g>65)
 if outline:
  # Green-screen compression leaves dark ink with G below the original
  # spill threshold. Only touch green-dominant ink within two pixels of
  # actual backing, before the character lighting amplifies the residue.
  # Use a clipped neighbourhood, never wrap at a frame boundary.
  h,w=alpha.shape
  edge=np.pad(alpha<64,2,constant_values=False)
  across=np.logical_or.reduce([edge[:,i:i+w] for i in range(5)])
  near=np.logical_or.reduce([across[i:i+h] for i in range(5)])
  mask|=near&(g<=65)&(excess>=6)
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
def portrait_width(name):
 # Retain exactly the 36 existing close-ups, at the display width.
 # All other streams stay at their native port cadence and 768 width.
 # Keep 16:9 sampling, independent of the Vita's 960x544 viewport.
 if name.startswith(('T_FAM_STANDBY_A_TYPEA_','T_FAM_STANDBY_A_TYPEB','T_FAM_RESULT_A_')):
  return 960
 if name in ('T_FAM_STANDBY_A_TYPEC_01','T_FAM_STANDBY_A_TYPEC_03',
             'T_FAM_STANDBY_A_TYPEC_05','T_FAM_STANDBY_A_TYPEC_06','T_FAM_STANDBY_A_TYPEC_07',
             'T_FAM_CHEERS_A_TYPEA_Still','T_FAM_BOW_A','T_FAM_WIN_A_TYPEB') or name.startswith(('T_FAM_YES_A_','T_FAM_SUGGEST_A_')):
  return 960
 return 768
def video(p,*,cadence_only=False):
 actor=p.stem.startswith('T_FAM_')
 keyed=actor or p.stem.startswith('T_PLAYER_') or p.stem in ('T_PRERENDER_CRIME','T_PRERENDER_PUNISHMENT','T_EVENT_030_030')
 w=768 if cadence_only else portrait_width(p.stem)
 h=w*9//16
 outline=(actor or p.stem.startswith('T_PLAYER_')) and not cadence_only
 # Keep the older 768-wide analysis cache strictly for measuring holds.
 target=OUT.parent/('outline-v1-'+str(w)) if outline else OUT
 target.mkdir(exist_ok=True)
 previous=target/(p.stem+'.pv')
 if previous.exists():
  with previous.open('rb') as cache:head=cache.read(16)
  if len(head)==16 and struct.unpack_from('<HH',head)==(w,h) and struct.unpack_from('<I',head,12)[0]==int(keyed):return previous
 # Measure frame holds at the same scale used for the previous release.
 # Rebuild that pass on a clean checkout, then sample the original HD
 # clip at the new size. No high-resolution JPEG is built from a cache.
 holds=[]
 baseline=OUT/(p.stem+'.pv')
 if w!=768:
  baseline=video(p,cadence_only=True)
  with baseline.open('rb') as cache:
   old=cache.read(16)
   bw,bh,br,bn,bk=struct.unpack('<HHIII',old)
   assert (bw,bh,bk)==(768,432,1) and 0<bn<=4096
   holds=[f[0] for f in struct.iter_unpack('<III4H',cache.read(bn*20))]
   assert len(holds)==bn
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
   if last is not None and (holds[len(head)]==holds[len(head)-1] if holds else
                              np.count_nonzero(np.abs(last-small)>14)<(48 if keyed else 18)):
    head.append(head[-1]);continue
   last=small
   x,y,tw,th=0,0,w,h
   mask=b''
   if keyed:
    im,a=key(im,outline=outline)
    if actor and p.stem!='T_FAM_RULE_CUTIN':im=relight(im)
    cols=np.flatnonzero((a>25).any(axis=0));rows=np.flatnonzero((a>25).any(axis=1))
    if len(cols):
     x=max(0,(int(cols[0])-4)&~7);y=max(0,(int(rows[0])-4)&~1)
     tw=min(w,(int(cols[-1])+12)&~7)-x;th=min(h,(int(rows[-1])+6)&~1)-y
    else:tw=th=8
    assert 0<tw<=(608 if w==960 else 768) and 0<th<=540,(p.stem,tw,th)
    mask=lz.compress(a[y:y+th,x:x+tw].tobytes(),store_size=False)
   jpeg=io.BytesIO()
   Image.fromarray(im[y:y+th,x:x+tw]).save(jpeg,format='JPEG',quality=92 if actor else (89 if keyed else 86),subsampling=0 if actor else 2,optimize=False)
   col=jpeg.getvalue()
   head.append((len(body),len(col),len(mask),x,y,tw,th))
   body.extend(col);body.extend(mask)
  assert proc.wait()==0 and head,p
 if holds:assert len(head)==bn and round(float(fps)*1000)==br
 op=previous
 tmp=op.with_suffix('.tmp')
 with tmp.open('wb') as f:
  f.write(struct.pack('<HHIII',w,h,round(float(fps)*1000),len(head),int(keyed)))
  for v in head:f.write(struct.pack('<IIIHHHH',*v))
  f.write(body)
 tmp.replace(op)
 print(p.stem,len(head),len(set(head)),f'{len(body)/1048576:.2f}MiB',flush=True)
 return op
def run():
 files=sorted((RAW/'Movie').rglob('*.mp4'))
 with ThreadPoolExecutor(max_workers=3) as pool:converted=list(pool.map(video,files))
 write('movie',{p.stem:file for p,file in zip(files,converted)})
if __name__=='__main__':run()
