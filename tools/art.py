"""Read the game's native BC1/3/7, BGRA & grayscale images in texture space."""
from cooked import *
sys.path.insert(0,str(WORK/'pylib'))
import texture2ddecoder as tex
from PIL import Image,ImageFont,ImageDraw
from functools import lru_cache
paths=index()
def texture(k):
 p=Package(paths[k])
 for fmt in p.names:
  if fmt.startswith('PF_') and len(fmt)<18:
   f=p.content.find(fmt.encode()+b'\0')
   if f<16:continue
   w,h,z,n=struct.unpack_from('<4I',p.content,f-16)
   if not 0<w<=16384 or not 0<h<=16384:continue
   u=p.path.with_suffix('.ubulk')
   b=u.read_bytes() if u.exists() else p.content[f+n+12:]
   if fmt=='PF_B8G8R8A8':return Image.frombytes('RGBA',(w,h),b,'raw','BGRA')
   if fmt=='PF_G8':return Image.frombytes('L',(w,h),b).convert('RGBA')
   if fmt not in ['PF_DXT1','PF_DXT5','PF_BC7','PF_BC5']:raise ValueError((k,fmt))
   size=((w+3)//4)*((h+3)//4)*(8 if fmt=='PF_DXT1' else 16)
   assert len(b)>=size,(k,w,h,len(b),size)
   data={'PF_DXT1':tex.decode_bc1,'PF_DXT5':tex.decode_bc3,'PF_BC7':tex.decode_bc7,'PF_BC5':tex.decode_bc5}[fmt](b[:size],w,h)
   return Image.frombytes('RGBA',(w,h),data,'raw','BGRA')
 raise ValueError(k)
def gamefont(name,px):
 f=next((RAW/'Gameplay/Font').rglob(name+'.ufont'))
 return ImageFont.truetype(io.BytesIO(f.read_bytes()[4:]),px)
def sheet(ks,name,cols=6,sz=152):
 out=Image.new('RGB',(cols*sz,((len(ks)+cols-1)//cols)*(sz+20)),'#342937')
 draw=ImageDraw.Draw(out)
 for i,k in enumerate(ks):
  try:im=texture(k)
  except (KeyError,ValueError):continue
  x=(i%cols)*sz;y=(i//cols)*(sz+20)
  im.thumbnail((sz-2,sz-2))
  out.paste(im,(x+(sz-im.width)//2,y+(sz-im.height)//2),im)
  draw.text((x+1,y+sz-3),str(i)+' '+k.replace('Bacchus_GUI_','')[-20:],fill='white')
 out.save(WORK/(name+'.jpg'),quality=92)
 (WORK/(name+'.txt')).write_text('\n'.join(f'{i} {k}' for i,k in enumerate(ks)),encoding='utf-8')
if __name__=='__main__':
 ks=['BACCHUS_logo_A_RGB_SC_20260416','T_SideBottle_Front01','T_SideBottle_Rear01','T_CenterTopBottle_Front01','T_CenterLowBottle_Front01','T_Shelf01_C','T_Table01_C','T_Floor01_C','T_TableMat','T_Board01_C','T_Wall02_C','T_Picture01_C','T_Picture05_C','T_GLASS_A_TYPEA_LOOP_0001','T_GLASS_A_TYPEA_SELECT_0008','T_GLASS_A_TYPEB_0001','T_CARD_I_00_Check_010_LEVEL1','T_BOTTLE_I_00_Hellmouth_010','T_ENDING_000','T_EVENT_000_020','T_EVENT_000_040','T_EVENT_000_050','T_EVENT_000_095','T_EVENT_000_120','T_SPECIALART_000','T_SPECIALART_010','T_SPECIALART_020','T_KEY_I_01_GoldKey','T_COINFLIP_I_TYPEA','T_COINFLIP_I_TYPEB']
 sheet(ks,'samples',5,202)
 ui=[k for k,p in paths.items() if '/Art/UI/' in p.as_posix() and not k.startswith(('WB','M_','MI','MP','MT','DA','BP','N2_','N3_','T_ENDING'))]
 sheet(ui,'ui',6,138)
 print(gamefont('MiSans-Demibold',24).getbbox('地狱之酒'))

