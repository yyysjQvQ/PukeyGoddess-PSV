"""Verify the rest of art.bin, including offsets for animated cels.

Run after audit_art.py with the source files and conversion environment.
Reconstruct expected pixels on the original timeline. No input is changed.
"""
import csv,hashlib,struct
from collections import Counter
import numpy as np
import lz4.block as lz
from sprites import texture, layers, relight, paths, WORK, Image
from validate_assets import entries,tag
from props import build as bake

def run():
 rows=[]
 from fill import decode,combine,mip,ROOT
 names=(ROOT/'packaging/art-names.txt').read_text('utf8').splitlines()
 by_hash={tag(k):k for k in names}
 assert len(names)==len(by_hash)==900
 with (WORK/'colour-audit.csv').open(encoding='utf-8-sig',newline='') as stream:
  direct={r['Vita bank'] for r in csv.DictReader(stream)}
 assert len(direct)==651
 bank={by_hash[k]:b for k,b in entries('art')}
 remaining={k:b for k,b in bank.items() if k not in direct}
 assert len(remaining)+len(direct)==900
 def verify(label,source,kind,pixels,cel=False):
  packed=remaining.pop(label)
  w,h,pivot=struct.unpack_from('<HHI',packed)
  actual=lz.decompress(packed[8:],4*w*h)
  rgba=np.asarray(pixels.convert('RGBA'))
  x=y=0
  if cel:
   assert (pivot>>31)==1 and rgba.shape==(450,800,4)
   x=(pivot>>16)&32767;y=pivot&65535
   assert x+w<=800 and y+h<=450
   # Every pixel of the source above the original matte threshold
   # must lie inside the tile. The offset must include the 2px margin.
   yy,xx=np.where(rgba[:,:,3]>6)
   if len(xx):
    assert (x,y,x+w,y+h)==(max(0,xx.min()-2),max(0,yy.min()-2),min(800,xx.max()+3),min(450,yy.max()+3)),label
   rgba=rgba[y:y+h,x:x+w]
  else:assert pivot==0
  assert rgba.shape==(h,w,4) and actual==rgba.tobytes(),label
  visible=rgba[rgba[:,:,3]>127,:3]
  colour=int((np.ptp(visible,axis=1)>4).sum()) if len(visible) else 0
  rows.append([label,kind,source,x,y,w,h,colour,len(visible),hashlib.sha256(actual).hexdigest()])
 def reduced(im,size,crop):
  if crop:im=im.crop(im.getbbox() or (0,0,1,1))
  im.thumbnail(size,Image.Resampling.LANCZOS)
  return im
 def scaled(im):return im.resize((800,450),Image.Resampling.LANCZOS)
 for label in sorted(list(remaining)):
  if not label.startswith('T_FAM_'):continue
  im=scaled(texture(label))
  lit=not label.startswith('T_FAM_TRICK_TYPE-')
  if lit:
   a=np.array(im)
   a[:,:,:3]=relight(a[:,:,:3])
   im=Image.fromarray(a)
  verify(label,label,'character with PC lighting' if lit else 'colour cut-in',im,True)
 for k in sorted(paths):
  if k=='T2DA_Number':
   for i,im in enumerate(layers(k)):
    verify(f'ink{i}',f'{k}[{i}]','ink layer',reduced(im,(96,110),True))
  elif k.startswith('T2DArray_') and k!='T2DArray_Empty':
   for i,im in enumerate(layers(k)):
    label=f'{k[9:]}{i}'
    crop='Choise' in k
    verify(label,f'{k}[{i}]','hand pose' if crop else 'first-person action',reduced(im,(324,410),True) if crop else scaled(im),not crop)
 for name,im in bake(-1).items():
  source={'meter':'SM_Board01','meterRear':'SM_Board01','meterHead':'SM_Board01','tube':'SM_BoardTube01','rack':'SM_ChainShelf01'}[name]
  verify(name,source,'projected PC mesh',reduced(im,(420,870),False))
 size=(480,270)
 y,x=np.mgrid[-1:1:270j,-1:1:480j]
 rr=x*x+y*y
 pc='T_Frost'
 im=texture(pc).resize(size)
 im.putalpha(Image.fromarray(np.uint8(np.clip((rr-.58)*1.25,0,1)*200)))
 verify('iceEdge',pc,'material mask',im)
 pc='T_DrunkPostProcessMask'
 mask=reduced(texture(pc),size,False).convert('L')
 im=Image.new('RGBA',mask.size,'white');im.putalpha(mask)
 verify('drunkEdge',pc,'material mask',im)
 for name,pc,rgb in (('lookEdge','T_LevelLook_Smoke_L3',(206,133,250)),('lookScreen','T_LevelLook_Screen_L3',(248,61,163))):
  im=Image.new('RGBA',size,(*rgb,255))
  s=np.asarray(texture(pc).resize(size))
  alpha=s[:,:,:2].max(axis=2) if name=='lookEdge' else s[:,:,0]
  im.putalpha(Image.fromarray(alpha))
  verify(name,pc,'material mask',im)
 y,x=np.mgrid[-1:1:256j,-1:1:256j]
 for name,mask in [('soft',np.maximum(0,1-(x*x+y*y))**3),('vignette',np.clip((x*x+y*y-.26)*.65,0,1)**1.4),
                   ('shadow',np.maximum(0,1-x*x-y*y)**1.4),('shade',((y+1)/2)**2)]:
  im=Image.new('RGBA',(256,256),'white')
  im.putalpha(Image.fromarray(np.uint8(mask*255)))
  verify(name,'Vita','generated lighting',im)
 for n,key in [(2,'standHalf'),(3,'standFar')]:
  verify(key,'stand1','coverage-weighted distance copy',Image.fromarray(mip(decode(bank['stand1']),n)))
 layers2={'vignette':bank['vignette'],'shade':bank['shade']}
 combine(layers2)
 for i in range(4):
  key=f'stageEdge{i}'
  verify(key,'vignette + shade','static light composite',Image.fromarray(decode(layers2[key])))
 verify('focusEdge','vignette + shade','static focus composite',Image.fromarray(decode(layers2['focusEdge'])))
 assert len(rows)==237
 from score_art import tiles,edges
 for letter,i,name,x,y,tile in tiles():
  src='T_FAM_RESULT_A_TYPE%s_01_%%s_%04d'%(letter,i)
  verify(name,(src%'BACK')+' + '+(src%'FRONT'),'registered score tile',Image.fromarray(tile))
  rows[-1][3:5]=[x,y]
 for name,edge in edges(bank):
  verify(name,'stageEdge2 + shade + soft','registered score light',Image.fromarray(edge))
 assert not remaining,sorted(remaining)
 assert len(rows)==249
 with (WORK/'layers-audit.csv').open('w',encoding='utf-8-sig',newline='') as f:
  w=csv.writer(f)
  w.writerow(['Vita bank','Processing','Source','Pivot X','Pivot Y','Width','Height','Coloured pixels','Visible pixels','RGBA SHA-256'])
  w.writerows(sorted(rows))
 for kind,n in sorted(Counter(r[1] for r in rows).items()):print(kind,n)
 print(len(rows),'additional layer checks passed with original animation offsets.')
 print('Checked 900/900 total entries with colour-audit.csv.')
if __name__=='__main__':run()
