"""Local comparison with the player's recording. Never package personal captures.
Run after the separate --pairs capture. No pixels or audio from either recording
are fed to the game. Timings are source video frames divided by 30.
"""
from pathlib import Path
import argparse,subprocess as sp,sys,os,json,tempfile,hashlib
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
import numpy as np
from PIL import Image,ImageDraw,ImageFont
# The chapter marks only change the header. No frame or audio is cut.
S=[(540,1203,'第一回合'),(1743,331,'再次更改'),(2074,329,'连续查验'),(2403,495,'第二次计分'),(2898,672,'第三回合')]
assert all(a+b==c for (a,b,_),(c,_,_) in zip(S,S[1:]))
COUNT=sum(n for _,n,_ in S)
OUT=ROOT/'work/compare'
RAW=ROOT/'work/emulator/portable/fs/ux0/data/PGST00001/comparison'
FPS=30
FONTS=Path(os.environ.get('WINDIR','C:/Windows'))/'Fonts'
def info(path):
 return json.loads(sp.check_output(['ffprobe','-v','error','-show_streams','-of','json',str(path)]))['streams']
def proc(argv,**kw):
 return sp.Popen(['ffmpeg','-nostdin','-v','error','-threads','3','-filter_threads','2',*map(str,argv)],**kw)
def left(movie,src,n):
 # Seeking in the 60 Hz recording and selecting even frames gives a real
 # captured instant. Do not mix the two sides of a hard camera cut.
 cmd=['-ss','%.8f'%(src/FPS),'-i',movie,'-an','-vf',r'crop=2560:1440:0:80,select=not(mod(n\,2)),scale=960:540:flags=lanczos','-fps_mode','passthrough','-frames:v',n,'-f','rawvideo','-pix_fmt','rgb24','-']
 with proc(cmd,stdout=sp.PIPE) as p:
  for i in range(n):
   b=p.stdout.read(960*540*3)
   if len(b)!=960*540*3:raise RuntimeError('Missing reference frame %d'%(i+src))
   yield Image.frombytes('RGB',(960,540),b)
  if p.wait():raise RuntimeError('PC decoding')
def right(folder,i):
 with Image.open(folder/('shot%04d.ppm'%i)) as im:
  if im.mode!='RGB' or im.size!=(960,544):raise ValueError((i,im.mode,im.size))
  return im.crop((0,2,960,542))
def soundtrack(folder,dest):
 x=np.fromfile(folder/'audio.pcm',dtype='<i2').reshape(-1,2)
 assert x.shape==(1600*COUNT,2) and np.max(np.abs(x.astype('i')))>=1000
 fade=np.linspace(0,1,2400).reshape(-1,1)
 x[:2400]=(x[:2400]*fade).round()
 x[-2400:]=(x[-2400:]*fade[::-1]).round()
 x.tofile(dest)
def banner(chapter,current,host):
 band=Image.new('RGB',(1920,76),(26,16,24))
 d=ImageDraw.Draw(band)
 semibold=ImageFont.truetype(str(FONTS/'msyhbd.ttc'),30)
 regular=ImageFont.truetype(str(FONTS/'msyh.ttc'),25)
 def text(x,s,f,c):d.text((x,36),s,font=f,anchor='lm',fill=c)
 rose='#ffb3cb'; ivory='#fff4ef'; mint='#a2e3d6'
 assert 570+regular.getlength(chapter)<775
 d.rectangle((24,20,30,54),fill=rose)
 text(48,'PC  1.0.2',semibold,rose)
 text(236,'原始录屏',regular,ivory)
 text(570,chapter,regular,ivory)
 d.rectangle((984,20,990,54),fill=mint)
 text(1008,'PS Vita  0.9.16',semibold,mint)
 text(1245,'桌面开发版' if host else 'Vita3K 实际渲染',regular,ivory)
 text(1548,'连续三轮  ·  移植版音轨',regular,'#ddcbd1')
 for i in range(len(S)):
  x=390+i*35
  d.rounded_rectangle((x,34,x+25,41),radius=3,fill=rose if i==current else '#634353')
 return band
