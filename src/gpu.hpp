#pragma once
#include "base.hpp"
namespace pg {
struct Tex{
 int w=0,h=0;uintptr_t handle=0;u32 trim=0;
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
enum class Lens {None,Focus,Sip,Score};
void prepareLens();
#ifdef __vita__
struct FrameTrace {
 char magic[12]="PGST-GXM-16";
 u32 frame=0,screen=0,layer=0,phase=0,lens=0,stage=0,draws=0,used=0,artBytes=0,skips=0,error=0;
};
struct FrameCost {u32 renderWait,displayWait,draws,skips;};
FrameCost frameCost();
void attachTrace(volatile FrameTrace* record);
void markFrame(u32 frame,u32 screen,u32 layer,u32 phase,u32 bytes);
#endif
void wait();void begin(Lens mode=Lens::None);void finish();void present();
Tex* resolveLens();
void* arena(size_t n);
void releaseArena(void* ptr);
bool create(Tex& t,int w,int h,bool repeat=false);
void upload(Tex& t,const u8* rgba,int w,int h);
#ifdef __vita__
void uploadStrip(Tex& t,const u8* pixels,int firstRow,int rows);
#endif
void destroy(Tex& t);
void rect(float x,float y,float w,float h,u32 c);
// Additive passes use premultiplied texture colour and tint (ONE, ONE).
void additive(bool enabled);
void quad(Tex& t,float x,float y,float w,float h,u32 color,float angle,float sx,float sy,float sw,float sh);
void glyphs(Tex& t,const Vtx* v,int n,u32 color);
struct LensTap {float du,dv;u32 color;};
#ifdef __vita__
void lensGrid(Tex& t,Vtx* points,int nx,int ny,const LensTap* tap,int count);
#endif
void begin3D(const Camera& c);
void geometry(Tex& t,const Chunk& chunk,const Vtx* v,const u16* indices,const float* light=nullptr);
void end3D();
void capture(const char* name);
}
}

