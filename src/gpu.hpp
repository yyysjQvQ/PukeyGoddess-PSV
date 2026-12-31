#pragma once
#include "base.hpp"
#include "device.hpp"
namespace pg {
struct FilmMask;
struct Tex{
 int w=0,h=0;uintptr_t handle=0;u32 trim=0,generation=0;
 #ifdef __vita__
 u32 residentBytes=0;
#endif
 inline static u32 uploads=0;
 bool solid=false;u8 handBorder=0;
 // A 960x540 hand frame covers the 960x544 panel. Include a spare
 // source texel all around the 64 px scissor for linear filtering.
 static constexpr int border=64,narrowBorder=32;
 static constexpr u8 scissor(int width){
  return width==border||width==narrowBorder?u8(width):0;
 }
 static bool coversBorder(const u8* p,int w,int h){
  if(!p||w!=960||h!=540)return false;
  constexpr int band=border+1;
  if(!opaquePixels(p,w*band)||!opaquePixels(p+(h-band)*w*4,w*band))return false;
  for(int row=band;row<h-band;++row){
   const auto* line=p+row*w*4;
   if(!opaquePixels(line,band)||!opaquePixels(line+4*(w-band),band))return false;
  }
  return true;
 }
 // A single partial texel, including a bilinear neighbour, disqualifies
 // the whole material. Examine the CPU source once before publishing it.
 static bool opaquePixels(const u8* p,size_t n){
  if(!p||!n||p[3]!=255)return false;
  size_t i=0;
  for(;i+8<=n;i+=8){
   const u8* a=p+i*4;
   if((a[3]&a[7]&a[11]&a[15]&a[19]&a[23]&a[27]&a[31])!=255)return false;
  }
  for(;i<n;i++)if(p[4*i+3]!=255)return false;
  return true;
 }
 // A single coloured texel, even one with alpha zero, can affect
 // bilinear filtering. Restrict masks to exact, constant RGB values.
 static bool constantRGB(const u8* p,size_t n,u8 value){
  if(!p||!n)return false;
  for(size_t i=0;i<n;++i,p+=4)if(p[0]!=value||p[1]!=value||p[2]!=value)return false;
  return true;
 }
 void modified(){generation=++uploads;solid=false;handBorder=0;}
#ifndef __vita__
 // Only the desktop test harness records submissions. The Vita texture
 // layout and its GPU data remain unchanged.
 u32 sourceID=0;char kind='M';
#endif
};
struct Vtx{float x,y,z,u,v;};
struct Chunk{u32 id,color,nv,ni,flags;Vec pos;float r;};
static_assert(sizeof(Chunk)==36 && sizeof(Vtx)==20,"Scene vertex layout");
namespace gpu{
bool init(bool visible);void shutdown();
#ifndef __vita__
struct Work {int width=W,height=H;u32 triangles=0,draws=0;double pixels=0;};
Work work();void framePixels(Bytes&);void measureSpans(const Vtx*,int);
#endif
// Keep existing numeric labels in old and new performance logs.
enum class Lens {None=0,Sip=2,Score=3,Scene=4};
struct Surface {int w,h;};
// Geometry detail no longer selects a smaller render target. Transition
// effects and any reusable table image have the same extent as scanout.
constexpr Surface surface(Quality){return {W,H};}
void prepareLens(Quality q=Quality::Native);
#ifdef __vita__
struct FrameTrace {
 char magic[12]="PGST-GXM-17";
 u32 frame=0,screen=0,layer=0,phase=0,lens=0,stage=0,draws=0,used=0,artBytes=0,skips=0,error=0;
};
struct FrameCost {u32 renderWait,displayWait,draws,skips;};
FrameCost frameCost();
u32 frameSerial();
#ifdef PGST_VIDEO_TEST
bool matchesFilm(Tex&,const Bytes&,int w,int h,int x0=0,int y0=0,int x1=-1,int y1=-1);
#endif
#if defined(PGST_PROBE)||defined(PGST_GXM_AUDIT)
u32 opaqueDraws();
u32 opaqueComposites();
#endif
Surface targetSize();
void attachTrace(volatile FrameTrace* record);
void markFrame(u32 frame,u32 screen,u32 layer,u32 phase,u32 bytes);
#endif
void wait();void begin(Lens mode=Lens::None,bool blackBase=false,const Tex* cover=nullptr);void finish();void present();
Tex* resolveLens(bool full=false);
void* arena(size_t n);
void releaseArena(void* ptr);
bool create(Tex& t,int w,int h,bool repeat=false,bool resident=false);
void upload(Tex& t,const u8* rgba,int w,int h);
// Tightly packed RGBA rows into a not-yet-published static texture.
bool uploadRegion(Tex&,const u8* pixels,int x,int y,int w,int h);
// Actual cropped rectangles, not the source animation canvas.
inline constexpr int filmSurfaceW=768,filmSurfaceH=544;
inline constexpr int filmCopyLimit=32;
struct FilmRect{int x0,y0,x1,y1;};
bool createAlpha(Tex& t,const u8* mask,int w,int h);
#ifdef __vita__
bool createMask(Tex& t,const u8* rgba,int w,int h,bool blackMask);
bool createLuma(Tex& t,const u8* rgba,int w,int h,bool withAlpha);
bool uploadRects(Tex&,const u8*,int w,int h,const FilmRect*,int count);
void uploadStrip(Tex& t,const u8* pixels,int firstRow,int rows);
#endif
void destroy(Tex& t);
void rect(float x,float y,float w,float h,u32 c);
struct Fill {float x,y,w,h;u32 color;};
void rectangles(const Fill* fills,int count);
// Additive passes use premultiplied texture colour and tint (ONE, ONE).
void additive(bool enabled);
// Only a table backdrop records draws. Each recorded image is immutable
// for the duration of this frame and is compared by upload generation.
// The old list never dereferences image memory or replays an old handle.
struct Quad {
 Tex texture;
 u32 color;
 float x,y,w,h,angle,sx,sy,sw,sh;
 u32 coverage=0;
 const FilmMask* film=nullptr;
 bool operator==(const Quad& q)const{
  return texture.generation==q.texture.generation&&texture.handle==q.texture.handle&&
   film==q.film&&coverage==q.coverage&&color==q.color&&x==q.x&&y==q.y&&w==q.w&&h==q.h&&angle==q.angle&&
   sx==q.sx&&sy==q.sy&&sw==q.sw&&sh==q.sh;
 }
};
inline vector<Quad>* captureLayer=nullptr;
// Set only for the table and HUD under an opaque hand frame.
inline u8 inset=0;
void handWindow(bool enable,u8 border=Tex::border);
inline bool aboveWindow(const Vtx* v,int n){
 for(int i=0;i<n;++i)if(!(v[i].y<Tex::border-1))return false;
 return n>0;
}
void submitQuad(Tex& t,float x,float y,float w,float h,u32 color,float angle,float sx,float sy,float sw,float sh);
inline void quad(Tex& t,float x,float y,float w,float h,u32 color,float angle,float sx,float sy,float sw,float sh){
 if(captureLayer)captureLayer->push_back({t,color,x,y,w,h,angle,sx,sy,sw,sh});
 else submitQuad(t,x,y,w,h,color,angle,sx,sy,sw,sh);
}
void glyphs(Tex& t,const Vtx* v,int n,u32 color);
// Repeated labels and full-screen alpha masks use the same vertices
// across many frames. Tints and textures are still bound on every draw.
// Never overwrite a slot referenced by the current frame, even across the
// scene resolve. present() advances the counter only after completion.
struct DrawStreams{
 static constexpr unsigned labels=256,films=labels+11,slots=films+16,capacity=24*6;
 static constexpr unsigned bytes=sizeof(Vtx)*capacity*slots;
 // Keep the same allocation. Five card descriptions have four contiguous
 // pages each, aligned so no short label or film can share these bytes.
 static constexpr unsigned widePages=4,wideCount=5,shortCount=labels-widePages*wideCount;
 static_assert(shortCount>=4&&shortCount%4==0&&shortCount<labels,"font cache sets");
 static constexpr unsigned limit(unsigned id){
  if(id<shortCount||id>=labels)return capacity;
  return (id-shortCount)%widePages?0:capacity*widePages;
 }
 Vtx* base=nullptr;
 struct Page{u32 frame=0;int count=0;bool high=false;};
 Page pages[slots]{};
 u32 frame=0;
#if !defined(__vita__) || defined(PGST_STRESS) || defined(PGST_GXM_AUDIT)
 u32 labelsHit=0,masksHit=0,filmsHit=0,saved=0,stores=0;
 void report()const{
  log("Vertex reuse: text=%u masks=%u stores=%u saved=%u films=%u",labelsHit,masksHit,stores,saved,filmsHit);
 }
#else
 void report()const{}
#endif
 bool owns(const Vtx* v,u32 n)const{
  const uintptr_t delta=uintptr_t(v)-uintptr_t(base);
  if(!base||n>capacity*widePages||delta>bytes-sizeof(Vtx)*n||(delta&3))return false;
  if(n<=capacity)return true;
  constexpr unsigned page=sizeof(Vtx)*capacity;
  return delta>=shortCount*page&&delta<labels*page&&(delta-shortCount*page)%(widePages*page)==0;
 }
#ifdef PGST_GXM_AUDIT
 // Rebuild each reused draw in the audit configuration and compare the
 // bytes against the actual, mapped GXM stream.
 void verify(unsigned id,const Vtx* original,int n)const{
  if(!base||id>=slots||n<=0||n>int(limit(id))||pages[id].count!=n||
     memcmp(base+id*capacity,original,n*sizeof(Vtx))){
   log("FAIL cached vertex mismatch at %u, count %d",id,n);std::abort();
  }
 }
#endif
 bool submit(Tex& t,unsigned id,u32 color,const Vtx* source=nullptr,int n=0){
  if(!base||id>=slots)return false;
  auto& page=pages[id];Vtx* p=base+id*capacity;
  if(source){
   if(n<=0||n>int(limit(id))||(page.count&&page.frame==frame))return false;
   memcpy(p,source,n*sizeof(Vtx));page.count=n;
   // Inspect the CPU input once. Never read a mapped vertex page back.
   page.high=id<labels&&aboveWindow(source,n);
#if !defined(__vita__) || defined(PGST_STRESS) || defined(PGST_GXM_AUDIT)
   ++stores;
#endif
  }else{
   if(!page.count)return false;
#if !defined(__vita__) || defined(PGST_STRESS) || defined(PGST_GXM_AUDIT)
   if(id<labels)++labelsHit;else if(id<films)++masksHit;else ++filmsHit;
   saved+=u32(page.count*sizeof(Vtx));
#endif
  }
  // Touch even a fully hidden label. Its companion glow needs a
  // different page and the next frame may reveal them both.
  page.frame=frame;
  if(inset==Tex::border&&page.high)return true;
#ifndef __vita__
  if(id>=labels)measureSpans(p,page.count);
#endif
  glyphs(t,p,page.count,color);return true;
 }
};
inline DrawStreams streams;

void begin3D(const Camera& c);
void geometry(Tex& t,const Chunk& chunk,const Vtx* v,const u16* indices,const float* light=nullptr);
void end3D();
void capture(const char* name);
}
}