def encode(ref,folder,host,dest,work):
 check=[s for s in info(ref) if s['codec_type']=='video'][0]
 assert (check['width'],check['height'],check['r_frame_rate'],check['nb_frames'])==(2560,1600,'60/1','7344')
 pcm=work/'mix.pcm'
 soundtrack(folder,pcm)
 args=['-y','-f','rawvideo','-s','1920x616','-r',FPS,'-pix_fmt','rgb24','-i','pipe:0',
       '-f','s16le','-ar',48000,'-ac',2,'-i',pcm,'-map','0:v:0','-map','1:a:0',
       '-vf','scale=out_color_matrix=bt709,format=yuv420p','-colorspace','bt709','-color_primaries','bt709',
       '-color_trc','bt709','-threads',4,'-c:v','libx264','-preset','fast','-crf',16,'-c:a','aac',
       '-b:a','192k','-movflags','+faststart','-map_metadata','-1','-metadata','title=原版与移植版 · 连续动作核对',dest]
 canvas=Image.new('RGB',(1920,616));clock=ImageFont.truetype(str(FONTS/'consolab.ttf'),25)
 index=0;truth={}
 with proc(args,stdin=sp.PIPE) as p:
  for j,(start,n,caption) in enumerate(S):
   template=banner(caption,j,host)
   for i,pc in enumerate(left(ref,start,n)):
    t=(start+i)/FPS
    canvas.paste(template,(0,0))
    ImageDraw.Draw(canvas).text((924,39),'%02d:%05.2f'%(int(t//60),t%60),font=clock,anchor='rm',fill='#ffb3cb')
    canvas.paste(pc,(0,76))
    canvas.paste(right(folder,index),(960,76))
    if i in (0,1,n-2,n-1) or i%12==6:
     truth[index]=np.asarray(canvas)[76::3,::3].copy()
    p.stdin.write(canvas.tobytes())
    index+=1
   print('Source',start,'length',n,'end frame',index,flush=True)
  p.stdin.close()
  if p.wait():raise RuntimeError('MP4 encoding')
 assert index==COUNT
 return truth,pcm
def check(dest,truth,pcm):
 v,a=info(dest)
 assert (v['nb_frames'],v['width'],v['height'],v['avg_frame_rate'])==(str(COUNT),1920,616,'30/1')
 assert (a['channels'],int(a['sample_rate']))==(2,48000)
 assert max(abs(float(s['duration'])-COUNT/FPS) for s in (v,a))<.035
 errors=[]
 with proc(['-i',dest,'-an','-pix_fmt','rgb24','-f','rawvideo','-'],stdout=sp.PIPE) as d:
  for index in range(COUNT):
   b=d.stdout.read(616*1920*3)
   if len(b)!=616*1920*3:raise RuntimeError('Video incomplete')
   if index in truth:
    im=np.frombuffer(b,dtype='u1').reshape(616,1920,3)[76::3,::3]
    delta=np.abs(im.astype('i2')-truth[index])
    errors.append([x.mean() for x in np.split(delta,2,axis=1)])
  assert not d.stdout.read(1) and not d.wait()
 audio=sp.check_output(['ffmpeg','-nostdin','-v','error','-i',str(dest),'-vn','-f','s16le','-'])
 x=np.fromfile(pcm,dtype='<i2').reshape(-1,2)
 y=np.frombuffer(audio,dtype='<i2').reshape(-1,2)[:len(x)]
 assert x.shape==y.shape
 coef=[np.corrcoef(x[:,c],y[:,c])[1,0] for c in range(2)]
 e=np.asarray(errors)
 assert e.max()<5 and min(coef)>.95
 print('Video %d frames, %.3f s. %d sampled including each chapter. Mean RGB error PC %.3f, port %.3f. Max sample %.3f.'%
       (COUNT,COUNT/FPS,len(e),e[:,0].mean(),e[:,1].mean(),e.max()))
 print('Audio 48 kHz stereo. Decoded channel correlations %.4f, %.4f.'%tuple(coef))
 print('SHA256',hashlib.sha256(dest.read_bytes()).hexdigest())
def main():
 ap=argparse.ArgumentParser(description=__doc__)
 ap.add_argument('--recording',required=True,type=Path)
 ap.add_argument('--host',action='store_true',help='Use desktop test frames and label them accordingly')
 ap.add_argument('--folder',type=Path)
 ap.add_argument('--output',type=Path)
 args=ap.parse_args()
 folder=args.folder or (ROOT/'build/pairs' if args.host else RAW)
 dest=args.output or OUT/('动作对照桌面预检.mp4' if args.host else '原版与PSV动作对比.mp4')
 dest.parent.mkdir(exist_ok=True,parents=True)
 if dest.resolve()==args.recording.resolve() or dest.suffix.lower()!='.mp4':raise ValueError('Output path')
 with tempfile.TemporaryDirectory(dir=dest.parent) as temp:
  stage=Path(temp)/'check.mp4'
  truth,sound=encode(args.recording,folder,args.host,stage,Path(temp))
  check(stage,truth,sound)
  stage.replace(dest)
if __name__=='__main__':main()

