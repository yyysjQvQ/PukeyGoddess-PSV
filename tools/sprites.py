from movie import *
from bank import tag
import math
def packim(im):
 w,h=im.size
 assert w<=2048 and h<=2048
 return struct.pack('<HHI',w,h,0)+lz.compress(im.convert('RGBA').tobytes(),store_size=False)
def fit(im,w,h,crop=False):
 if crop:im=im.crop(im.getbbox() or (0,0,1,1))
 im.thumbnail((w,h),Image.Resampling.LANCZOS)
 return im
def layers(k):
 p=Package(paths[k]);f=p.content.index(b'PF_')
 w,h,z,n=struct.unpack_from('<4I',p.content,f-16)
 sz=w*h//2 if p.content[f:f+7]==b'PF_DXT1' else w*h*4
 for i in range(z):
  s=f+n+12+sz*i
  b=p.content[s:s+sz]
  if sz==w*h//2:
   rgb=Image.frombytes('RGBA',(w,h),tex.decode_bc1(b,w,h),'raw','BGRA').convert('RGB')
   rgb,a=key(np.asarray(rgb))
   im=Image.fromarray(rgb);im.putalpha(Image.fromarray(a))
  else:im=Image.frombytes('RGBA',(w,h),b,'raw','BGRA')
  yield im
