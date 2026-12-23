"""PS Vita static scene compiler. UE centimetres and Z-up orientation are retained."""
from mesh import *
import lighting
from sprites import packim,texture,Image,ImageDraw,tag,write
from collections import defaultdict
import math
out={}
MATCH='--match-lights' in sys.argv
BAKE='--detailed' in sys.argv or MATCH
DEST=WORK/'counter/match/assets' if MATCH else WORK/'counter/hd/assets' if BAKE else ROOT/'assets'
def albedo(mat,override):
 if mat=='MI_Mirror01_Frozen':return 'T_Frost'
 if mat=='M_MagicPotionBase':return 'T_MagicPotion_BaseColor'
 if mat in ('Bone_1','Bone_14'):return mat+'_Base_color'
 for s in [override,mat]:
  if s.startswith('T_') and s in paths:return s
  if s not in paths:continue
  p=Package(paths[s])
  refs=[x.split('/')[-1] for x in p.refs]
  for k in refs:
   if k in paths and not k.startswith(('MI_','M_')) and (k.lower().endswith(('_c','_d','color','colour','_base','albedo','diffuse','_bc')) or k.startswith(('T_SPECIALART','T_ItemPlate','T_SideBottle','T_Center'))):
    return k
 return 'flat'
# Record the exact source maps used by the static pass so an update can be
# checked without inferring their presence from a flat-colour screenshot.
channels={}
def components(t):
 base=t
 for suffix in ('_BaseColor','_baseColor','_Base_color','_C','_D'):
  if t.endswith(suffix):
   base=t[:-len(suffix)]
   break
 def first(*suffixes):return next((base+s for s in suffixes if base+s in paths),'')
 return (first('_N','_normal','_Normal','_Normal_DirectX','_Normal_OpenGL'),
         first('_ORM','_OcclusionRoughnessMetallic'),first('_AO','_Mixed_AO'),
         first('_Roughness'),first('_Metallic'))
def relief(t,img):
 # PC normals are in tangent space. Reproduce the directional detail, AO
 # and highlights offline. The handheld keeps only one colour surface.
 normal,orm,occlusion,roughness,metal=components(t)
 if not any((normal,orm,occlusion,roughness,metal)):return img
 if 'Bottle_' in t or 'LowGlass_' in t:return img
 channels[t]=(normal,orm,occlusion,roughness,metal)
 def sample(n):
  return np.asarray(texture(n).resize(img.size,Image.Resampling.LANCZOS),np.float32)/255
 rgba=np.array(img,dtype=np.float32)
 rgb=rgba[:,:,:3]
 if orm:
  occ,rough,met=sample(orm)[:,:,:3].transpose(2,0,1)
 else:
  occ=sample(occlusion)[:,:,0] if occlusion else 1.
  rough=sample(roughness)[:,:,0] if roughness else .58
  met=sample(metal)[:,:,0] if metal else 0.
 if orm or occlusion:rgb*=(.73+.27*occ)[:,:,None]
 if normal:
  xy=sample(normal)[:,:,:2]*2-1
  if normal.endswith('_OpenGL'):xy[:,:,1]*=-1
  nz=np.sqrt(np.clip(1-np.sum(xy*xy,axis=2),0,1))
  strength=.69 if any(x in t for x in ('Sofa','WoodWall','GothicKnight','Toilet','Candle','Door','Locker')) else .40
  light=np.clip(1+strength*(.58*xy[:,:,0]-.92*xy[:,:,1]+.55*(nz-1)),.42,1.52)
  rgb*=light[:,:,None]
  gloss=np.clip(xy[:,:,0]*.30-xy[:,:,1]*.54+nz*.78,0,1)
  if any(x in t for x in ('GothicKnight','Candle','Toilet','Sink','Door','Counterchair')):
   rgb+=np.power(gloss,20)[:,:,None]*[27,31,37]
  if orm or roughness or metal:
   reflect=gloss**(7.+(1.-rough)*19.)*(1.-rough)*(.66+met*.68)
   # Preserve the metal's own colour in reflected light.
   rgb+=reflect[:,:,None]*(np.array([46,51,59])+rgb*.09)
 elif orm:
  # The potion has a dedicated emission map but no normal map.
  rgb*=((.96+.06*(1.-rough))*(1.+.04*met))[:,:,None]
 return Image.fromarray(np.uint8(np.clip(rgba,0,255)))
