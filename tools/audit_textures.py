"""Trace PC texture packages to the data used to derive this build, by path.

Only textures whose pixel format is present in cooked package data are
included. A source link is a conversion relationship, not runtime coverage.
See audit_draws.py for an independent record of desktop draw submissions.
"""
from art import Package,RAW,WORK,ROOT,texture,paths
from collections import Counter,defaultdict
import struct,csv,hashlib

def scan():
 for path in sorted(RAW.rglob('*.uasset')):
  p=Package(path)
  for fmt in p.names:
   if not(fmt.startswith('PF_') and len(fmt)<18):continue
   f=p.content.find(fmt.encode()+b'\0')
   if f<16:continue
   w,h,z,n=struct.unpack_from('<4I',p.content,f-16)
   if not 0<w<=16384 or not 0<h<=16384:continue
   if fmt not in ['PF_DXT1','PF_DXT5','PF_BC7','PF_BC5','PF_G8','PF_B8G8R8A8','PF_FloatRGBA']:
    raise ValueError((path,fmt))
   yield (path.stem,path.relative_to(RAW).as_posix(),fmt,w,h,z)
   break

def read(name):
 with (WORK/(name+'.csv')).open(encoding='utf-8-sig',newline='') as stream:
  return list(csv.reader(stream))[1:]

def main():
 t=list(scan())
 names=Counter(k for k,*_ in t)
 assert len(t)==1037 and len(names)==1035
 # Duplicate short names are only interchangeable if decoded RGBA is equal.
 same={}
 for k,many in names.items():
  if many<2:continue
  by_path=[]
  orig=paths[k]
  try:
   for label,filename,*_ in t:
    if k!=label:continue
    paths[k]=RAW/filename
    raw=texture(k)
    by_path.append((raw.size,hashlib.sha256(raw.tobytes()).hexdigest()))
  finally:paths[k]=orig
  assert len(set(by_path))==1,(k,by_path)
  same[k]=by_path[0][1]
 links=defaultdict(set)
 for src,label,*_ in read('colour-audit'):
  links[src].add('art/'+label)
 for label,process,source,*_ in read('layers-audit'):
  if process in ('projected PC mesh','generated lighting'):continue
  links[source.split('[')[0]].add('art/'+label)
 for label in (ROOT/'packaging/materials.txt').read_text('utf8').splitlines():
  if label in names:links[label].add('materials/'+label)
 for base,*inputs in read('surface-audit'):
  for source in inputs[:-2]:
   if source:links[source].add('surface/'+base)
 for k in ('FILTER_FAM_Light','FILTER_FAM_Shadow'):links[k].add('movie/actor prelight')
 links['T_FireNoise_Mask'].add('materials/frozenWindow')
 for level in (2,3,4):
  links['T_LevelLook_LUT_L%d_BG'%level].add('materials/counter L%d'%level)
  links['T_LevelLook_LUT_L%d_Fam'%level].add('src/looks.inc L%d'%level)
 assert not set(links).difference(names)
 rows=[];missing=[]
 for k,path,fmt,w,h,z in t:
  relation='mapped'
  if not links[k]:
   missing.append(k)
   if k.startswith('T_PlaceHolder_'):relation='fallback texture'
   elif k.startswith('Texture_UE4_Mushrooms_1-5'):relation='parent material, scene uses 6-10'
   elif k in ('T_ChainShelf01_N','T_Plastic_Normal'):relation='detail map omitted'
   elif k=='T_LevelLook_LUT_Identity':relation='identity transform'
   elif 'StylizedRenderingSystem/' in path:relation='UE stylized renderer resource'
   elif path.startswith('_Fab/'):relation='UE material or effect input'
   else:raise ValueError((k,path))
  rows.append([path,k,fmt,w,h,z,relation,' | '.join(sorted(links[k])),same.get(k,'')])
 with (WORK/'texture-source.csv').open('w',encoding='utf-8-sig',newline='')as f:
  writer=csv.writer(f)
  writer.writerow(['PC path','name','format','width','height','depth','relation','conversion targets','verified duplicate RGBA SHA256'])
  writer.writerows(rows)
 print(len(t),'recognized texture packages,',len(names),'unique short names,',len(same),'verified identical pairs.')
 print(len(rows)-len(missing),'paths mapped to conversion records,',len(missing),'without a separate texture transfer.')
 for kind,count in Counter(r[6] for r in rows).items():print(kind,count)
 print('No reachability or visual equivalence inferred from this mapping.')
if __name__=='__main__':main()
