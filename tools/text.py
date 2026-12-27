from sprites import *
import re
from fontTools.ttLib import TTFont
from functools import lru_cache
@lru_cache(maxsize=24)
def coverage(which):
 data=next((RAW/'Gameplay/Font').rglob(which+'.ufont')).read_bytes()[4:]
 with TTFont(io.BytesIO(data),lazy=True) as f:return frozenset(f.getBestCmap())
from port_text import LANGS,port_labels
# Shape each Thai base + combining marks together, in the original typeface.
# One stored glyph per grapheme keeps reveal, wrapping and centring in sync.
THAI=re.compile(r'[\u0E01-\u0E2E█][\u0E31\u0E33-\u0E3A\u0E47-\u0E4E]+')
@lru_cache(maxsize=6)
def shaper(which,px):
 import uharfbuzz as hb,freetype as ft
 data=next((RAW/'Gameplay/Font').rglob(which+'.ufont')).read_bytes()[4:]
 face=ft.Face(io.BytesIO(data));face.set_pixel_sizes(0,px)
 font=hb.Font(hb.Face(data));font.scale=(px*64,px*64)
 hb.ot_font_set_funcs(font)
 def stamp(text):
  # Three supplied captions place a tone above a redaction block.
  # Keep the censored base, position only the mark with a Thai anchor.
  redacted=text.startswith("█")
  buf=hb.Buffer();buf.add_str('ก'+text[1:] if redacted else text);buf.guess_segment_properties();hb.shape(font,buf)
  mask=Image.new('L',(px*5,px*4));pos=0
  for glyph,p in zip(buf.glyph_infos,buf.glyph_positions):
   assert glyph.codepoint,repr(text)
   face.load_glyph(glyph.codepoint,ft.FT_LOAD_RENDER|ft.FT_LOAD_TARGET_NORMAL)
   b=face.glyph.bitmap
   if redacted and pos==0:
    mask.paste(255,(px,px*2-round(px*.70),px+round(px*.8),px*2))
   elif b.width and b.rows:
    img=Image.frombytes('L',(b.width,b.rows),bytes(b.buffer),'raw','L',b.pitch)
    left=px+round((pos+p.x_offset)/64)+face.glyph.bitmap_left
    top=px*2-round(p.y_offset/64)-face.glyph.bitmap_top
    mask.paste(255,(left,top,left+b.width,top+b.rows),img)
   pos+=p.x_advance
  bbox=mask.getbbox()
  assert bbox and min(bbox)>0 and bbox[2]<mask.width and bbox[3]<mask.height
  return mask.crop(bbox),(bbox[0]-px,bbox[1]-px*2,bbox[2]-px,bbox[3]-px*2),round(px*.85 if redacted else pos/64)
 return stamp
def build_font(chars,which,px,atlas_width=2048,clusters=None):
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
  tile=None
  if clusters and ch in clusters:
   tile,b,advance=shaper(which,px)(clusters[ch]);tally['Thai clusters']+=1
  else:
   f=getfont(ch);b=f.getbbox(ch,anchor='ls');advance=round(f.getlength(ch))
  w=b[2]-b[0];h=b[3]-b[1]
  if x+w+3>atlas.width:
   x=2;y+=last+4;last=0
  if h+y+2>atlas.height:raise ValueError((which,len(chars),px,x,y))
  if tile is not None:atlas.paste(tile,(x,y))
  elif w and h:draw.text((x-b[0],y-b[1]),ch,font=f,anchor='ls',fill=255)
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
def digest32(b):
 h=2166136261
 for x in b:h=((h^x)*16777619)&0xffffffff
 return h
def load_text(d):
 orig={k:v.replace('\r\n','\n').replace('\r','\n') for cat,rows in d.items() if cat!='DEMO' for k,v in rows.items()}
 assert len(orig)==1442 and all(orig.values())
 return orig
def language_data(lang,d):
 orig=load_text(d)
 labels=port_labels(lang,orig)
 chars=''.join(list(orig.values())+list(labels.values()))
 existing=set(chars);assert not any(0xE000<=ord(ch)<=0xF8FF for ch in existing)
 codes={part:chr(0xe000+i) for i,part in enumerate(sorted(set(THAI.findall(chars))))}
 assert len(codes)<6400
 seq=bytearray();used=set()
 for table in (orig,labels):
  for k,v in table.items():
   v=THAI.sub(lambda m:codes[m[0]],v)
   if lang=='th':
    assert not re.search(r'[\u0e31\u0e34-\u0e3a\u0e47-\u0e4e]',v),(k,v)
   a=k.encode();b=v.encode()
   assert 0<len(a)<=128 and 0<len(b)<=8192
   seq+=struct.pack('<HH',len(a),len(b))+a+b
   used.update(ch for ch in v if ord(ch)>=32)
 return struct.pack('<3I',len(orig),len(labels),digest32(seq))+seq,used,{v:k for k,v in codes.items()}
def run():
 loc=localized()
 assert set(loc)==set(LANGS)
 source='\n'.join(p.read_text(encoding='utf-8-sig') for p in (ROOT/'src').glob('*') if p.suffix in ['.hpp','.cpp','.inc'])
 credits=''.join(p.read_bytes().decode('utf8')for p in (ROOT/'assets').glob('credits*.bin'))
 basic=''.join(chr(i) for i in range(32,127))+'　……～「」『』ー★☆❤♥♡※·！？…，。．、（）［］【】━——－＋％×±↔←→↑↓℃°∞◆◇●○□△▲▽▶◀✔✕▼█／ⅠⅡⅢⅣⅤⅥⅦⅧⅨⅩ；：￥’“”'
 common={ch for ch in basic+source if ord(ch)>=32}
 credits={ch for ch in credits if ord(ch)>=32}
 body={'zh-hant':'MiSansTC-Demibold','ja':'ShipporiAntiqueB1-Regular','ko':'MinSans-SemiBold','th':'MiSansThai-Demibold'}
 big={'zh-hant':'NotoSerifTC-Black','zh-hans':'NotoSerifSC-Black','ja':'NotoSerifJP-Black','ko':'NotoSerifKR-Black','th':'NotoSerifThai-Black'}
 def make(chars,which,size,clusters):
  while size>16:
   try:return build_font(chars,which,size,2048 if len(chars)>640 else 1024,clusters)
   except ValueError:size-=2
  raise ValueError(which)
 fonts={'score':score_font(),'price':price_font()}
 texts={};ids=load_text(loc['zh-hans']).keys()
 for ix,lang in enumerate(LANGS):
  assert load_text(loc[lang]).keys()==ids
  suffix='-%02d'%ix if ix else ''
  data,chars,clusters=language_data(lang,loc[lang]);texts[lang]=data
  print(lang,len(data),'bytes,',len(clusters),'composed glyphs',flush=True)
  fonts['normal'+suffix]=make(chars|common|credits,body.get(lang,'MiSans-Demibold'),32,clusters)
  fonts['title'+suffix]=make(chars|common,big.get(lang,'NotoSerif-Black'),42,clusters)
 write('fonts',fonts)
 write('strings',texts)
 print('Wrote',len(texts),'languages with',len(ids),'game strings each')
if __name__=='__main__':run()