def material_audit():
 import csv
 outpath=(DEST.parent if BAKE else WORK)/'surface-audit.csv'
 with outpath.open('w',encoding='utf-8-sig',newline='') as f:
  w=csv.writer(f)
  w.writerow(['surface','normal','orm','occlusion','roughness','metallic','emission','w','h'])
  for t,b in sorted(out.items()):
   w.writerow([t,*channels.get(t,('','','','','')),'T_MagicPotion_Emissive' if t=='T_MagicPotion_BaseColor' else '',*struct.unpack_from('<HH',b)])
 print('Surface detail:',len(channels),'surfaces,',len(set(k for v in channels.values() for k in v if k)),'input maps')
def material(t):
 if t in out:return
 if t=='flat':img=Image.new('RGBA',(8,8),(255,255,255,255))
 elif t=='contact':
  y,x=np.mgrid[-1:1:128j,-1:1:128j];shade=np.zeros((128,128,4),dtype='uint8')
  shade[:,:,:3]=[19,7,23];shade[:,:,3]=np.uint8(169*np.maximum(0,1-x*x-y*y)**1.85)
  img=Image.fromarray(shade)
 elif t=='stepRise':
  # The stair risers face the player. Preserve the woven wall surface, with
  # darker edges, a blue bounce at the centre, and a narrow strip at the lip.
  im=relief('T_Ceiling02_C',texture('T_Ceiling02_C').resize((256,64)))
  rgb=np.asarray(im,np.float32)[:,:,:3]
  y,x=np.mgrid[0:1:64j,-1:1:256j]
  bounce=(.38+.67*(1-x**4))*(.48+.57*(1-y)**.64)
  rim=np.exp(-((y-.044)*36)**2)*(1-.55*x*x)
  tint=np.array([34,68,124])*bounce[:,:,None]+np.array([17,32,49])*rim[:,:,None]
  lit=np.clip(.08*rgb+rgb/np.maximum(1,rgb.mean((0,1)))*tint,0,255)
  img=Image.fromarray(np.uint8(lit)).convert('RGBA')
 elif t=='stepLight':
  # The stair treads share the wall material. Reproduce cool, indirect
  # illumination on horizontal faces while retaining the woven base detail.
  src=np.asarray(texture('T_Ceiling02_C').resize((256,256)),np.float32)
  col=src[:,:,:3]
  ratio=col/np.maximum(1,col.mean((0,1)))
  lit=np.clip(.24*col+ratio*np.array([17,47,94],np.float32),0,255)
  img=Image.fromarray(np.uint8(lit)).convert('RGBA')
 elif t=='frozenWindow':
  # MI_Ice on the supplied 3 x 2.7 m primitive, between the bars behind
  # the washroom. Use both authored colour stops and mask channels.
  src=np.asarray(texture('T_FireNoise_Mask').resize((512,512)),np.float32)/255
  c1=np.array([.105466,.109767,.511458]);c2=np.array([.018688,.025937,.052083])
  w=src[:,:,0:1]*src[:,:,1:2]
  c=(c1*w+c2*(1-w))**(1/2.2)
  img=Image.fromarray(np.uint8(np.clip(c*210,0,255))).convert('RGBA')
 elif t=='backlight':
  x,y=np.meshgrid(np.linspace(-1,1,512),np.linspace(-1,1,512))
  g=np.exp(-((y+.22)*1.5)**2)
  a=np.zeros((512,512,4),dtype='uint8')
  # Arched backlight of the three racks, behind both layers of bottles.
  a[:,:,0]=210+45*g;a[:,:,1]=62+184*g;a[:,:,2]=184+71*g;a[:,:,3]=255
  img=Image.fromarray(a)
 else:
  img=texture(t)
  if t=='T_Frost':
   # PC shader uses this frost texture on the rectangular mirror. Keep its
   # crystalline detail while darkening the centre as in the actual room.
   img=img.resize((512,512),Image.Resampling.LANCZOS)
   rgba=np.asarray(img).copy();y,x=np.mgrid[-1:1:512j,-1:1:512j]
   frost=.24+.69*np.minimum(1,x**4+y**4)
   rgba[:,:,:3]=np.uint8(rgba[:,:,:3]*frost[:,:,None])
   img=Image.fromarray(rgba)
  if t=='T_MagicPotion_BaseColor':
   rgba=np.asarray(img).astype(np.float32)
   emission=np.asarray(texture('T_MagicPotion_Emissive').resize(img.size)).astype(np.float32)
   rgba[:,:,:3]=np.clip(rgba[:,:,:3]+emission[:,:,:3]*.54,0,255)
   img=Image.fromarray(np.uint8(rgba))
  if ('Bottle_' in t or 'LowGlass_' in t) and any(side in t for side in ['Front','Rear']):
   # The backlit material in the bar is translucent. Keep the two original
   # layers separate and retain the coloured silhouette instead of tinting black.
   rgba=np.asarray(img).copy()
   rgba[:,:,:3]=np.uint8(np.clip(rgba[:,:,:3]*[1.13,1.21,1.30],0,255))
   rgba[:,:,3]=np.uint8(rgba[:,:,3]*(.87 if 'Front' in t else .68))
   img=Image.fromarray(rgba)
  sz=512 if any(z in t for z in ('Floor01','Table01','Shelf01','Picture','Brick','Door','Mirror','Wall','SPECIALART','_MAT_BASE')) else 256
  if 'Floor01' in t:sz=256
  if not any(i in t for i in ('Wall','Bottle','Glass','Picture','Table','Shelf','MAT_BASE','SPECIALART','Door','Mirror','Pillar','Brick')):sz=128
  if 'Bottle' in t or t=='T_Frost' or t in ('T_Toilet01_C','T_Sink01_C','T_Sink_details01_C','T_Tiles01_C'):sz=256
  if any(k in t for k in ('Sofa01','GothicKnight_','WoodWall01','Locker01','WallCandle01','Bone_','Chest1','Book_','HourglassHolder','Cauldron','Gramophone','Parchment')):sz=max(sz,256)
  if 'Bottle' in t or 'Glass' in t or 'T_MAT' in t or 'ItemPlate' in t: pass
  else:img.putalpha(255)
  if BAKE and not 'Floor' in t:
   sz=max(sz,1024 if any(v in t for v in ('Table01','Shelf01','TableMat','Brick','MAT_BASE')) else 512 if any(v in t for v in ('Knight','Candle','Bottle','Dice','Picture')) else sz)
   sz=min(sz,max(img.size))
  img=relief(t,img.resize((sz,sz),Image.Resampling.LANCZOS))
 out[t]=packim(img)
