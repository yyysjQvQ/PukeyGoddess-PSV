// Make a high-resolution projective cache from the bar's actual geometry.
// The far rack and its painting can also be projected separately. Omit the
// foreground in that pass so moving shots preserve the counter's parallax.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <gl/GL.h>
#include "render.hpp"
using namespace pg;

// A depth-based contact shadow is baked into the stationary furniture only.
// Reconstruct positions in centimetres before taking the horizon samples.
static void lighting(Bytes&out,const vector<float>&depth,const Camera& cam,int w,int h,float sx,float sy){
 vector<Vec> pos(w*h);
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  const float a=2600.f/(2600.f-3.5f);
  float z=3.5f*a/(a-(2*depth[y*w+x]-1));
  pos[y*w+x]=cam.pos+(cam.dir+cam.right*((2.f*(x+.5f)/w-1)*sx)+cam.up*((1-2.f*(y+.5f)/h)*sy))*z;
 }
 static constexpr int directions=16,taps=8;
 int dx[directions][taps],dy[directions][taps];
 for(int i=0;i<directions;i++)for(int j=0;j<taps;j++){
  float theta=2*Pi*i/directions;
  float r=2.f*powf(1.74f,float(j));dx[i][j]=int(roundf(cosf(theta)*r));dy[i][j]=int(roundf(sinf(theta)*r));
 }
 for(int y=1;y<h-1;y++)for(int x=1;x<w-1;x++){
  int n=y*w+x;Vec p=pos[n];
  if(p.y< -1300||p.z<60)continue;
  auto deriv=[&](int k){
   Vec l=p-pos[n-k],r=pos[n+k]-p;
   return l.dot(l)<r.dot(r)?l:r;
  };
  Vec u=deriv(1),v=deriv(w);
  Vec normal={u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
  float length=normal.norm();if(length<1.e-6f)continue;
  normal=normal*((normal.dot(cam.pos-p)<0?-1.f:1.f)/length);
  float occlusion=0;
  for(int i=0;i<directions;i++){
   float horizon=0;
   for(int j=0;j<taps;j++){
    int a=x+dx[i][j],b=y+dy[i][j];
    if(a<0||b<0||a>=w||b>=h)break;
    Vec r=pos[b*w+a]-p;
    float sq=r.dot(r);
    if(sq<=.003f||sq>784)continue;
    float dot=normal.dot(r);
    if(dot>0)horizon=max(horizon,(dot/sqrtf(sq)-.072f)*(1.f-sq/784.f));
   }
   occlusion+=horizon;
  }
  float lit=1-.86f*occlusion/directions;
  float warm=0;
  for(Vec source:{Vec{-102,-148,131},Vec{68,-129,131}}){
   Vec r=source-p;
   warm+=max(0.f,normal.dot(r)/max(.01f,r.norm()))*440.f/(300.f+r.dot(r));
  }
  for(int k=0;k<3;k++){
   constexpr float wax[]={.55f,.29f,.08f};
   out[n*3+k]=u8(clamp(int(out[n*3+k]*lit*(1+warm*wax[k])+.5f),0,255));
  }
 }
}
int main(int argc,char**argv){
 bool shelf=argc>1&&strcmp(argv[1],"--shelf")==0;
 if(!gpu::init(false))return 1;
 World w;
 if(!w.load())return 2;
 if(shelf)for(auto& i:w.items)if(World::onCounter(i.head))i.head.flags=5;
 const int width=1600,height=1200,samples=3;
 const int fullW=width*samples,fullH=height*samples;
 const float sx=1.092f,sy=.819f;
 Bytes rgb(fullW*fullH*3),tile(W*H*3),small(width*height*3);
 vector<float> z(width*height),tz(W*H);
 Camera cam;
 cam.set({0,shelf?40.f:-20.f,170},-90,-12.2f,2.f*atanf(sx)/Deg);
 for(int j=1;j<16;j+=4)cam.m[j]*=float(H)*sx/(W*sy);
 cam.focal=.5f*H/sy; // generous CPU frustum for this taller render
 glReadBuffer(GL_BACK);
 glPixelStorei(GL_PACK_ALIGNMENT,1);
 for(int art=0;art<=3;art+=3){
  for(int oy=0;oy<fullH;oy+=H)for(int ox=0;ox<fullW;ox+=W){
   int tx=min(W,fullW-ox),ty=min(H,fullH-oy);
   glViewport(-ox,-oy,fullW,fullH);
   gpu::begin();w.draw(cam,art);gpu::finish();
   glReadPixels(0,0,tx,ty,GL_RGB,GL_UNSIGNED_BYTE,tile.data());
   glReadPixels(0,0,tx,ty,GL_DEPTH_COMPONENT,GL_FLOAT,tz.data());
   if(glGetError()!=GL_NO_ERROR)return 3;
   for(int j=0;j<ty;j++)if((oy+j)%samples==1)for(int i=0;i<tx;i++)if((ox+i)%samples==1)
    z[(height-1-(oy+j)/samples)*width+(ox+i)/samples]=tz[j*tx+i];
   for(int r=0;r<ty;r++)memcpy(rgb.data()+((fullH-1-oy-r)*fullW+ox)*3,tile.data()+r*tx*3,tx*3);
  }
  for(int y=0;y<height;y++)for(int x=0;x<width;x++)for(int c=0;c<3;c++){
   int sum=0;
   for(int j=0;j<samples;j++)for(int k=0;k<samples;k++)sum+=rgb[((y*samples+j)*fullW+x*samples+k)*3+c];
   small[(y*width+x)*3+c]=(sum+samples*samples/2)/(samples*samples);
  }
  lighting(small,z,cam,width,height,sx,sy);
  FILE* f=fopen(fmt(shelf?"build/shelf%d.ppm":"build/counter%d.ppm",art).c_str(),"wb");
  if(!f)return 4;
  fprintf(f,"P6\n%d %d\n255\n",width,height);
  if(fwrite(small.data(),1,small.size(),f)!=small.size())return 5;
  fclose(f);
 }
 if(!shelf)for(int tilt:{0,1}){
  cam.set({0,-20,170},-90,tilt?-20.6f:-3.1f,81.f);
  glViewport(0,0,W,H);gpu::begin();w.draw(cam,0);gpu::finish();
  gpu::capture(fmt("build/reference%d.ppm",tilt).c_str());
  log("Reference %d: calls %d, triangles %d",tilt,w.calls,w.tris);
 }
 w.close();gpu::shutdown();return 0;
}
