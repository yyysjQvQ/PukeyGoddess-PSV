from cooked import *
from functools import lru_cache
import numpy as np
from scipy.spatial.transform import Rotation
paths=index()
@lru_cache(maxsize=130)
def load(k):
 # Bone_1 and Bone_14 both have a material with the same object name.
 f=paths[k]
 if k in ('Bone_1','Bone_14'):
  f=next(p for p in (RAW/'Art/Enviroment/Fab_Asset/Bone').glob(k+'.uasset'))
 p=Package(f)
 b=max((b for name,b in p.ex if name==k),key=len)
 m=re.search(rb'\x0c\x00\x00\x00(....)\x0c\x00\x00\x00\1',b,re.S)
 if not m:raise ValueError((k,'vertex data missing'))
 o=m.start()
 s=b.rfind(b'\x05\x08',0,o-4)
 ns=struct.unpack_from('<I',b,s+2)[0]
 assert o-s==80+40*ns,(k,'section',o-s,ns)
 sections=[struct.unpack_from('<III',b,s+6+40*i) for i in range(ns)]
 n=struct.unpack_from('<I',b,o+4)[0]
 xyz=np.frombuffer(b,dtype='<f4',count=n*3,offset=o+16).reshape((-1,3))
 off=o+16+12*n
 nu,nv,full,high,ts,tn=struct.unpack_from('<6I',b,off+2)
 assert nv==n and ts in [8,16] and tn==n,(k,n,nv,ts,tn)
 normal=np.frombuffer(b,dtype=np.int8 if ts==8 else np.int16,count=n*8,offset=off+26).reshape(n,8)[:,4:7].astype(np.float32)/(127 if ts==8 else 32767)
 off+=26+n*ts
 us,un=struct.unpack_from('<II',b,off)
 assert un==nu*n and us in (4,8),(k,us,un)
 uv=np.frombuffer(b,dtype='<f2' if us==4 else '<f4',count=nu*n*2,offset=off+8).reshape((n,nu,2))[:,0].astype(np.float32)
 off+=8+n*us*nu
 stride,colors=struct.unpack_from('<II',b,off+2)
 off+=10
 if colors:off+=8+colors*stride
 i32,isz,ilen=struct.unpack_from('<III',b,off)
 assert i32 in [0,1] and isz==1 and ilen<(len(b)-off),(k,'indices',i32,isz,ilen)
 indices=np.frombuffer(b,dtype='<u4' if i32 else '<u2',offset=off+12,count=ilen//(4 if i32 else 2))
 assert indices.max()<n
 nmat=next((i for i in range(1,28) if len(b)>=i*40+4 and struct.unpack_from('<I',b,len(b)-i*40-4)[0]==i and all(-len(p.imports)<=struct.unpack_from('<i',b,len(b)-j*40)[0]<=0 for j in range(1,i+1))),0)
 mats=[p.ref(struct.unpack_from('<i',b,len(b)-i*40)[0]) for i in range(nmat,0,-1)]
 return xyz,normal,uv,[(mats[i] if i<nmat else 'null',indices[start:start+tri*3].reshape(-1,3)) for i,start,tri in sections]
def mapfile(name):
 return Package(next((RAW/'Maps').rglob('*MainGame_'+name+'.umap')))
def life_candles():
 # BP_LPCandle inherits its StaticMesh from the blueprint. Resolve its three
 # actors via the root reference, not the misleading StaticMeshActor names.
 p=mapfile('GamePlay')
 for n,b in p.ex:
  if not n.startswith('StaticMeshActor_') or b'BP_Candle_' not in b:continue
  d=Read(b);assert attrs(d)[:4]==[1,2,3,4];d.read(8)
  index=d.num();root=d.num()
  name,component=p.ex[root-1];assert name=='StaticMeshComponent0'
  d=Read(component);assert attrs(d)==[171,172,173]
  yield index,d.tup('3d'),d.tup('3d'),d.tup('3d')
def instances(layers=None):
 if layers is None:
  for number,pos,rot,scale in life_candles():
   yield 'GamePlay',number,'SM_Candle01',pos,rot,scale,[]
  layers=['Env','Prop','InteractObject','Opening_Env','Opening_Prop','Light_Search','Light_Event000']
 for name in layers:
  p=mapfile(name) if not name.startswith('Opening_') else Package(next((RAW/'Maps').rglob('*'+name+'.umap')))
  transforms={}
  for m,(s,b) in enumerate(p.ex):
   if not s.startswith('StaticMeshComponent'):continue
   d=Read(b);a=attrs(d)
   if 4 not in a:continue
   k=p.ref(d.num('i'))
   # Import the event-only door guards separately. The other entries in
   # Light_Event000 duplicate the search-light geometry and search props.
   if name=='Light_Event000' and 'GothicKnight' not in k:continue
   mats=[]
   if 22 in a:d.read(1)
   if 46 in a and not any(4<j<46 and j!=22 for j in a):
    nm=d.num()
    assert nm<64,(k,a,nm)
    for i in range(nm):
     j=d.num('i')
     mat=p.ref(j)
     if mat.startswith('MID_'):
      c=p.ex[j-1][1]
      ptr=struct.unpack_from('<i',c,32)[0]
      mat=p.ref(ptr)
     mats.append(mat)
   d.seek(len(b)-20-24*sum(x in a for x in (171,172,173))-(1 if 207 in a else 0))
   start=d.tell()
   pos=d.tup('3d') if 171 in a else (0,0,0)
   rot=d.tup('3d') if 172 in a else (0,0,0)
   scl=d.tup('3d') if 173 in a else (1,1,1)
   # AttachParent is a one-based export index. The red book is a child
   # of the other mesh on this actor. Its transform is in the parent's
   # local space, with nonuniform scale applied before rotation.
   if 167 in a:
    parent=struct.unpack_from('<i',b,start-4)[0]-1
    assert parent in transforms,(name,m,parent)
    P,A,S=transforms[parent]
    pos=tuple(P+A@(S*pos));scl=tuple(S*scl)
    R=A@matrix(rot)
    if abs(R[2,0])>1-1.e-10:
     yaw,pitch,roll=np.rad2deg(np.arctan2(-R[0,1],R[1,1])),np.copysign(90.,-R[2,0]),0.
    else:yaw,pitch,roll=Rotation.from_matrix(R).as_euler('ZYX',degrees=True)
    rot=(-pitch,yaw,-roll)
    assert np.allclose(matrix(rot),R,atol=1.e-7)
   transforms[m]=(np.array(pos),matrix(rot),np.array(scl))
   assert max(map(abs,pos+rot+scl))<10000,(k,pos,rot,scl)
   yield name,m,k,pos,rot,scl,mats
def matrix(rot):
 pitch,yaw,roll=rot
 return Rotation.from_euler('ZYX',[yaw,-pitch,-roll],degrees=True).as_matrix()
if __name__=='__main__':
 log=[];meshes={};count=0
 for name,m,k,pos,rot,scl,mats in instances():
  if k not in paths:print('absent',k);continue
  try:v,no,uv,groups=load(k)
  except Exception as e:print('unreadable',k,e);continue
  tris=sum(len(ind) for _,ind in groups)
  meshes[k]=(tris,len(v),[mat for mat,g in groups])
  pts=v*scl@matrix(rot).T+pos
  lo=pts.min(axis=0).round().astype(int).tolist();hi=pts.max(axis=0).round().astype(int).tolist()
  log.append(f'{name}:{m:<3} {k:<26} {str(lo):<23} {str(hi):<23} '+','.join(mats))
  count+=tris
 (WORK/'map.txt').write_text('\n'.join(log))
 (WORK/'mesh.txt').write_text('\n'.join(f'{k:<26} {n:6} {nv:6} {",".join(mats)}' for k,(n,nv,mats) in sorted(meshes.items(),key=lambda x:-x[1][0])))
 print(len(meshes),len(log),count)
