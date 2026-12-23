"""Verify the stored pixels against the corresponding PC texture after resampling.
Requires the local PC source and the converted banks. Never writes to either.
"""
from sprites import *
from validate_assets import entries
import csv,hashlib,ast
def verify():
 selected={}
 for name in paths:
  k=name
  if name.startswith(('T_EVENT_','T_ENDING_','T_SPECIALART_')):
   if name in ('T_EVENT_010_090','T_EVENT_030_030','T_SPECIALART_030'):continue
   selected[name]=(k,960,540,False)
  elif name.startswith('T_BOTTLE_I_'):
   selected['bottle%d'%(int(name[-3:])//10)]=(k,145,332,True)
  elif name.startswith('T_CARD_I_') and 'LEVEL' in name:
   code=int(name.split('_')[-2])
   card=[10,20,30,90,60,80,110,50,70,100,500,510].index(code)+1
   selected[f'card{card}_{k[-1]}']=(k,156,276,True)
  elif name.startswith('T_KEY_I_'):selected['key'+name[9]]=(k,210,300,True)
  elif name.startswith('RuleIcon_'):selected[name]=(k,120,120,True)
  elif name.startswith('T_GLASS_A_') and not name.endswith('Sprite'):
   selected[name]=(k,110,167,True)
  elif name.startswith('T_GHOST_A') and re.search(r'_[0-9]{4}$',name):
   g=name[9:-5].replace('_Menu','');i=int(name[-4:])//3
   which=(10 if 'GoldKey' in g else 9 if 'SilverKey' in g else
     int(g[-3:])//10-3 if 'SpecialTrick' in g else 1 if 'NormalTrick' in g else
     11 if 'PassiveNormal' in g else 12 if 'PassiveSpecial' in g else 0)
   if 'Menu' in k:selected[f'soulMenu{which}_{i}']=(k,256,256,False)
   else:selected[f'ghost{which}_{i}']=(k,210,210,True)
  elif name.startswith('T_FIRE_A_TYPE') and not name.endswith('Sprite'):
   selected[name]=(k,118,118,False)
  elif name.startswith('T_FamMouth_STANDBY_A_TYPEA_'):selected[name]=(k,100,64,False)
  elif name.startswith('T_COINFLIP_A_') and not name.endswith('Sprite'):
   selected['flip'+str(int(k[-4:]))]=(k,232,232,True)
  elif name.startswith('T_TRICKEFFECT_') and not name.endswith('Sprite'):
   selected[name]=(k,212 if 'CONFUSE' in k else 380,285,False)
  elif k.startswith('N3_') and k.endswith('_Number_focus'):selected['focusDigit'+k[3]]=(k,80,97,True)
  elif k.startswith('N2_') and k.endswith('_blackborder'):selected['digit'+k[3]]=(k,64,86,True)
 # Inspect the UI mapping as data, and independently compare every entry.
 tree=ast.parse((ROOT/'tools/sprites.py').read_text('utf8'))
 for node in ast.walk(tree):
  if isinstance(node,ast.For) and isinstance(node.iter,ast.List) and isinstance(node.target,ast.Tuple) and len(node.target.elts)==4:
   for label,k,w,h in ast.literal_eval(node.iter):selected[label]=(k,w,h,True)
 selected.update({'lookBlobs':('T_LevelLook_Blobs_L4',480,270,False),
     'lookSmoke':('T_LevelLook_Smoke_L2',480,270,False),'memo':('T_RabbitMemo_Temp',384,384,True)})
 for i in range(1,7):selected['smoke%d'%i]=('T_RabbitSmoke_Temp_%02d'%i,292,292,False)
 for i in range(28):selected['wave%d'%i]=('T_EVENT_000_060_Wave',208,208,False)
 selected.update({'stand1':('T_FAM_STAND1_I_TYPEA',422,820,True),
     'stand':('T_FAM_STAND2_I_TYPEA',316,614,True),'rabbit':('GUI_Item_340pxSQ_StuffedAnimal',256,256,True)})
 keys={tag(k):k for k in selected}
 assert len(keys)==len(selected)
 wave=texture('T_EVENT_000_060_Wave')
 rows=[]
 for code,b in entries('art'):
  if code not in keys:continue
  label=keys.pop(code);k,w,h,crop=selected[label]
  if k=='T_EVENT_000_060_Wave' and label.startswith('wave'):
   i=int(label[4:]);x=i%7*512;y=i//7*512
   im=wave.crop((x,y,x+512,y+512))
  else:im=texture(k)
  original=im.size
  want=fit(im,w,h,crop).convert('RGBA')
  w,h,pad=struct.unpack_from('<HHI',b)
  assert want.size==(w,h) and pad==0,(k,w,h,pad)
  actual=lz.decompress(b[8:],4*w*h)
  assert actual==want.tobytes(),(label,k,'RGBA mismatch after scaling')
  rgb=np.frombuffer(actual,'uint8').reshape((-1,4))
  opaque=rgb[rgb[:,3]>127,:3]
  colour=0 if not len(opaque) else np.sum(np.ptp(opaque,axis=1)>4)
  rows.append([k,label,*original,w,h,int(colour),len(opaque),hashlib.sha256(actual).hexdigest()])
 assert not keys,keys
 assert len([r for r in rows if r[0].startswith('T_CARD_I_') and 'LEVEL' in r[0]])==48
 assert len([r for r in rows if r[0].startswith('T_GHOST_A')])==208
 plates=[r for r in rows if r[0].startswith('T_ENDING_')]
 assert len(plates)==11 and sum(r[6]>0 for r in plates)==3
 report=WORK/'colour-audit.csv'
 with report.open('w',encoding='utf-8-sig',newline='') as f:
  w=csv.writer(f);w.writerow(['PC source','Vita bank','PC width','PC height','Vita width','Vita height','Coloured pixels','Visible pixels','RGBA SHA-256'])
  w.writerows(sorted(rows))
 print(len(rows),'art entries identical to resized PC RGBA')
 print('Original greyscale ending art:',sorted(r[0] for r in plates if r[6]==0))
 print('Original colour ending art:',sorted(r[0] for r in plates if r[6]>0))
 print('Wrote',report)
if __name__=='__main__':verify()