def reduced(v,uv,tri,target,normal=None):
 if len(tri)<=target*1.25:return tri
 if BAKE:return clustered(v,uv,tri,target)
 # The handheld samples the original material atlas. A positional grid can
 # weld the two UVs of a seam and drag an unrelated patch across a triangle.
 # Work within each material, keeping indices into the cooked vertex stream.
 import meshoptimizer as opt
 from meshoptimizer.simplifier import lib
 import ctypes as ct
 # The Python 0.2.30a0 wrapper leaves this experimental signature open.
 # Match the header explicitly on both 32- and 64-bit build hosts.
 fn=lib.meshopt_simplifyWithAttributes
 if not fn.argtypes:
  u=ct.POINTER(ct.c_uint);f=ct.POINTER(ct.c_float);s=ct.c_size_t
  fn.argtypes=[u,u,s,f,s,s,f,s,f,s,ct.POINTER(ct.c_ubyte),s,ct.c_float,ct.c_uint,f]
  fn.restype=s
 # Unindexed flat-shaded sources duplicate every corner. Drop just the
 # duplicates at *identical* XYZ and UV inside this section. Restrict
 # the optimizer to the referenced compact stream before simplification.
 xyzuv=np.column_stack([v,uv])
 local,inv=np.unique(xyzuv[tri.ravel()],return_index=True,return_inverse=True,axis=0)[1:]
 source=tri.ravel()[local]
 indices=np.ascontiguousarray(inv,dtype=np.uint32).ravel()
 xyz=np.ascontiguousarray(v[source],dtype=np.float32)
 extra=np.ascontiguousarray(np.column_stack([uv[source],normal[source]]),dtype=np.float32)
 dst=np.empty_like(indices)
 weights=np.array([.45,.45,.042,.042,.042],dtype=np.float32)
 count=opt.simplify_with_attributes(dst,indices,xyz,extra,weights,attribute_count=5,
            vertex_attributes_stride=20,target_index_count=int(target*3),target_error=.36)
 assert 0<count<=len(indices) and not count%3 and dst[:count].max()<len(xyz)
 assert np.isin(dst[:count],indices).all()
 return source[dst[:count]].reshape(-1,3)
