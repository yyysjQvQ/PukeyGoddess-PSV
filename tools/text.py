from sprites import *
import re
from fontTools.ttLib import TTFont
from functools import lru_cache
@lru_cache(maxsize=24)
def coverage(which):
 data=next((RAW/'Gameplay/Font').rglob(which+'.ufont')).read_bytes()[4:]
 with TTFont(io.BytesIO(data),lazy=True) as f:return frozenset(f.getBestCmap())
def build_font(chars,which,px,atlas_width=2048):
 # Resolve every glyph using the game's own fallbacks. A .notdef square
 # has a valid bounding box, so testing dimensions alone is insufficient.
 candidates=[which,'MinSans-SemiBold','MiSans-Demibold','MiSansThai-Demibold','NotoSerifTibetan','NotoSansSymbols','NotoEmoji']
 loaded={};tally=collections.Counter()
 def getfont(ch):
  for face in candidates:
   if ord(ch) not in coverage(face):continue
   if face not in loaded:loaded[face]=gamefont(face,px)
   tally[face]+=1
   return loaded[face]
  raise RuntimeError('No font in the game supports U+%04X'%ord(ch))
 atlas=Image.new('L',(atlas_width,2048));draw=ImageDraw.Draw(atlas)
 x=y=2;last=0;glyph=[]
 for ch in sorted(chars):
  f=getfont(ch)
  b=f.getbbox(ch,anchor='ls');w=b[2]-b[0];h=b[3]-b[1]
  if x+w+3>atlas.width:
   x=2;y+=last+4;last=0
  if h+y+2>atlas.height:raise ValueError((which,len(chars),px,x,y))
  if w and h:draw.text((x-b[0],y-b[1]),ch,font=f,anchor='ls',fill=255)
  advance=round(f.getlength(ch))
  glyph.append(struct.pack('<I4H2hH',ord(ch),x,y,w,h,b[0],b[1]+round(px*.87),advance))
  x+=w+4;last=max(last,h)
 h=(y+last+9)&~7
 print(which,len(glyph),px,'atlas',atlas_width,h,dict(tally))
 return struct.pack('<4I',len(glyph),px,atlas_width,h)+b''.join(glyph)+lz.compress(atlas.crop((0,0,atlas_width,h)).tobytes(),store_size=False)
def price_font():
 # WB_MainGame_DrinkDeckBonus and the change cost use Font_Main digits.
 return build_font(set('0123456789?+-./% OK()TURN'),'Oswald-Medium',80,1024)
def score_font():
 # WB_MainGame_Board_Score uses Amarante for the numerator/limit.
 return build_font(set('0123456789?+-./% '),'Amarante-Regular',88)
def run():
 loc=localized()['zh-hans']
 store={};alltext=''
 for cat,rows in loc.items():
  if cat=='DEMO':continue
  for k,v in rows.items():
   v=v.replace('\r\n','\n').replace('\r','\n')
   store[k]=v
   alltext+=v
 source='\n'.join(p.read_text(encoding='utf-8-sig') for p in (ROOT/'src').glob('*') if p.suffix in ['.hpp','.cpp','.inc'])
 for p in (ROOT/'tools').glob('*.txt'):source+=p.read_text(encoding='utf8')
 for p in (ROOT/'assets').glob('credits*.bin'):alltext+=p.read_bytes().decode('utf8')
 basic=''.join(chr(i) for i in range(32,127))+'　……～「」『』ー★☆❤♥♡※·！？…，。．、（）［］【】━——－＋％×±↔←→↑↓℃°∞◆◇●○□△▲▽▶◀✔✕▼█／ⅠⅡⅢⅣⅤⅥⅦⅧⅨⅩ；：￥’“”'
 normal={c for c in alltext+source+basic if ord(c)>=32}
 title={c for c in source+basic+''.join(v for k,v in store.items() if k.endswith(('_NAME','_00','_TITLE')) or k.startswith(('END_','EVE_','SYS_05BTN','SYS_BAR_','BAR_F_NEXTBATTLE'))) if ord(c)>=32}
 def make(chars,which,size):
  while size>16:
   try:return build_font(chars,which,size)
   except ValueError:size-=2
  raise ValueError(which)
 write('fonts',{'normal':make(normal,'MiSans-Demibold',32),'title':make(title,'NotoSerifSC-Black',42),'score':score_font(),'price':price_font()})
 seq=bytearray(struct.pack('<I',len(store)))
 for k,v in store.items():
  a=k.encode();b=v.encode()
  seq+=struct.pack('<HH',len(a),len(b))+a+b
 (ROOT/'assets/strings.bin').write_bytes(seq)
 print('text',len(store),'unique entries')
if __name__=='__main__':run()
