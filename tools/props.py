"""Bake the game counter hardware from its 3D assets, in camera facing poses."""
from mesh import load
from art import texture,Image,WORK
import numpy as np
def render(key,texture_name,side,w,angle=0.,head=False):
 v,n,uv,parts=load(key)
 v=v.astype('float64')
 v[:,0]*=side
 v[:,1]*=side
 v[:,2]+=angle*v[:,1]
 scale=(w-4)/np.ptp(v[:,0]);h=int(np.ptp(v[:,2])*scale+6)
 x=(v[:,0]-v[:,0].min())*scale+2;y=(v[:,2].max()-v[:,2])*scale+2
 z=v[:,1]
 if head:
  # Project the skull and horns relative to the front of the wooden
  # frame. Keeping this depth term also separates the third eye from
  # the nose. Only a narrow strip is needed for the score camera.
  assert key=='SM_Board01' and side==-1
  depth_rel=z+2.04
  inv=84./(84.+depth_rel)
  x=(x-w*.5)*inv+w*.5+depth_rel*.29*w/304
  y=(y-h*.255)*inv+h*.255+depth_rel*.46*h/400
  y+=1.3
  h=round(h*.30)
 l=np.maximum(0,(n@np.array([.42,-.8*side,.56])))[:,None]
 out=np.zeros((h,w,4),dtype='uint8');depth=np.full((h,w),1e5)
 t=np.asarray(texture(texture_name).convert('RGB')).astype('float32')
 th,tw=t.shape[:2]
 for m,tris in parts:
  for i,j,k in tris:
   x0,x1,x2=x[i],x[j],x[k];y0,y1,y2=y[i],y[j],y[k]
   a,b=x1-x0,x2-x0;c,d=y1-y0,y2-y0
   det=a*d-b*c
   if abs(det)<.01:continue
   lo=int(min(x0,x1,x2));hi=int(max(x0,x1,x2))+1
   top=int(min(y0,y1,y2));bt=int(max(y0,y1,y2))+1
   if head:
    lo,hi=max(lo,0),min(hi,w)
    top,bt=max(top,0),min(bt,h)
    if lo>=hi or top>=bt:continue
   yy,xx=np.mgrid[top:bt,lo:hi]
   f=((xx-x0)*d-(yy-y0)*b)/det;g=((yy-y0)*a-(xx-x0)*c)/det
   r=1-f-g
   if head:
    r*=inv[i];f*=inv[j];g*=inv[k]
    total=r+f+g;r/=total;f/=total;g/=total
   dz=z[i]*r+z[j]*f+z[k]*g
   inside=(f>=-1e-5)&(g>=-1e-5)&(r>=-1e-5)&(dz<depth[top:bt,lo:hi])
   if not inside.any():continue
   xx=xx[inside];yy=yy[inside];depth[yy,xx]=dz[inside]
   wg=np.stack([r[inside],f[inside],g[inside]],axis=1)
   coord=(wg@uv[[i,j,k]])%1
   shade=.70+.55*(wg@l[[i,j,k]])
   sample=t[(coord[:,1]*th).astype(int),(coord[:,0]*tw).astype(int)]
   out[yy,xx,:3]=np.clip(sample*shade+4,0,255).astype('uint8');out[yy,xx,3]=255
 return Image.fromarray(out)
def build(side=1):
 return {'meter':render('SM_Board01','T_Board01_C',side,720,-.04),
 'meterHead':render('SM_Board01','T_Board01_C',-1,720,-.04,True),
 'meterRear':render('SM_Board01','T_Board01_C',-side,720,-.04),
 'tube':render('SM_BoardTube01','T_Board01_C',side,44),
 'rack':render('SM_ChainShelf01','T_ChainShelf01_C',side,540,-.14)}
if __name__=='__main__':
 for side in (-1,1):
  for key,im in build(side).items():
   im.thumbnail((330,640))
   im.save(WORK/f'{key}{side}.png')