def clustered(v,uv,tri,target):
 if len(tri)<=target*1.25:return tri
 # Map vertices to the closest representative of each spatial cluster.
 # Stay on existing atlas islands by keeping the original UVs at seams.
 count=target*1.5
 low=0.;high=np.ptp(v,axis=0).max()*.35
 best=tri
 for it in range(10):
  size=(low+high)*.5
  g=np.floor((v-v.min(axis=0))/size+.5).astype(np.int64)
  c=g[:,0]+g[:,1]*65536+g[:,2]*4294967296
  _,inds,inv=np.unique(c,return_index=True,return_inverse=True)
  mapped=inds[inv][tri]
  valid=(mapped[:,0]!=mapped[:,1])&(mapped[:,1]!=mapped[:,2])&(mapped[:,0]!=mapped[:,2])
  trial=mapped[valid]
  if len(trial)<target:high=size
  else:low=size
  if abs(len(trial)-target)<abs(len(best)-target):best=trial
 return best
def detail(k,n):
 if BAKE and any(i in k for i in ('Shelf01','Knight','Candle1','Dice','Sword','TableMat','ItemPlate','Bottle','PlateStand','cakestand','Book_')):return n
 if k.startswith('Bone_'):return 1880
 if k in ('SM_Toilet01','SM_Sink01','SM_Sofa01'):return n
 if k=='SM_Locker01':return 1650
 if k=='SM_WallCandle02':return 640
 if 'Shelf01' in k:return 6400
 if 'Knight' in k:return 1820
 if k=='SM_Door01':return n
 if 'MirrorFrame' in k:return 4100
 if 'Door' in k:return 1150
 if 'FruitBowl' in k or k=='StaticMesh':return 110
 if 'Pillararch02' in k:return 165
 if 'Pillar' in k:return 460
 if 'Candle01' in k:return 750
 if 'Candle' in k:return 280
 if 'cakestand' in k:return 1500
 if 'Hourglass' in k:return 130
 if 'Relief' in k:return 40
 if 'Gramophone' in k:return 1500
 if 'Dice' in k:return 860
 if 'Broom' in k:return 95
 if 'Book' in k or 'Money' in k:return 260
 if 'Wall' in k or 'Table' in k or 'Picture' in k:return n
 return 570
def tint(k,t,o):
 if 'Bottle' in k and t!='flat' or 'LowGlass' in t:return (255,246,255)
 if 'Dice' in k:
  if 'White' in o:return (238,223,230)
  if 'Gold' in o:return (243,186,79)
  if 'Blue' in o:return (63,54,102)
  return (25,17,28)
 if t=='flat':return (81,61,83) if k!='SM_Mirror01' else (42,43,61)
 if 'Floor' in t:return (176,143,166)
 if 'ShelfFence' in t:return (46,26,45)
 if 'Shelf' in k:return (97,53,88)
 if 'Mirror' in k:
  if t=='T_Frost':return (179,193,222)
  if '_Mirror_baseColor' in t:return (32,26,43)
  return (251,207,149)
 if 'Door02' in k:return (77,48,68)
 if 'Door' in k:return (137,93,105)
 if 'Table01' in t:return (145,111,127)
 if 'Candle' in k:return (213,178,175)
 if 'Picture' in k:return (229,201,218)
 if 'Relief' in k:return (100,70,94)
 if 'TableMat' in k:return (153,134,174)
 if 'ItemPlate' in t:return (48,36,55)
 if 'Sofa01' in k:return (216,195,226)
 if 'Knight' in k:return (138,140,175)
 if 'Backroom' in k:return (141,106,131)
 if 'Wall03' in k and t=='T_Ceiling02_C':return (213,154,214)
 if 'Toilet' in k or 'Sink' in k or 'Wall03' in k:return (144,143,197)
 if t=='T_ConcreteWall01_C':return (194,166,209)
 if 'Wall01' in k:return (131,106,141)
 if 'Book' in k:
  if 'Red' in o:return (244,130,149)
  if 'Blue' in o:return (151,198,193)
  return (196,160,182)
 if 'Counterchair' in k:return (222,130,140)
 return (160,127,162)
