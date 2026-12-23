"""Rebuild short interaction sight lines from the bar's static architecture."""
from mesh import *

def lines():
 # Two eye-level sections distinguish a wall from the passable counter lip.
 # Keep thin pillars. Ignore loose props and picture frames on the target wall.
 for name,m,k,pos,rot,scl,mats in instances():
  if name!='Env' or k not in ('SM_Wall01','SM_Wall03','SM_Partition01','SM_Pillar01','SM_Pillararch02','SM_Backroom01'):continue
  if pos[1]>900:continue
  v,no,uv,groups=load(k)
  V=v*scl@matrix(rot).T+pos
  for mat,indices in groups:
   t=V[indices]
   for z in (170.21,-402.21):
    for tri in t[(t[:,:,2].max(1)>z)&(t[:,:,2].min(1)<=z)]:
     section=[]
     for j in range(3):
      a,b=tri[j],tri[j-1]
      if (a[2]<=z)!=(b[2]<=z):
       section.append((a+(b-a)*((z-a[2])/(b[2]-a[2])))[:2])
     if len(section)==2:
      a,b=section
      dist=np.linalg.norm(a-b)
      if dist<.1:continue
      # Coalesce collinear cuts after grouping parallel faces by their
      # normal distance from the origin. No changes to the mesh or nav grid.
      t0=(a-b)/dist
      if t0[0]<-.001 or (abs(t0[0])<.001 and t0[1]<0):t0=-t0
      n=np.array([-t0[1],t0[0]])
      if max(a[0],b[0])< -850 and z>0:continue
      yield (int(z<0),*np.round(t0,4),round(float(a@n),1)),tuple(sorted([a@t0,b@t0]))

def run():
 groups={}
 for k,p in lines():groups.setdefault(k,[]).append(p)
 spans=[[],[]]
 for (zone,tx,ty,d),intervals in groups.items():
  def put(l,r):
   if r-l>1:spans[zone].append([tx*l-ty*d,ty*l+tx*d,tx*r-ty*d,ty*r+tx*d])
  l,r=sorted(intervals)[0]
  for a,b in sorted(intervals)[1:]:
   if a>r+.75:put(l,r);l,r=a,b
   else:r=max(b,r)
  put(l,r)
 out=['// Generated from Env walls and pillars by tools/barriers.py.',
      'struct SightLine{float ax,ay,bx,by;};','static constexpr SightLine sightLines[]={']
 for group in spans:
  for segment in group:out.append(' {'+','.join('%.2ff'%x for x in segment)+'},')
 out+=['};','static constexpr int bathroomStart=%d;'%len(spans[0])]
 (ROOT/'src/barriers.inc').write_text('\n'.join(out)+'\n',encoding='utf8')
 print('Interaction barriers',len(spans[0]),'upper and',len(spans[1]),'lower')
if __name__=='__main__':run()
