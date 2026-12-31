"""Build draw coverage from existing decoded alpha. Assets are not recut.
Rectangles cover every non-transparent texel plus bilinear guard texels.
An image is still drawn with a single submission, including the frame.
"""
from pathlib import Path
import struct,numpy as np,os
from validate_assets import entries,lz,ROOT
from bank import tag,write
from collections import defaultdict

def encode(ar):
 h,w,_=ar.shape
 return struct.pack('<HHI',w,h,0)+lz.compress(ar.astype('u1').tobytes(),store_size=False)
def decode(b):
 w,h,p=struct.unpack_from('<HHI',b)
 return np.frombuffer(lz.decompress(b[8:],4*w*h),np.uint8).reshape((h,w,4))
def pack(name,bank,items):
 # Rewrite via a separate path. Never modify a shared QA copy in place.
 alt=ROOT/'assets'/('_'+name+'.bin')
 assert not alt.exists()
 write('_'+name,items)
 for key,v in bank.items():assert v==items[key]
 os.replace(alt,ROOT/'assets'/(name+'.bin'))
def mip(tex,n):
 # Straight alpha with coverage-weighted RGB. The distant level uses
 # the same image, including fine ink and the original hair colour.
 h,w=tex.shape[:2];p=np.pad(tex,((0,-h%n),(0,-w%n),(0,0)),mode='edge')
 a=p.reshape((len(p)//n,n,p.shape[1]//n,n,4)).astype('u4')
 weight=a[:,:,:,:,3:]
 aa=weight.sum(axis=(1,3))
 rgb=(a[:,:,:,:,:3]*weight).sum(axis=(1,3))
 colour=np.where(aa>0,(rgb+aa//2)//np.maximum(aa,1),(a[:,:,:,:,:3].sum(axis=(1,3))+n*n//2)//(n*n))
 return np.concatenate([colour,(aa+n*n//2)//(n*n)],axis=2).astype('u1')
# Most of these masks are full-screen. Their clear centre (or, for a
# feathered glow, clear corners) is expensive enough to merit a separate
# set of bands even when the general sprite cutoff is not reached.
screen_masks=('focusEdge','stageEdge0','stageEdge1','stageEdge2','stageEdge3','vignette')
glow_masks=('soft','shadow')
panel_masks=('lookEdge','pcDrunkShade','tableEdge')
# Normalised 32x32 boundaries land exactly on panel pixels (30x17).
# Test the whole filtering footprint of a cell before dropping it.
def panel_bands(alpha):
 h,w=alpha.shape
 grid=32
 cells=np.zeros((grid,grid),bool)
 for y in range(grid):
  top=max(0,y*h//grid-2);bottom=((y+1)*h+grid-1)//grid+2
  for x in range(grid):
   left=max(0,x*w//grid-2);right=((x+1)*w+grid-1)//grid+2
   cells[y,x]=alpha[top:bottom,left:right].any()
 return fit_bands(cells,True,1)

def mask_bands(alpha,hole):
 h,w=alpha.shape
 a=np.pad(alpha>0,2)
 live=np.logical_or.reduce([a[dy:dy+h,dx:dx+w] for dy in range(5) for dx in range(5)])
 return fit_bands(live,hole,4)

def fit_bands(live,hole,step):
 h,w=live.shape
 # Each row group has a single visible interval or a single
 # transparent interval through the centre. Preserve the two-pixel guard.
 assert w%step==h%step==0
 rows=live.reshape(h//step,step,w).any(axis=1)
 count=len(rows)
 bands={}
 for start in range(count):
  span=np.zeros(w,bool)
  for end in range(start+1,count+1):
   span|=rows[end-1]
   y=start*step;bottom=end*step
   if hole:
    left=np.flatnonzero(span[:w//2]);right=np.flatnonzero(span[w//2:])
    lo=int(left[-1]+1)if len(left)else 0
    hi=int(right[0])+w//2 if len(right)else w
    bounds=[(0,lo),(hi,w)] if lo<hi else [(0,w)]
   else:
    lit=np.flatnonzero(span)
    bounds=[(int(lit[0]),int(lit[-1]+1))] if len(lit)else []
   rects=[(x,y,r,bottom)for x,r in bounds if r>x]
   bands[start,end]=sum((r-x)*(b-t) for x,t,r,b in rects),rects
 # Minimum textured area subject to a fixed small triangle budget.
 limit=12 if hole else 9
 best=[{} for _ in range(count+1)];best[0][0]=(0,[])
 for last in range(1,count+1):
  for start in range(last):
   cost,region=bands[start,last]
   for used,(prior,boxes)in best[start].items():
    n=used+len(region)
    if n<=limit and (n not in best[last] or cost+prior<best[last][n][0]):
     best[last][n]=cost+prior,boxes+region
 score,boxes=min(best[-1].values(),key=lambda p:p[0]+len(p[1])*w*h*.002)
 covered=np.zeros_like(live,dtype=np.uint8)
 for x,y,r,b in boxes:covered[y:b,x:r]+=1
 assert covered.max()==1 and covered[live].min()==1 and score==covered.sum()
 return boxes if score<w*h*.90 else []

def coverage(ar):
 return alpha_coverage(ar[:,:,3])

def alpha_coverage(alpha,pad=2,cost=175,cutoff=.69):
 h,w=alpha.shape
 a=alpha>0
 if a.all() or not a.any():return []
 a=np.pad(a,pad)
 # Allow for half-texel linear footprints on all four sides.
 mask=np.logical_or.reduce([a[dy:dy+h,dx:dx+w] for dy in range(pad*2+1) for dx in range(pad*2+1)])
 best=cutoff*w*h;result=[]
 for n in (1,4,8,12,16,24):
  strips=[]
  for j in range(n):
   y=j*h//n;end=(j+1)*h//n
   hit=np.where(mask[y:end,:].any(axis=0))[0]
   if not len(hit):continue
   start=hit[0]
   runs=[]
   for r in np.where(np.diff(hit)>w*.15)[0]:
    runs.append([start,hit[r]+1]);start=hit[r+1]
   runs.append([start,hit[-1]+1])
   for x,last in runs:
    for rect in reversed(strips):
     if rect[0]==x and rect[2]==last and rect[3]==y:
      rect[3]=end;break
    else:strips.append([x,y,last,end])
  score=sum((b-x)*(e-y)+max(cost,w*h*.004) for x,y,b,e in strips)
  if len(strips)<=20 and score<best:result=strips;best=score
 if not result:return []
 z=np.zeros((h,w),np.uint8)
 for x,y,b,e in result:z[y:e,x:b]+=1
 assert z.max()==1 and z[mask].min()==1
 return result
def sample(tex,u,v,repeat=False):
 h,w=tex.shape[:2]
 u,v=u*w-.5,v*h-.5
 i=np.floor(u).astype('i4');j=np.floor(v).astype('i4')
 fx=(u-i)[...,None];fy=(v-j)[...,None]
 def get(x,y):return tex[y%h,x%w] if repeat else tex[y.clip(0,h-1),x.clip(0,w-1)]
 return (get(i,j)*(1-fx)+get(i+1,j)*fx)*(1-fy)+(get(i,j+1)*(1-fx)+get(i+1,j+1)*fx)*fy

def combine(items):
 # The same five static layers as Game::aura, with the original tint
 # and orientation. Moving smoke, inebriation and pulses remain live.
 shade=decode(items['shade']);vignette=decode(items['vignette'])
 y,x=np.mgrid[1:544:2,1:960:2]
 for score in [0,1]:
  for red in [0,1]:
   colour=np.zeros(x.shape+(3,),np.float64);alpha=np.zeros(x.shape+(1,),np.float64)
   def add(tex,u,v,r,g,b,a):
    rgb=sample(tex,u,v)
    k=rgb[:,:,3:]*(a/65025)*((u>=0)&(u<=1)&(v>=0)&(v<=1))[:,:,None]
    colour[:]=colour*(1-k)+rgb[:,:,:3]*np.array([r,g,b])*(k/255)
    alpha[:]=k+alpha*(1-k)
   add(vignette,x/960,y/544,3,0,4,255)
   add(shade,.5+(y-272)/548,.5-(x-119)/240,1,0,6,214)
   add(shade,.5-(y-272)/548,.5+(x-(826 if score else 841))/(270 if score else 240),1,0,6,232 if score else 218)
   add(shade,x/960,1-y/114,0,0,0,98 if red else 218)
   add(shade,x/960,1+(y-544)/(66 if score else 122),0,0,0,135 if red else 155 if score else 203)
   rgb=np.divide(colour,np.maximum(alpha,1e-8))
   name='stageEdge'+str(score*2+red)
   items[name]=encode(np.rint(np.dstack((rgb,alpha*255))).clip(0,255))

 # At full focus the three original black masks never move. Keep the
 # independent layers while focus animates or the native preset is active.
 visibility=np.ones(x.shape,np.float64)
 for tex,u,v,level in ((vignette,x/960,y/544,248),
                       (shade,.5+(y-272)/548,.5-(x-145)/291,240),
                       (shade,.5-(y-272)/548,.5+(x-815)/291,240)):
  a=sample(tex,u,v)[:,:,3]*((u>=0)&(u<=1)&(v>=0)&(v<=1))
  visibility*=1-a*(level/65025)
 mask=np.zeros(x.shape+(4,),np.uint8)
 mask[:,:,3]=np.rint((1-visibility)*255).clip(0,255)
 items['focusEdge']=encode(mask)

def floors():
 # Re-sample the authored checker at the exact world-space UVs used by
 # litFloor. Use the same polygonal falloff and band strengths, without
 # uploading sets of ring vertices and uniforms every frame.
 labels=ROOT/'packaging/materials.txt'
 base=labels.read_text(encoding="utf-8").splitlines()
 extra=[s+k for s in ('counter_surface','counter_reveal','shelf','shelfPatch','shelfSoft','shelfSoftPatch') for k in ('','1','2','3')]
 names={tag(x):x for x in base+extra}
 bank={names[k]:b for k,b in entries('materials')};items=dict(bank)
 tex=decode(bank['T_Floor01_C'])
 src=(ROOT/'src/search_props.inc').read_text(encoding='utf8')
 def vec(key):
  import re
  values=re.search(r'Vec '+key+r'\{([^}]+)\}',src).group(1)
  return [float(s.strip('f ')) for s in values.split(',')]
 def uv(q):return q[0]*x+q[1]*y+q[2]
 for key,mult,inner,bands,n in [('frontPool',1,.02,9,512),('seatPool',1,.27,10,256),('rearPool',1.41,.50,24,512),('eventPool',1.17,.47,16,256)]:
  cx,cy,r=vec(key);r*=mult
  b,a=(np.mgrid[:n,:n]+.5)*(2/n)-1
  x,y=a*r+cx,b*r+cy
  ar=sample(tex,uv(vec('tileU')),uv(vec('tileV')),True)
  half=np.pi/24
  dist=np.hypot(a,b)*np.cos(np.arctan2(b,a)%(2*half)-half)/np.cos(half)
  k=np.maximum(0,np.floor((dist-inner)/(1-inner)*bands))
  t=((k+.22)/bands).clip(0,1)
  ar[:,:,3]*=(1-t*t*(3-2*t))
  name='lit'+key
  if name not in base:base.append(name)
  items[name]=encode(np.rint(ar).clip(0,255))
 pack('materials',bank,items)
 labels.write_text('\n'.join(base)+'\n',encoding='utf8')

def main():
 labels=ROOT/'packaging/art-names.txt'
 names={tag(x):x for x in labels.read_text(encoding='utf8').splitlines()}
 bank={names[k]:b for k,b in entries('art')}
 stand=decode(bank['stand1'])
 items=dict(bank)
 for n,name in [(2,'standHalf'),(3,'standFar')]:
  items[name]=encode(mip(stand,n))
  print(name,struct.unpack_from('<HH',items[name]))
 combine(items)
 pack('art',bank,items)
 labels.write_text('\n'.join(sorted(items))+'\n',encoding='utf8')
 emit_sprites(items,ROOT/'src/coverage.inc')
def emit_sprites(items,destination):
 # Art::prepareEdge bakes two ramps over stageEdge0 at load time.
 # Keep every sample either ramp could touch, regardless of opacity.
 # This synthetic entry belongs only to the coverage data.
 items=dict(items)
 edge=decode(items['stageEdge0']).copy()
 assert edge.shape==(272,480,4)
 key=2166136261
 for b in edge.tobytes():key=((key^b)*16777619)&0xffffffff
 edge[:102,:,3]=255
 edge[201:,:,3]=255
 items['tableEdge']=encode(edge)
 sprites=[];parts=[]
 for name in sorted(items,key=tag):
  if name not in screen_masks+glow_masks+panel_masks+('cutin','rack','vignette','lookScreen','drunkEdge','bottleAura','Player_WaitCheer0') and not name.startswith(('T_TRICKEFFECT_','smoke','T_EVENT_','Player_Cheer')):continue
  b=items[name];w,h,trim=struct.unpack_from('<HHI',b)
  if trim or w*h<50000:continue
  sprite=decode(b)
  grid=32 if name in panel_masks else 0
  if grid:strips=panel_bands(sprite[:,:,3])
  else:strips=mask_bands(sprite[:,:,3],name in screen_masks) if name in screen_masks+glow_masks else coverage(sprite)
  if not strips:continue
  ratio=sum((r-x)*(e-y) for x,y,r,e in strips)/(grid*grid or w*h)
  if not name.startswith('T_'):print(name,w,h,len(strips),'ratio',round(ratio,3))
  sprites.append(' {0x%08xu,%d,%d,%d,%d%s}, // %s'%(tag(name),w,h,len(parts),len(strips),','+str(grid) if grid else '',name))
  parts.extend(strips)
 out=['// Generated from sprite coverage by tools/fill.py.',
 'static constexpr u32 edgeSource=0x%08xu;'%key,
 'struct DrawSpan {u16 x,y,end,bottom;};',
 'struct DrawCoverage {u32 key;u16 w,h,begin,n,grid=0;};',
 'static constexpr DrawCoverage sparseImages[]={',*sprites,'};',
 'static constexpr DrawSpan sparseSpans[]={',*[' {%d,%d,%d,%d},'%tuple(p) for p in parts],'};']
 print('Filled',len(sprites),'images with',len(parts),'regions')
 destination.write_text('\n'.join(out)+'\n',encoding='utf8')
if __name__=='__main__':main();floors()