def quad(x1,x2,y,z1,z2):
 return np.array([[x1,y,z1],[x1,y,z2],[x2,y,z2],[x2,y,z1]]),np.array([[0,1],[0,0],[1,0],[1,1]]),np.array([[0,1,2],[0,2,3]])
def main():
 interaction_map='--interaction-map' in sys.argv
 mesh_only='--geometry' in sys.argv
 if interaction_map:assert not BAKE
 related={}
 source=None
 DEST.mkdir(exist_ok=True,parents=True)
 if BAKE:(DEST.parent/'build').mkdir(exist_ok=True)
 parts=[];stats=collections.Counter()
 def emit(t,rgb,V,uv,tri,flags=0):
  if not len(tri):return
  if not interaction_map and not mesh_only:material(t)
  ids,ind=np.unique(tri.ravel(),return_inverse=True)
  assert len(ids)<=65535
  v=V[ids]
  lo=v.min(axis=0);hi=v.max(axis=0);center=(lo+hi)*.5;rad=np.linalg.norm(hi-center)+.25
  col=sum(min(255,max(0,int(ch)))<<(8*j) for j,ch in enumerate(rgb))|0xff000000
  dat=np.column_stack([v,uv[ids]]).astype('<f4').tobytes()+ind.astype('<u2').tobytes()
  parts.append((flags,t,col,len(v),len(ind),*center,rad,dat+bytes(-len(dat)%4)))
  if source is not None and flags==0:related[id(parts[-1])]=source
 for name,m,k,pos,rot,scl,mats in instances():
  source=m if name=='InteractObject' else None
  if name=='Env' and k=='Plane' and mats==['MI_Ice']:
   V,uv,tri=quad(-50,50,0,-50,50)
   V=(V*np.array([scl[0],1,scl[1]]))@matrix((0,rot[1],0)).T+pos
   emit('frozenWindow',[255,255,255],V,uv*4.106385,tri)
   continue
  if name=='Env' and k=='Cube' and mats==['BlackUnlitMaterial']:
   V=np.array([[a,b,c]for a in (-50,50)for b in (-50,50)for c in (-50,50)])
   faces=np.array([[0,1,3],[0,2,3],[4,5,7],[4,6,7],[0,4,5],[0,1,5],[2,6,7],[2,3,7],[0,2,6],[0,4,6],[1,3,7],[1,5,7]])
   emit('flat',[10,6,12],V*scl@matrix(rot).T+pos,np.zeros((8,2)),faces)
   continue
  if pos[1]>1000 or k not in paths or m==228 and name=='Env' or (name=='InteractObject' and m==223):continue
  if k=='SM_lightplane_A':continue  # light emitters, not surfaces
  try:v,no,uv,groups=load(k)
  except (ValueError,AssertionError):continue
  V=v*scl@matrix(rot).T+pos
  if k=='SM_TableMat':V[:,2]+=.15
  # Project small contact shadows onto the floors of the two upper rooms.
  if k in ('SM_Counterchair01','SM_Locker01','SM_Sofa01','SM_GothicKnight01','SM_Chest1_A') and abs(pos[2])<5 and name!='Light_Event000':
   ext=np.ptp(v,axis=0)*scl*.74
   center=(v.min(axis=0)+v.max(axis=0))*.5*scl
   base=np.array([[-1,-1,0],[-1,1,0],[1,1,0],[1,-1,0]])*ext+center
   plate=base@matrix(rot).T+pos
   plate[:,2]=.34
   emit('contact',[255,255,255],plate,np.array([[0,1],[0,0],[1,0],[1,1]]),np.array([[0,1,2],[0,2,3]]),1)
  for mi,(mat,tri) in enumerate(groups):
   override=mats[mi] if mi<len(mats) else ''
   if override=='null':override=''
   t=albedo(mat,override)
   if 'Shelf' in k and mi==1:t='T_ShelfFence01_C'
   base=lighting.palette(k,override,np.array(tint(k,t,override),dtype=np.float64))
   tri=reduced(v,uv,tri,detail(k,len(tri)),no)
   stats[k]+=len(tri)
   isAlpha='Bottle' in k or 'T_ItemPlate'==t or k=='SM_TableMat'
   event=name=='Light_Event000'
   if not len(tri):continue
   if k=='SM_Wall03' and t=='T_Ceiling02_C':
    mid=V[tri].mean(axis=1)-[-1356,-504,0]
    along=mid[:,0]*.8660254+mid[:,1]*.5
    side=-mid[:,0]*.5+mid[:,1]*.8660254
    height=(np.clip((along-187.76)/701.68,0,1)-1)*560
    stairs=(np.abs(mid[:,2]-height)<17)&(np.abs(side)<66)&(along>125)&(along<1004)
    flat=(np.ptp(V[tri][:,:,2],axis=1)<.25)
    emit('stepLight',[216,211,247],V,uv,tri[stairs&flat])
    vertical=V[tri[stairs&~flat]]
    assert len(vertical)>=52
    u=(-(vertical[:,:,0]+1356)*.5+(vertical[:,:,1]+504)*.8660254)/127+.50
    z=vertical[:,:,2]
    vmap=.015+.97*(z.max(1,keepdims=True)-z)/np.maximum(.3,np.ptp(z,axis=1,keepdims=True))
    stair_uv=np.stack([u,vmap],axis=2).reshape(-1,2)
    emit('stepRise',[245,245,247],vertical.reshape(-1,3),stair_uv,np.arange(len(stair_uv)).reshape(-1,3))
    tri=tri[~stairs]
   if len(tri)>55 and not isAlpha:
    norms=(no[tri].mean(axis=1)@matrix(rot).T)
    light=(norms@np.array([.22,.58,.7]))*.41+1.00
    if 'Pillar' in k:light+=.13
    if k=='SM_Wall03' and t=='T_Ceiling02_C':light=.84+.32*norms[:,2]
    level='Light_Event000' if event else 'Light_MainGame_Backup' if BAKE else (
     'Light_Search_Backup' if np.median(V[:,2]) < -100 else 'Light_Search')
    for col,drawing in lighting.batches(V,tri,norms,level,base,k,light):
     emit(t,col,V,uv,drawing,5 if event else 0)
   else:emit(t,base,V,uv,tri,5 if event else int(isAlpha))
 source=None
 # The game and exploration maps use different positions and widths
 # for the same three emitters. Let the original shelf geometry mask
 # the rectangular light boxes in the fixed game camera.
 source_level='Light_MainGame' if MATCH else 'Light_Search'
 lights=0
 for name,m,k,pos,rot,scl,mats in instances([source_level]):
  if k!='Plane' or 'bottlelight_Inst' not in mats:continue
  lights+=1
  x,y,z=pos
  if MATCH:
   assert np.allclose(rot,[0.,0.,90.])
   w,h=scl[0]*50,scl[1]*50
   V,uv,tri=quad(x-w,x+w,y,z-h,z+h)
   emit('backlight',[255,255,255],V,uv,tri)
   continue
  centre=abs(x)<50
  r=min(76 if centre else 31,scl[0]*50)
  x=0 if centre else x
  y=min(y,-449 if centre else -404)
  ztop=min(320 if centre else 305,z+scl[1]*50)
  btm=max(6,z-scl[1]*50)
  pos=[];tri=[];tex=[]
  for i in range(25):
   dx=i/12-1
   z=ztop-r*(1-math.sqrt(max(0,1-dx*dx)))
   pos.extend([[x+r*dx,y,btm],[x+r*dx,y,z]])
   tex.extend([[i/24,1],[i/24,(ztop-z)/(ztop-btm)]])
   if i:
    l=i*2;tri.extend([[l-2,l-1,l],[l-1,l,l+1]])
  emit('backlight',[255,255,255],np.array(pos),np.array(tex),np.array(tri))
 assert lights==3
 # Special images over their exported picture frames.
 for name,m,k,pos,rot,scl,mats in instances():
  if k!='Plane' or name!='InteractObject':continue
  t='T_'+mats[0][3:];V,uv,tri=quad(-50,50,0,-50,50)
  V=(V*np.array([scl[0],1,scl[1]]))@matrix((0,rot[1],0)).T+pos
  emit(t,[234,210,231],V,uv,tri,2+int(t[-3:])//10)
 parts.sort(key=lambda p:(p[0],p[1],p[2]))
 if interaction_map:
  # UE InteractObjectReward field 10 links the target actor to the static mesh.
  # Resolve the reference through the component instead of testing a mesh name
  # or guessing the matching instance from the object's position.
  level=mapfile('InteractObject')
  lookup={}
  for n,b in level.ex:
   if not n.startswith('BP_InteractObjectReward_C_'):continue
   ix=int(n.split('_')[-1])
   if ix not in (2,4,5,6,7,8,9,14,15,20,21,22):continue
   d=Read(b);att=attrs(d)
   assert att[:7]==[1,2,3,4,5,6,10]
   d.read(24);actor=d.num()
   name,props=level.ex[actor-1]
   assert name.startswith('StaticMeshActor_')
   v=Read(props);a=attrs(v);mesh=v.num()-1
   assert level.ex[mesh][0]=='StaticMeshComponent0',(n,name,a,mesh)
   assert mesh not in lookup
   lookup[mesh]=ix
  links=[]
  with (DEST/'world.bin').open('rb') as f:
   assert struct.unpack('<II',f.read(8))==(len(parts),sum(len(d[-1])for d in parts))
   for j,chunk in enumerate(parts):
    flags,t,c,nv,ni,x,y,z,r,dat=chunk
    assert f.read(36)==struct.pack('<IIIII4f',tag(t),c,nv,ni,flags,x,y,z,r),j
    assert dat==f.read(len(dat)),j
    key=related.get(id(chunk))
    if key in lookup:links.append((lookup[key],j,ni//3))
   assert not f.read(1)
  active=sorted(set(x for x,_,_ in links))
  print('Actor to geometry',[(x,sum(n for k,i,n in links if k==x))for x in active])
  assert set((2,4,5,6,7,8,9,14)).issubset(active)
  lines=['// UE interaction actor to world draw ranges. Generated by tools/world.py --interaction-map.',
         'struct RewardMesh{int point,index;};','static constexpr RewardMesh interactionMeshes[]={']
  for x,i,n in sorted(links):lines.append(' {%d,%d}, // %d triangles'%(x,i,n))
  lines.append('};')
  size=sum(len(parts[i][-1])for _,i,_ in links)
  lines.append('static constexpr unsigned interactionBytes=%d, interactionWorldCount=%d;'%(size,len(parts)))
  (ROOT/'src/interact.inc').write_text('\n'.join(lines)+'\n',encoding='utf8')
  return
 with (DEST/'world.bin').open('wb') as f:
  f.write(struct.pack('<II',len(parts),sum(len(d[-1]) for d in parts)))
  for flags,t,c,nv,ni,x,y,z,r,dat in parts:
   f.write(struct.pack('<IIIII4f',tag(t),c,nv,ni,flags,x,y,z,r))
   f.write(dat)
 if mesh_only:
  print(len(parts),'calls',sum(p[4]//3 for p in parts),'tris',stats.most_common(16))
  return
 write('materials',out,DEST)
 material_audit()
 print(len(parts),'calls',sum(p[4]//3 for p in parts),'tris',stats.most_common(10))
 print('GPU textures',sum(math.prod(struct.unpack_from('<HH',v))*4 for v in out.values())/1048576)
 ((DEST.parent if BAKE else WORK)/'materials.txt').write_text('\n'.join(sorted(out)))
if __name__=='__main__':main()
