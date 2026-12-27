"""Build two additional index buffers without moving a single source vertex or UV.
The initial stream remains the full-quality mesh. Each triangle references
the same material, colour group and interactive owner as the original.
"""
from pathlib import Path
import struct,numpy as np,meshoptimizer as opt,ctypes as ct,collections,re,os
from meshoptimizer.simplifier import lib
from bank import tag
from ue import ROOT
os.chdir(ROOT)
fn=lib.meshopt_simplifyWithAttributes
u=ct.POINTER(ct.c_uint);f=ct.POINTER(ct.c_float);s=ct.c_size_t
fn.argtypes=[u,u,s,f,s,s,f,s,f,s,ct.POINTER(ct.c_ubyte),s,ct.c_float,ct.c_uint,f]
fn.restype=s
tex={tag(t):t for t in Path("packaging/materials.txt").read_text().splitlines()}
path=ROOT/"assets/world.bin"
b=path.read_bytes()
num,baseSize=struct.unpack_from("<II",b)
baseSize+=8+num*36
assert len(b)==baseSize or b[baseSize:baseSize+4]==b'LOD1'
b=b[:baseSize]
owners={int(i):int(k) for k,i in re.findall(r'\{(\d+),(\d+)\}',Path('src/interact.inc').read_text())}
def chunks():
 a=8
 for i in range(struct.unpack_from('<I',b)[0]):
  t,c,n,k,fl,x,y,z,r=struct.unpack_from('<5I4f',b,a);a+=36
  v=np.frombuffer(b,dtype='<f4',count=5*n,offset=a).reshape((-1,5));a+=n*20
  ind=np.frombuffer(b,dtype='<u2',offset=a,count=k);a+=(k*2+3)&~3
  yield i,tex.get(t,hex(t)),fl,v,ind,x,y,z,r
def decimate(v,ind,frac,err,options=0,protect=None):
 refs,inv=np.unique(v[ind],axis=0,return_index=True,return_inverse=True)[1:]
 source=ind[refs]
 idx=np.ascontiguousarray(inv,dtype=np.uint32).ravel()
 xyz=np.ascontiguousarray(v[source,:3],dtype=np.float32)
 uv=np.ascontiguousarray(v[source,3:],dtype=np.float32)
 lock=None if protect is None else np.ascontiguousarray(protect[source],dtype=np.uint8)
 out=np.empty_like(idx)
 weights=np.array([.12,.12],dtype=np.float32)
 error=np.array([0],np.float32)
 n=opt.simplify_with_attributes(out,idx,xyz,uv,weights,attribute_count=2,vertex_attributes_stride=8,vertex_lock=lock,target_index_count=max(12,round(len(idx)*frac/3)*3),target_error=err,options=options,result_error=error)
 if not n:return ind,0
 return source[out[:n]],error[0]

def doorLevels(v,ind):
 # Same bounds and order as World::bindGeometry. The two fittings use
 # their own lighting, so put their unmodified triangles at the front.
 x,y,z=v[:,:3].T
 knob=(x>-246)&(x<-221)&(y>-354)&(y<-336)&(z>89)&(z<111)
 rows=ind.reshape(-1,3)
 brass=knob[rows].all(axis=1)
 exact=rows[brass].ravel()
 door=rows[~brass].ravel()
 if not len(door):return [ind,ind]
 levels=[]
 for frac,err in ((.06,.002),(.21,.00065)):
  reduced=decimate(v,door,frac,err)[0]
  joined=np.concatenate((exact,reduced))
  assert len(joined)%3==0 and len(joined)<=len(ind) and np.isin(joined,ind).all()
  levels.append(joined)
 return levels

def indexSet(i,name,fl,v,ind,x,y,z,r):
 n=len(ind)//3
 seat=name=='T_Counterchair01_C' and abs(x)<26 and abs(y+80)<24
 table=abs(x)<170 and -177<=y<=-107 and (115<=z<160 or (52<=z<64 and abs(x)<1))
 if seat or n<=24 or name in ('T_Table01_C','T_MAT_BASE','T_Floor01_C') or 2<=fl<=4:return [ind,ind]
 if name=='T_Door01_C':return doorLevels(v,ind)
 # Constrain the error on long straight edges and objects within reach.
 ratios=(.21,.51)
 errors=(.075,.029)
 if table:ratios=(.27,.55);errors=(.035,.012)
 if r>130:errors=(.014,.005)
 if name.startswith('T_Door'):errors=(.010,.003)
 if name=='flat':errors=(.012,.003)
 if n<76:ratios=(.4,.70)
 # These wide pieces sit in front of very bright glass. Restrict
 # geometric error so that a thin upright cannot become a diagonal.
 if r>=125 and name=='T_Shelf01_C':ratios=(.19,.19);errors=(.0056,.002)
 if r>=125 and name=='T_ShelfFence01_C':ratios=(.19,.19);errors=(.0005,.0002)
 protect=None
 owner=owners.get(i)
 if owner in (2,6):
  if n<=40:return [ind,ind]
  a,b,h=v[:,:3].T
  if owner==2:
   # Horn, crank and bottom bevel in the exported instrument's axes.
   protect=(h>=182)|(h<155)|((h>=174)&(.85*(a+289)-.526*(b+141)>13))
   ratios=(.54,.56)
  else:
   # All three lit groups use the same ellipse about the glass centre.
   radius2=((a+10.87)/51.54)**2+((h-259.2)/65.46)**2
   protect=(radius2>.70)&(radius2<1.25)
   ratios=(.52,.56)
  errors=(.06,.008)
 lod=[]
 for frac,err in zip(ratios,errors):
  reduced,error=decimate(v,ind,frac,err,protect=protect)
  assert len(reduced)%3==0 and 0<len(reduced)<=len(ind) and int(reduced.max())<len(v)
  assert np.isin(reduced,ind).all()
  lod.append(reduced)
 return [min(lod,key=len),lod[1]]
