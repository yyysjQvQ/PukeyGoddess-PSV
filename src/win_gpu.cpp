#ifndef __vita__
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <gl/GL.h>
#include <unordered_set>
#include "gpu.hpp"
namespace pg{
u64 micros(){LARGE_INTEGER t,r;QueryPerformanceFrequency(&r);QueryPerformanceCounter(&t);return (u64)(t.QuadPart*(1000000.0/r.QuadPart));}
void sleepUs(unsigned n){Sleep((n+999)/1000);}
namespace gpu{
static void drawn(const Tex&t){
 static const bool trace=getenv("PGST_REPORT_IDS")!=nullptr;
 if(!trace||!t.sourceID)return;
 static std::unordered_set<u64> seen;
 if(seen.insert((u64(t.kind)<<32)|t.sourceID).second)log("DrawID %c %08x",t.kind,t.sourceID);
}
static HDC dc; static HGLRC gl; HWND window=nullptr;
bool quitting=false;int clickX=-1,clickY=-1;
static LRESULT CALLBACK wnd(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CLOSE:quitting=true;return 0;
 case WM_LBUTTONDOWN:{
  RECT r;GetClientRect(h,&r);
  clickX=LOWORD(lp)*960/max(1,int(r.right));clickY=HIWORD(lp)*544/max(1,int(r.bottom));return 0;}
 case WM_ERASEBKGND:return 1;
 default: return DefWindowProcW(h,msg,wp,lp);
 }
}
bool init(bool visible){
 static Vtx memory[DrawStreams::capacity*DrawStreams::slots];
 streams={};streams.base=memory;
 WNDCLASSW c{}; c.style=CS_OWNDC;c.lpfnWndProc=wnd;c.hInstance=GetModuleHandleW(nullptr);c.hCursor=LoadCursor(nullptr,IDC_ARROW);c.lpszClassName=L"PukeyVitaPreview";
 RegisterClassW(&c);
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;RECT rect{0,0,W,H};AdjustWindowRect(&rect,style,FALSE);
 window=CreateWindowW(c.lpszClassName,L"酒鬼女神的酒诡   /   PS Vita  ·  960 × 544",style,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,c.hInstance,nullptr);
 if(!window)return false;
 dc=GetDC(window);PIXELFORMATDESCRIPTOR f{};f.nSize=sizeof(f);f.nVersion=1;f.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;f.iPixelType=PFD_TYPE_RGBA;f.cColorBits=32;f.cDepthBits=24;
 int fmt=ChoosePixelFormat(dc,&f);if(!SetPixelFormat(dc,fmt,&f))return false;
 gl=wglCreateContext(dc);if(!wglMakeCurrent(dc,gl))return false;
 if(visible)ShowWindow(window,SW_SHOW);
 glViewport(0,0,W,H);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
 glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
 glEnable(GL_TEXTURE_2D);glDisable(GL_CULL_FACE);glDisable(GL_DITHER);
 log("Host GL %s",glGetString(GL_RENDERER));return true;
}
static Tex lens;
static Lens pending=Lens::None;
static Work costs{};
void handWindow(bool enable,u8 border){
 inset=enable?Tex::scissor(border):0;
 if(!inset){glDisable(GL_SCISSOR_TEST);return;}
 const int b=inset;
 glScissor(b,b,W-2*b,H-2*b);glEnable(GL_SCISSOR_TEST);
}
Work work(){return costs;}
static void measure(float x,float y,float w,float h){
 auto extent=[](float a,float b,float lim){return max(0.f,min(lim,max(a,b))-max(0.f,min(a,b)));};
 const int b=inset;
 double px=extent(x-b,x+w-b,W-2*b)*extent(y-b,y+h-b,H-2*b);
 if(px==0)return;
 if(pending!=Lens::None)px*=double(costs.width*costs.height)/(W*H);
 costs.pixels+=px;costs.draws++;
}
void measureSpans(const Vtx* v,int n){
 auto old=costs.draws;
 for(int i=0;i<n;i+=6)measure(v[i].x,v[i].y,v[i+5].x-v[i].x,v[i+5].y-v[i].y);
 costs.draws=old;
}
void prepareLens(Quality q){
 auto size=surface(q);
 if(lens.handle&&lens.w==size.w&&lens.h==size.h)return;
 destroy(lens);
 if(!create(lens,size.w,size.h))return;
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,size.w,size.h,0,GL_RGB,GL_UNSIGNED_BYTE,nullptr);
}
void shutdown(){streams.report();streams={};destroy(lens);wglMakeCurrent(nullptr,nullptr);wglDeleteContext(gl);ReleaseDC(window,dc);DestroyWindow(window);}
void* arena(size_t n){return malloc(n);}
void releaseArena(void* ptr){free(ptr);}
void wait(){glFinish();}
void finish(){assert(pending==Lens::None);glFlush();}
void present(){SwapBuffers(dc);++streams.frame;}
void end3D(){
 glDisable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
 glDisableClientState(GL_VERTEX_ARRAY);glDisableClientState(GL_TEXTURE_COORD_ARRAY);
 glMatrixMode(GL_PROJECTION);glLoadIdentity();glOrtho(0,W,H,0,-1,1);
 glMatrixMode(GL_MODELVIEW);glLoadIdentity();
}
void begin(Lens mode,bool blackBase,const Tex* cover){
 costs=Work{};
 pending=lens.handle?mode:Lens::None;
 if(pending!=Lens::None){
  costs.width=lens.w;costs.height=lens.h;
  glViewport(0,0,costs.width,costs.height);
 }
 if(blackBase)glClearColor(0,0,0,1);else glClearColor(.055f,.025f,.055f,1);
 // On the host depth is not written by 2D sprites. Keep the depth
 // reset while testing that the opaque scene covers the entire panel.
 glClear(GL_DEPTH_BUFFER_BIT|((cover==&lens&&lens.handle&&pending==Lens::None)?0:GL_COLOR_BUFFER_BIT));
 end3D();
}
Tex* resolveLens(bool full){
 if(pending==Lens::None)return nullptr;
 glBindTexture(GL_TEXTURE_2D,GLuint(lens.handle));
 glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,costs.width,costs.height);
 glViewport(0,0,W,H);auto prior=costs;begin(Lens::None,false,full?&lens:nullptr);costs=prior;
 return &lens;
}
static void tint(u32 c){glColor4ub((u8)c,(u8)(c>>8),(u8)(c>>16),(u8)(c>>24));}
bool create(Tex& t,int w,int h,bool repeat,bool){
 GLuint n;glGenTextures(1,&n);t={w,h,n};glBindTexture(GL_TEXTURE_2D,n);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,repeat?GL_REPEAT:0x812F);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,repeat?GL_REPEAT:0x812F);
 glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
 return n!=0;
}
bool uploadRegion(Tex& t,const u8* pixels,int x,int y,int w,int h){
 if(!t.handle||!pixels||x<0||y<0||w<=0||h<=0||w>t.w||h>t.h||x>t.w-w||y>t.h-h)return false;
 glBindTexture(GL_TEXTURE_2D,GLuint(t.handle));
 glTexSubImage2D(GL_TEXTURE_2D,0,x,y,w,h,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
 if(glGetError()!=GL_NO_ERROR)return false;
 t.modified();return true;
}
void upload(Tex&t,const u8* bytes,int w,int h){
 glBindTexture(GL_TEXTURE_2D,GLuint(t.handle));
 t.modified();glTexSubImage2D(GL_TEXTURE_2D,0,0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,bytes);
}
bool createAlpha(Tex&t,const u8* mask,int w,int h){
 if(!mask||!create(t,w,h,false,true))return false;
 Bytes rgba(t.w*t.h*4,255);
 for(int i=0;i<t.w*t.h;++i)rgba[4*i+3]=mask[i];
 upload(t,rgba.data(),t.w,t.h);return true;
}
void destroy(Tex&t){GLuint n=GLuint(t.handle);if(n)glDeleteTextures(1,&n);t={};}
void rect(float x,float y,float w,float h,u32 c){
 measure(x,y,w,h);
 glDisable(GL_TEXTURE_2D);tint(c);glRectf(x,y,x+w,y+h);glEnable(GL_TEXTURE_2D);
}
void rectangles(const Fill* fills,int count){
 if(!fills||count<1||count>32)return;
 const auto prior=costs.draws;
 glDisable(GL_TEXTURE_2D);glBegin(GL_QUADS);
 for(int i=0;i<count;i++){
  const auto& f=fills[i];
  measure(f.x,f.y,f.w,f.h);
  tint(f.color);
  glVertex2f(f.x,f.y);glVertex2f(f.x+f.w,f.y);
  glVertex2f(f.x+f.w,f.y+f.h);glVertex2f(f.x,f.y+f.h);
 }
 glEnd();glEnable(GL_TEXTURE_2D);
 if(costs.draws>prior)costs.draws=prior+1;
}
void additive(bool enabled){glBlendFunc(enabled?GL_ONE:GL_SRC_ALPHA,enabled?GL_ONE:GL_ONE_MINUS_SRC_ALPHA);}
void submitQuad(Tex&t,float x,float y,float w,float h,u32 c,float a,float sx,float sy,float sw,float sh){
 if(c>>24)drawn(t);
 measure(x,y,w,h);
 glBindTexture(GL_TEXTURE_2D,GLuint(t.handle));tint(c);
 if(a!=0){glPushMatrix();glTranslatef(x+w*.5f,y+h*.5f,0);glRotatef(a/Deg,0,0,1);x=-w*.5f;y=-h*.5f;}
 glBegin(GL_QUADS);
 glTexCoord2f(sx/t.w,sy/t.h);glVertex2f(x,y);
 glTexCoord2f((sx+sw)/t.w,sy/t.h);glVertex2f(x+w,y);
 glTexCoord2f((sx+sw)/t.w,(sy+sh)/t.h);glVertex2f(x+w,y+h);
 glTexCoord2f(sx/t.w,(sy+sh)/t.h);glVertex2f(x,y+h);glEnd();
 if(a!=0)glPopMatrix();
}
void glyphs(Tex&t,const Vtx*v,int n,u32 c){
 if(inset==Tex::border&&!streams.owns(v,unsigned(n))&&aboveWindow(v,n))return;
 // The board, table and other perspective-mapped images use this path too.
 if(n>=3&&(c>>24))drawn(t);
 if(t.handle==lens.handle&&n>0){
  float top=v[0].y,bottom=top;for(int i=1;i<n;i++){top=min(top,v[i].y);bottom=max(bottom,v[i].y);}
  float l=v[0].x,r=l;for(int i=1;i<n;i++){l=min(l,v[i].x);r=max(r,v[i].x);}
  measure(l,top,r-l,bottom-top);
 }else costs.draws++;
 glBindTexture(GL_TEXTURE_2D,GLuint(t.handle));tint(c);
 glBegin(GL_TRIANGLES);for(int i=0;i<n;++i){glTexCoord2f(v[i].u,v[i].v);glVertex2f(v[i].x,v[i].y);}glEnd();
}

void begin3D(const Camera& c){
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
 glMatrixMode(GL_PROJECTION);glLoadMatrixf(c.m);glMatrixMode(GL_MODELVIEW);glLoadIdentity();
 glEnableClientState(GL_VERTEX_ARRAY);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
}
void geometry(Tex&t,const Chunk& part,const Vtx*v,const u16* indices,const float*light){
 if(part.color>>24)drawn(t);
 costs.draws++;costs.triangles+=part.ni/3;
 glDepthMask(part.flags==1?GL_FALSE:GL_TRUE);
 glBindTexture(GL_TEXTURE_2D,GLuint(t.handle));tint(part.color);
 if(light){
  // GL_COMBINE and GL_RGB_SCALE allow a gain greater than one on the fixed pipeline.
  glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,0x8570);
  glTexEnvi(GL_TEXTURE_ENV,0x8573,2);
  glColor4f(.5f*light[0],.5f*light[1],.5f*light[2],light[3]);
 }
 glVertexPointer(3,GL_FLOAT,sizeof(Vtx),v);glTexCoordPointer(2,GL_FLOAT,sizeof(Vtx),&v->u);glDrawElements(GL_TRIANGLES,part.ni,GL_UNSIGNED_SHORT,indices);
 if(light){
  glTexEnvi(GL_TEXTURE_ENV,0x8573,1);
  glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
 }
}
void framePixels(Bytes& pixels){
 pixels.resize(W*H*3);
 glReadBuffer(GL_BACK);glReadPixels(0,0,W,H,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
}
void capture(const char *name){
 Bytes pixels;framePixels(pixels);
 FILE *fp=fopen(name,"wb");if(!fp)return;fprintf(fp,"P6\n%d %d\n255\n",W,H);
 for(int j=H-1;j>=0;--j)fwrite(pixels.data()+j*W*3,1,W*3,fp);fclose(fp);
}
}
bool desktopInput(Input& in){
 MSG m;
 while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
 if(GetForegroundWindow()!=gpu::window)return !gpu::quitting;
 auto key=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
 // Keys feed the same raw Cross / Circle slots as the handheld.
 // Keep Enter and Z on the default confirm button after the swap.
 const int codes[]={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_ESCAPE,VK_RETURN,'X','C','Q','E',VK_TAB,VK_SPACE};
 for(int i=0;i<12;i++)if(key(codes[i]))in.held|=1u<<i;
 if(key('Z'))in.held|=Back;if(key(VK_BACK))in.held|=Ok;
 in.lx=float(key('D')-key('A'));in.ly=float(key('S')-key('W'));
 in.rx=float(key('L')-key('J'));in.ry=float(key('K')-key('I'));
 in.tx=gpu::clickX;in.ty=gpu::clickY;gpu::clickX=gpu::clickY=-1;return !gpu::quitting;
}
}
#endif
