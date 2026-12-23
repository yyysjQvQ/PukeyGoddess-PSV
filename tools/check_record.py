"""Verify the two H.264 recordings against their own GXM frames and stereo mix."""
from pathlib import Path
import json,subprocess,re,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'work/pylib'))
import numpy as np
frames=ROOT/'work/emulator/portable/fs/ux0/data/PGST00001/preview'
log=(ROOT/'work/record-run.log').read_text('utf8')
def count(name):return int(re.search(name+r' (\d+)',log)[1])
raw=np.memmap(frames/'audio.pcm',mode='r',dtype='<i2').reshape(-1,1600,2)
assert len(raw)==count('Preview:')
start=count('Start entrance walk frame')
first=count('First dialogue frame')
win=count('Start victory walk frame')
afterSoul=count('Soul result closed frame')
notebook=count('Notebook walk starts at frame')
stair=count('Stair chapter starts at frame')
assert afterSoul<notebook<count('Notebook open frame')<stair
for label,cuts in [('Explore',[(start,first),(win,afterSoul),(notebook,len(raw))]),('Vita3K',[(0,stair)])]:
 p=ROOT/f'dist/PukeyGoddess-PSV-0.9.16-{label}.mp4'
 a,v=1,0
 info=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',str(p)]))['streams']
 assert len(info)==2 and (info[v]['codec_name'],info[v]['width'],info[v]['height'],info[v]['r_frame_rate'])==('h264',960,544,'30/1')
 assert (info[a]['channels'],info[a]['codec_name'],info[a]['sample_rate'])==(2,'aac','48000')
 ids=[k for i,j in cuts for k in range(i,j)]
 assert int(info[v]['nb_frames'])==len(ids)
 assert abs(float(info[a]['duration'])-len(ids)/30)<.03
 cmd=['ffmpeg','-nostdin','-v','error','-xerror','-i',str(p)]
 decoded=np.frombuffer(subprocess.check_output(cmd+['-vn','-f','s16le','-']),'<i2').reshape(-1,2)
 assert abs(len(decoded)-len(ids)*1600)<=1024
 offset=0
 for i,j in cuts:
  ref=raw[i:j].reshape(-1,2).astype('float32')
  sound=decoded[offset:offset+len(ref)].astype('float32')
  ref=ref[:len(sound)]
  offset+=len(ref)
  corr=(ref*sound).sum(0)/np.sqrt((ref**2).sum(0)*(sound**2).sum(0))
  assert np.min(corr)>.94,(label,i,j,corr)
  print(f'{label} [{i}, {j}) PCM vs AAC channel correlation {corr[0]:.4f}, {corr[1]:.4f}')
 # Decode the entire stream and compare one frame per second plus both
 # sides of each section boundary with the corresponding GXM readback.
 ends={idx for i,j in cuts for idx in (i,j-1)}
 selected=[i for i,n in enumerate(ids) if i%30==0 or n in ends]
 expr='not(mod(n\\,30))'+''.join(f'+eq(n\\,{i})' for i in selected if i%30)
 proc=subprocess.Popen(cmd+['-an','-vf','select='+expr+',scale=in_color_matrix=bt709','-fps_mode','passthrough','-pix_fmt','rgb24','-f','rawvideo','-'],stdout=subprocess.PIPE)
 diff=[]
 for i in selected:
  n=ids[i]
  rawframe=(frames/f'frame{n:05d}.ppm').read_bytes().split(b'\n',3)[-1]
  assert len(rawframe)==960*544*3
  rgb=proc.stdout.read(len(rawframe))
  assert len(rgb)==len(rawframe),(label,n,len(rgb),proc.poll())
  err=np.abs(np.frombuffer(rgb,np.uint8).astype(np.int16)-np.frombuffer(rawframe,np.uint8)).mean()
  diff.append(err)
 assert proc.stdout.read()==b'' and proc.wait()==0
 print(label,len(ids),'frames',len(diff),'compared to raw readback; mean absolute RGB error %.3f, worst sample %.3f'%(np.mean(diff),max(diff)))
 assert max(diff)<8
print('Audio, duration, decoded frames and section boundaries verified.')