def build():
 items={}
 def put(k,im):
  if k in items: raise ValueError(k)
  items[k]=packim(im)
 def cel(name,im):
  # Keep the original animation pivot. Cropping to each frame's bounds
  # without storing the position makes a character jump as the hands move.
  assert name not in items
  if im.size!=(800,450):im=im.resize((800,450),Image.Resampling.LANCZOS)
  x,y,x2,y2=im.getchannel('A').point(lambda a:255 if a>6 else 0).getbbox() or (0,0,2,2)
  x=max(0,x-2);y=max(0,y-2)
  tile=im.crop((x,y,min(800,x2+2),min(450,y2+2)))
  data=bytearray(packim(tile))
  struct.pack_into('<I',data,4,0x80000000|(x<<16)|y)
  items[name]=data
 def add(name,k,w=960,h=540,crop=True):
  put(name,fit(texture(k),w,h,crop))
 for k in paths:
  if k=='T_EVENT_000_060_Wave':
   image=texture(k)
   assert image.size==(3584,2048)
   # Keep the sheet under its legacy name for asset round trips, while
   # the game references only the individual authored hand poses.
   put(k,fit(image.copy(),960,540))
   for i in range(28):
    x=i%7*512;y=i//7*512
    put('wave%d'%i,fit(image.crop((x,y,x+512,y+512)),208,208))
   continue
  if k=='T2DA_Number':
   for i,im in enumerate(layers(k)):
    put('ink%d'%i,fit(im,96,110,True))
  if k.startswith('T_TRICKEFFECT_') and not k.endswith('Sprite'):
   try:add(k,k,212 if 'CONFUSE' in k else 380,285,False)
   except ValueError:pass
  if k=='T_FAM_PUKE_A_02_BACK_0009_2K' or re.match(r'^T_FAM_(PUKE_A_0[12]_|STANDBY_A_TYPEC_02_|RESULT_A_TYPE[A-C]_01_|WIN_A_TYPEA_|CHEERS_A_TYPEA_).*\d{4}$',k):
   im=texture(k).resize((800,450),Image.Resampling.LANCZOS)
   rgba=np.asarray(im).copy()
   rgba[:,:,:3]=relight(rgba[:,:,:3])
   cel(k,Image.fromarray(rgba))
  if k.startswith('T_BOTTLE_I_'):
   i=int(k[-3:])//10
   add('bottle%d'%i,k,145,332)
  if k.startswith('T_CARD_I_') and 'LEVEL' in k:
   i=[10,20,30,90,60,80,110,50,70,100,500,510].index(int(k.split('_')[-2]))+1
   add('card%d_%s'%(i,k[-1]),k,156,276)
  if k.startswith('T_ENDING_') or k.startswith('T_EVENT_') or k.startswith('T_SPECIALART_'):
   try:add(k,k,960,540,False)
   except ValueError:pass
  if k.startswith('T_KEY_I_'):add('key'+k[9],k,210,300)
  if k.startswith('T_GHOST_A') and 'Sprite' not in k:
   if not re.search(r'_[0-9]{4}$',k):continue
   j=int(k[-4:])//3
   g=k[9:-5].replace('_Menu','')
   kind=0
   if 'GoldKey' in g:kind=10
   elif 'SilverKey' in g:kind=9
   elif 'SpecialTrick' in g:kind=int(g[-3:])//10-3
   elif 'NormalTrick' in g:kind=1
   elif 'PassiveNormal' in g:kind=11
   elif 'PassiveSpecial' in g:kind=12
   if 'Menu' in k:add(f'soulMenu{kind}_{j}',k,256,256,False)
   else:add(f'ghost{kind}_{j}',k,210,210)
  if k.startswith('T_FAM_TRICK_TYPE-') and not k.endswith('Sprite'):
   try:cel(k,texture(k))
   except ValueError:pass
  if k.startswith('T_COINFLIP_A_') and not k.endswith('Sprite'):add('flip'+str(int(k[-4:])),k,232,232)
  if k.startswith('T_GLASS_A_') and not k.endswith('Sprite'):add(k,k,110,167)
  if k.startswith('T_FamMouth_STANDBY_A_TYPEA_'):add(k,k,100,64,False)
  if k.startswith('T2DArray_') and k!='T2DArray_Empty':
   for i,im in enumerate(layers(k)):
    if 'Choise' in k:
     put(f'{k[9:]}{i}',fit(im,324,410,True))
    else:
     cel(f'{k[9:]}{i}',im)
  if k.startswith('N3_') and k.endswith('_Number_focus'):add('focusDigit'+k[3],k,80,97)
  if k.startswith('N2_') and k.endswith('_blackborder'):add('digit'+k[3],k,64,86)
  if k.startswith('RuleIcon_'):add(k,k,120,120)
  if k.startswith('T_FIRE_A_TYPE') and not k.endswith('Sprite'):
   try:add(k,k,118,118,False)
   except ValueError:pass
 for nm,k,w,h in [
  ('pcDrunkShade','bb3894f3e9c831c2',480,270),('flowField','T_BoardLiquid_FlowNoise',256,256),
  # PC alternate UI data are preserved alongside the active Chinese widgets.
  ('logoEnglish','BACCHUS_logo_mihon_EN',585,273),
  ('altNewFocus','Bacchus_GUI_16_Title_NEWGAME_Button_Hovered',365,74),
  ('altNew','Bacchus_GUI_16_Title_NEWGAME_Button_Normal',365,74),
  ('altNewDown','Bacchus_GUI_16_Title_NEWGAME_Button_Pressed',365,74),
  ('sketchKey0','GUI_Item_KEY_SILVER_KARI',247,270),('sketchKey1','GUI_Item_KEY_GOLD_KARI',247,270),
  ('sketchCardBack','Skillcard_Cardback',212,278),('sketchCard0','Skillcard_SilverKey_KARI',212,278),
  ('sketchCard1','Skillcard_GoldKey_KARI',212,278),
  ('menuGlyph','POSEMENU',116,69),('boxCheck','checkbox_box',48,48),
  ('optionHover','zabuton_Hover',721,76),('optionRow','zabuton_Normal',721,76),
  ('statusFill','T_StatusCheckButton_Fill',234,50),
  ('cardObi','Bacchus_GUI_01_DaialogueBASE-01_DialogueBox_Obi',490,45),
  ('pickFocus','Bacchus_GUI_05_AcceptBUTTON_Base_Button_Hovered',431,78),
  ('pickNormal','Bacchus_GUI_05_AcceptBUTTON_Base_Button_Normal',431,78),
  ('pickDown','Bacchus_GUI_05_AcceptBUTTON_Base_Button_Pressed',431,78),
  ('threeL','Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_3W_Dup_0',319,160),
  ('threeR','Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_3W_Dup_1',319,160),
  ('bonusCoin','Bacchus_GUI_10_CoinFlip_coin_back',94,94),
  ('drinkRope','Bacchus_GUI_11_Item_layout_ひも__1__psd',113,371),
  ('baseNormal','Base_Button_Normal_',352,64),('baseDown','Base_Button_Pressed_',352,64),
  ('titleDown','title03_Button_Pressed_',365,74),
  ('burnNoise','T_FireNoise',256,256),('bottleAura','T_BOTTLE_Aura',179,301),
  ('staticNoise','T2D_ColorNoise',480,270),('lookGrain','T_LevelLook_Grain',256,256),
  ('stand1','T_FAM_STAND1_I_TYPEA',422,820),('circleMat','T_MAT_CIRCLE',290,290),
  ('roomKey','GUI_Item_KEY_FAMROOM_KARI',247,270),
  ('helpIcon','HELP_ICON',72,72),('turnStrip','T_MainGame_BeforeStart_V2_Obi',620,62),
  ('barLine','Bacchus_GUI_09_BOARDlayout_02_line_Dup_0',174,32),('barDivide','Bacchus_GUI_09_BOARDlayout_02_shikiri',15,240),
  ('oneR','Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_1W_Dup_0',344,82),
  ('oneL','Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_1W_Dup_1',344,82),
  ('oneRFocus','Bacchus_GUI_06_HandUI_OK-Cancel-02_Focus_Hand_focus_obi_1W_Dup_0',344,82),
  ('oneLFocus','Bacchus_GUI_06_HandUI_OK-Cancel-02_Focus_Hand_focus_obi_1W_Dup_1',344,82),
  ('ruleDivider','line_0316',464,26),('drinksFog','T_DrinkDeck_Smoke',384,210),
  ('T_CloudNoise','T_CloudNoise',256,256),
  ('fontShade','Bacchus_GUI_03_FamLINE_fam_serif_shadow',735,125),
  ('msgStrip','Bacchus_GUI_28_MessageObi',774,112),
  ('dialogueMain','Bacchus_GUI_01_DaialogueBASE-01_DialogueBox',780,189),
  ('dialogueSub','Bacchus_GUI_02_DaialogueSUB_DialogueBox_sub',690,241),
  ('logo','BACCHUS_logo_A_RGB_SC_20260416',585,290),('logoen','BACCHUS_logo_mihon_JP_fix',550,235),('alliance','AA_logo',410,110),
  ('box','daialgue_0316',850,195),('panel','DialogueBox_sub',824,465),('pink','Bacchus_GUI_01_DaialogueBASE-02_Fam_Obi',622,58),
  ('green','obi_0316',620,62),('white','DialogueBox_Obi_White',606,53),('arrow','Triangle_arrow',52,48),
  ('line','line_alcohol',485,24),('button','title03_Button_Normal_',365,64),('focus','title03_Button_Hovered_',365,64),
  ('focusOld','Base_Button_Hovered_',350,64),('coin','Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_money_coin',108,108),
  ('money','Bacchus_GUI_08_Money_Money_obi',332,74),('heading','FRAME_HEADING_SERIF',370,78),
  ('handL','Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_2W_Dup_0',384,93),
  ('handR','Bacchus_GUI_06_HandUI_OK-Cancel-01_normal_Hand_normal_obi_2W_Dup_1',384,93),
  ('selL','Bacchus_GUI_06_HandUI_OK-Cancel-02_Focus_Hand_focus_obi_2W_Dup_0',384,93),
  ('selR','Bacchus_GUI_06_HandUI_OK-Cancel-02_Focus_Hand_focus_obi_2W_Dup_1',384,93),
  ('cutin','T_MainGame_RunSkillFrame',960,540),('wait','fam_serif_Wait_icon',48,32),('cardback','T_CARD_I_99_Background',156,276),
  ('coinFace','T_COINFLIP_I_TYPEA',190,190),('coinTail','T_COINFLIP_I_TYPEB',190,190),('cardCheck','T_CardCheck',110,95),
  ('stand','T_FAM_STAND2_I_TYPEA',316,614),('barpos','EXPbar_Positive',340,28),('barneg','EXPbar_Negative',340,28),
  ('chain','T_ChainShelf01_C',340,340),('board','T_Board01_C',340,340),('glass','T_GLASS_A_TYPEA_LOOP_0001',136,198),
  ('barMat','T_MAT_BASE',600,236),('frame','FRAME_HEADING_NORMAL',385,66),('frameMenu','FRAME_HEADING_NORMAL',442,113),('ruleicon','Bacchus_GUI_09_BOARDlayout_02_rule01',75,75)]:
  add(nm,k,w,h)
 from props import build as bake
 for name,im in bake(-1).items():
  put(name,fit(im,420,870))
 # Preserve the white luminance mask, using it as transparency for edge effects.
 mask=fit(texture('T_DrunkPostProcessMask'),480,270).convert('L')
 alpha=Image.new('RGBA',mask.size,(255,255,255,255));alpha.putalpha(mask)
 put('drunkEdge',alpha)
 add('rabbit','GUI_Item_340pxSQ_StuffedAnimal',256,256)
 add('memo','T_RabbitMemo_Temp',384,384)
 for i in range(1,7):add('smoke'+str(i),'T_RabbitSmoke_Temp_%02d'%i,292,292,False)
 # Original environmental effects. Preserve RGB data and derive the
 # opacity from masks only when the UE material uses a packed texture.
 add('lookBlobs','T_LevelLook_Blobs_L4',480,270,False)
 add('lookSmoke','T_LevelLook_Smoke_L2',480,270,False)
 a=np.array(texture('T_LevelLook_Smoke_L3').resize((480,270)))
 tint=np.full(a.shape,[206,133,250,255],dtype=np.uint8)
 tint[:,:,3]=np.maximum(a[:,:,0],a[:,:,1])
 put('lookEdge',Image.fromarray(tint))
 a=np.array(texture('T_LevelLook_Screen_L3'))
 tint[:,:,:3]=[248,61,163];tint[:,:,3]=a[:,:,0]
 put('lookScreen',Image.fromarray(tint))
 a=np.array(texture('T_Frost').resize((480,270)))
 y,x=np.mgrid[-1:1:270j,-1:1:480j]
 a[:,:,3]=np.uint8(np.clip((x*x+y*y-.58)*1.25,0,1)*200)
 put('iceEdge',Image.fromarray(a))
 # Procedural soft light sprites for the reduced GXM lighting model.
 y,x=np.mgrid[-1:1:256j,-1:1:256j]
 for nm,al in [('soft',np.maximum(0,1-(x*x+y*y))**3),('vignette',np.clip((x*x+y*y-.26)*.65,0,1)**1.4),('shadow',np.maximum(0,1-x*x-y*y)**1.4),('shade',((y+1)/2)**2)]:
  rgba=np.full((256,256,4),255,dtype=np.uint8);rgba[:,:,3]=np.uint8(al*255)
  put(nm,Image.fromarray(rgba))
 write('art',items)
 (WORK/'sprites.txt').write_text('\n'.join(f'{k} {struct.unpack_from("<HH",v)}' for k,v in sorted(items.items())))
if __name__=='__main__':build()