# Batch nearby islands only inside the same material, gameplay and light
# zone. Limit changes in each colour channel to at most four units. Never
# batch a selectable object, dynamic painting or translucent layer.
def groupkey(i,t,f,v,a,x,y,z,r,owner,base,table):
 if f or owner or z<0:return (i,)
 # Join masonry and trim within a room-sized cell when lighting agrees.
 # Screen tests still run on the original parts before a group is drawn.
 trim=not table and t in ('T_Pillararch01_C','T_Pillar01_C','T_WallCandle01_C',
                          'T_WoodWall01_C','T_Ceilingarch01_C','T_Ceilingbeam01_C')
 if not trim:
  if t in {'T_Door01_C','T_Door02_C','T_Door03_C','T_WoodWall01_C','T_Table01_C','T_BrickWall01_C','T_Counterchair01_C','T_Floor01_C','T_Pillar01_C','backlight','T_ItemPlate','Bone_1_Base_color','Bone_14_Base_color'}:return (i,)
  if (r<3 and not table) or r>125:return (i,)
  if t=='flat' and not table:return (i,)
 pages=x>220 and x<345 and z>130 and z<223 and y> -192 and y< -89
 back=y< -113 and y> -208 and abs(x)<370
 div=510 if trim else 200 if t=='T_Shelf01_C' else 260
 return (t,owner,table,r<3,pages,back,back and z<142,z>310,z>325,int((x+div*.5)//div),int((y+div*.5)//div))
def groups(rows,maxdif=8):
 b={}
 for row in rows:
  key=groupkey(*row);c=np.array(row[-2])
  groups=b.setdefault(key,[])
  found=False
  for group in groups:
   diff=np.maximum(group[2],c)-np.minimum(group[1],c)
   if diff.max()<=maxdif and len(group[0])<24:
    group[0].append(row);group[1]=np.minimum(c,group[1]);group[2]=np.maximum(c,group[2]);found=True;break
  if not found:groups.append([[row],c,c])
 for gs in b.values():
  for group,lo,hi in gs:
   if len(group)>1:
    yield group,(lo+hi+1)//2

def batches(source,levels):
 at=8;rows=[]
 for row in source:
  i,t,f,v,a,x,y,z,r=row
  rgba=struct.unpack_from('<4B',b,at+4)
  at+=36+len(v)*20+((len(a)*2+3)&~3)
  table=abs(x)<170 and -177<=y<=-107 and (115<=z<160 or (52<=z<64 and abs(x)<1))
  rows.append((*row,owners.get(i,0),rgba,table))
 groupList=list(groups(rows))
 data=bytearray(struct.pack('<4sI',b'BCH1',len(groupList)))
 saved=0
 for group,color in groupList:
  v=[];idx=[];base=0
  for row in group:
   indices=levels[row[0]][0]
   # Store only the vertices actually addressed by this performance mesh.
   ids,inverse=np.unique(indices,return_inverse=True)
   v.append(row[3][ids]);idx.append(inverse.ravel()+base)
   base+=len(ids)
  points=np.vstack(v).astype('<f4')
  faces=np.concatenate(idx).astype('<u2')
  assert base<65536 and len(faces)%3==0 and faces.max()<base
  data.extend(struct.pack('<III4B',len(group),base,len(faces),*color))
  data.extend(struct.pack('<%dH'%len(group),*(row[0] for row in group)))
  data.extend(bytes(-len(data)%4))
  data.extend(points.tobytes());data.extend(faces.tobytes());data.extend(bytes(-len(data)%4))
  saved+=len(group)-1
 print('Merged',saved+len(groupList),'opaque parts into',len(groupList),'local groups;',len(data),'bytes')
 return data

def build():
 total=collections.Counter()
 stream=bytearray()
 source=list(chunks())
 levels=[indexSet(*p) for p in source]
 def add(ref,lods,label):
  total[label+' full']+=len(ref)//3
  for i,arr in enumerate(lods):
   total[label+(' fast',' balanced')[i]]+=len(arr)//3
   count=len(arr) if len(arr)<len(ref) else 0
   stream.extend(struct.pack('<I',count))
   if count:
    stream.extend(np.asarray(arr,dtype='<u2').tobytes())
    stream.extend(bytes((-len(stream))%4))
 for row,lod in zip(source,levels):add(row[4],lod,'base')
 # outlineData joins the same material islands in exactly this order.
 for point in range(23):
  base=0;inds=[[],[],[]]
  for ix,owner in owners.items():
   if owner!=point:continue
   v,ind=source[ix][3:5]
   for out,lod in zip(inds,[*levels[ix],ind]):out.extend((lod.astype('i4')+base).tolist())
   base+=len(v)
  assert base<65536
  add(inds[2],inds[:2],'silhouettes')
 stream.extend(batches(source,levels))
 check=2166136261
 for x in stream:check=((check^x)*16777619)&0xffffffff
 extra=struct.pack('<4sIII',b'LOD1',len(source),len(stream),check)+stream
 target=path.with_suffix('.tmp')
 target.write_bytes(b+extra)
 os.replace(target,path)
 print('Added',len(extra),'bytes of alternate indices, preserved',baseSize,'base bytes')
 print(dict(total))
if __name__=='__main__':build()
