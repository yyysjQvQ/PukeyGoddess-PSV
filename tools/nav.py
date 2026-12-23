from mesh import *
from PIL import Image,ImageDraw
from scipy import ndimage
def bake():
 # Top-down cross sections of static level geometry in centimetres.
 width,height=1220,570
 grid=Image.new("L",(width,height));draw=ImageDraw.Draw(grid)
 def point(v):return (int((v[0]+1600)/2),int((v[1]+900)/2))
 for name,m,k,pos,rot,scl,mats in instances():
  if pos[1]>1000 or k not in paths or k.startswith('Bone') or m==228 and name=='Env' or (name=='InteractObject' and m==223):continue
  if 'Ceiling' in k or k=='Plane' or 'Stairs' in k or name.startswith(('Opening_','Light_','GamePlay')):continue
  try:v,no,uv,groups=load(k)
  except (ValueError,AssertionError):continue
  V=v*scl@matrix(rot).T+pos
  for mat,indices in groups:
   t=V[indices]
   for z in (50,113,159,-510,-451,-403):
    if V[:,2].max()<z or V[:,2].min()>z:continue
    for tri in t[(t[:,:,2].max(1)>z)&(t[:,:,2].min(1)<=z)]:
     points=[]
     for j in range(3):
      a,b=tri[j],tri[j-1]
      if (a[2]<=z)!=(b[2]<=z):points.append(point(a+(b-a)*((z-a[2])/(b[2]-a[2]))))
     if len(points)==2:draw.line(points,255,width=2)
 for a,b in [((-301,-344),(-217,-269)),((-1388,-548),(-1325,-461)),((-480,-30),(-411,80))]:
  draw.line([point(a),point(b)],255,3)
 grid.save(WORK/'sections.png')
 dist=ndimage.distance_transform_edt(np.asarray(grid)==0)
 mask=dist>8.5
 labels,n=ndimage.label(mask)
 print('Frame probes')
 for x,y in [(0,40),(-1417,-567),(-636,-457),(-421,-293),(-507,-540),(455,-12),(0,-246),(408,-328)]:
  i,j=point((x,y));print(x,y,labels[j,i],round(dist[j,i]*2),int((labels==labels[j,i]).sum()))
 Image.fromarray(np.uint8(mask)*180+np.uint8(grid)*0).save(WORK/'permitted.png')
 nav=np.zeros_like(labels,dtype=np.uint8)
 for room,where in enumerate([(0,40),(-1417,-567),(-636,-457)]):
  i,j=point(where)
  assert labels[j,i]>0
  nav[labels==labels[j,i]]=room+1
 (ROOT/'assets/nav.bin').write_bytes(nav.tobytes())
if __name__=='__main__':bake()

