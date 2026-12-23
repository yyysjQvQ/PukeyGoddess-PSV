from PIL import Image,ImageDraw
from pathlib import Path
import sys
build=Path(__file__).resolve().parents[1]/'build'
emulator=build.parent/'work/emulator/portable/fs/ux0/data/PGST00001'
def contact(mode="desktop"):
 pts=emulator if mode=='vita' else build/'screens'
 files=sorted(pts.glob("*.ppm"))
 if mode=='desktop':files=[f for f in files if f.name[0].isdigit()]
 out=build/mode;out.mkdir(exist_ok=True)
 for top in range(0,len(files),12):
  group=files[top:top+12]
  rows=(len(group)+2)//3
  im=Image.new("RGB",(1200,rows*250),(49,42,49));d=ImageDraw.Draw(im)
  for n,file in enumerate(group):
   try:
    with Image.open(file) as s:
     s.save(out/(file.stem+'.png'),compress_level=2)
     x,y=(n%3)*400,n//3*250
     im.paste(s.resize((398,226),Image.Resampling.LANCZOS),(x,y))
     d.text((x+4,y+228),file.stem,fill='white')
   except OSError:print('invalid',file)
  im.save(out/f'contact{top//12}.jpg',quality=91)
 print(len(files),'frames',mode)
if __name__=='__main__':contact(*sys.argv[1:])
