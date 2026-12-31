// Test-only link wrappers, used by the gxmcheck build. Validate buffers
// actually submitted by the application and by its linked copy of vita2d.
#pragma once
#include "gxm_memory_test.hpp"
namespace pg::gpu { bool writesOpaque(const SceGxmFragmentProgram*); }
extern "C" {
extern SceGxmVertexProgram *_vita2d_textureVertexProgram,*_vita2d_colorVertexProgram;
int __real_sceGxmMapMemory(void*,SceSize,SceGxmMemoryAttribFlags);
int __real_sceGxmUnmapMemory(void*);
void __real_sceGxmSetVertexProgram(SceGxmContext*,const SceGxmVertexProgram*);
int __real_sceGxmSetFragmentDefaultUniformBuffer(SceGxmContext*,const void*);
int __real_sceGxmSetVertexDefaultUniformBuffer(SceGxmContext*,const void*);
int __real_sceGxmSetVertexStream(SceGxmContext*,unsigned,const void*);
void __real_sceGxmSetFragmentProgram(SceGxmContext*,const SceGxmFragmentProgram*);
int __real_sceGxmSetFragmentTexture(SceGxmContext*,unsigned,const SceGxmTexture*);
int pgstCheckedDraw(SceGxmContext*,SceGxmPrimitiveType,SceGxmIndexFormat,const void*,unsigned);
int __real_sceGxmTerminate();
}
namespace gpucheck {
static_assert(SCE_GXM_MEMORY_ATTRIB_READ==1);
static Memory memory;
static unsigned maps,unmaps,peak,drawCount,textured,clears,colours,programs,textures;
static uint64_t indices;
static unsigned whiteBindings,blackBindings,grainBindings,smokeBindings;
struct Bound {
 uint32_t base=0,bytes=0,id=0;
 void bind(const void* ptr,unsigned length){
  base=uint32_t(uintptr_t(ptr));
  id=memory.binding(base);
  bytes=length;
 }
 bool read(unsigned length)const{
  return id&&memory.read(base,length,barriers,id);
 }
};
static Bound texture,stream;
static unsigned projections,tints;
static unsigned verifiedFills,lastPass=~0u;
static bool isScene=false;
static const SceGxmFragmentProgram* fragment=nullptr;
static const SceGxmVertexProgram* program;
static void check(bool valid,const char* op){
 if(valid)return;
 pg::log("GPU memory error %s, frame=%u passes=%u draws=%u maps=%u pending=%u",op,flips,barriers,drawCount,memory.size(),unsigned(pending));
 sceKernelExitProcess(32);
}
}
extern "C" {
int __wrap_sceGxmMapMemory(void* p,SceSize size,SceGxmMemoryAttribFlags flags){
 using namespace gpucheck;
 int rc=__real_sceGxmMapMemory(p,size,flags);
 if(rc>=0){
  check(memory.map(uint32_t(uintptr_t(p)),size,unsigned(flags)),"overlapping or invalid mapping");
  ++maps;if(memory.size()>peak)peak=memory.size();
 }
 return rc;
}
int __wrap_sceGxmUnmapMemory(void* p){
 using namespace gpucheck;
 check(memory.unmap(uint32_t(uintptr_t(p)),barriers),"unmapped while referenced or missing");
 int rc=__real_sceGxmUnmapMemory(p);
 check(rc>=0,"unmap failed");
 ++unmaps;return rc;
}
void __wrap_sceGxmSetVertexProgram(SceGxmContext*c,const SceGxmVertexProgram*vp){
 ++gpucheck::programs;
 gpucheck::program=vp;
 __real_sceGxmSetVertexProgram(c,vp);
}
int __wrap_sceGxmSetFragmentDefaultUniformBuffer(SceGxmContext* c,const void* p){
 using namespace gpucheck;
 check(drawing&&!pending&&p&&!(uintptr_t(p)&63)&&memory.read(uint32_t(uintptr_t(p)),64,barriers),"tint storage");
 int rc=__real_sceGxmSetFragmentDefaultUniformBuffer(c,p);
 if(rc>=0)++tints;
 return rc;
}
int __wrap_sceGxmSetVertexDefaultUniformBuffer(SceGxmContext* c,const void* p){
 using namespace gpucheck;
 check(drawing&&!pending&&p&&!(uintptr_t(p)&63)&&memory.read(uint32_t(uintptr_t(p)),256,barriers),"projection storage");
 int rc=__real_sceGxmSetVertexDefaultUniformBuffer(c,p);
 if(rc>=0)++projections;
 return rc;
}
int __wrap_sceGxmSetVertexStream(SceGxmContext* c,unsigned n,const void* ptr){
 using namespace gpucheck;
 check(n==0&&ptr,"unexpected stream");
 stream.bind(ptr,0);
 return __real_sceGxmSetVertexStream(c,n,ptr);
}
void __wrap_sceGxmSetFragmentProgram(SceGxmContext* c,const SceGxmFragmentProgram* p){
 gpucheck::fragment=p;__real_sceGxmSetFragmentProgram(c,p);
}
int __wrap_sceGxmSetFragmentTexture(SceGxmContext* c,unsigned n,const SceGxmTexture* t){
 using namespace gpucheck;
 ++textures;
 check(n==0&&t,"unexpected texture");
 const unsigned w=sceGxmTextureGetWidth(t),h=sceGxmTextureGetHeight(t);
 check(w&&w<=4096&&h&&h<=4096,"texture dimensions");
 const auto format=sceGxmTextureGetFormat(t);
 const bool light=format==SCE_GXM_TEXTURE_FORMAT_U8_R111&&w<=2048&&h<=2048;
 const bool dark=format==SCE_GXM_TEXTURE_FORMAT_U8_R000&&w==480&&h==272;
 if(light&&((w==256&&h==256)||(w==480&&h==270)))++whiteBindings;
 if(dark)++blackBindings;
 const bool grain=format==SCE_GXM_TEXTURE_FORMAT_U8_1RRR&&w==256&&h==256;
 const bool smoke=format==SCE_GXM_TEXTURE_FORMAT_U8U8_GRRR&&w==480&&h==270;
 if(grain)++grainBindings;
 if(smoke)++smokeBindings;
 bool opaqueLens=format==SCE_GXM_TEXTURE_FORMAT_X8U8U8U8_1BGR&&(w==pg::W&&h==pg::H);
 check((light||dark||grain||smoke||opaqueLens||format==SCE_GXM_TEXTURE_FORMAT_A8B8G8R8)&&sceGxmTextureGetType(t)==SCE_GXM_TEXTURE_LINEAR,"texture format");
 isScene=opaqueLens;
 texture.bind(sceGxmTextureGetData(t),((w+7u)&~7u)*h*((light||dark||grain)?1u:smoke?2u:4u));
 return __real_sceGxmSetFragmentTexture(c,n,t);
}
int __wrap_sceGxmDraw(SceGxmContext* c,SceGxmPrimitiveType p,SceGxmIndexFormat fmt,const void* src,unsigned n){
 using namespace gpucheck;
 check(drawing&&!pending&&program,"outside scene");
 check(n&&n<=1000000u&&fmt==SCE_GXM_INDEX_FORMAT_U16,"index format");
 check(!(uintptr_t(src)&3)&&memory.read(uint32_t(uintptr_t(src)),n*2,barriers),"index storage");
 unsigned last=0;
 auto data=static_cast<const uint16_t*>(src);
 for(unsigned i=0;i<n;++i)if(data[i]>last)last=data[i];
 unsigned stride;
 if(program==_vita2d_textureVertexProgram){
  check(texture.read(texture.bytes),"texture storage");
  stride=sizeof(vita2d_texture_vertex);++textured;
 }else if(program==_vita2d_colorVertexProgram){
  stride=sizeof(vita2d_color_vertex);++colours;
 }else{
  check(n==3,"unexpected vertex program");
  stride=sizeof(vita2d_clear_vertex);++clears;
 }
 check(!(stream.base&3)&&stream.read((last+1)*stride),"vertex storage");
 // Inspect the actual mapped vertex and index streams submitted at
 // the start of a scene without a clear triangle. A partial image, a
 // translucent shader or a misplaced corner must fail the audit.
 if(ends!=lastPass){
  lastPass=ends;
  if(program==_vita2d_textureVertexProgram){
   check(isScene&&pg::gpu::writesOpaque(fragment),"first image is not opaque");
   const auto* vertices=reinterpret_cast<const pg::Vtx*>(uintptr_t(stream.base));
   auto point=[&](unsigned i,float x,float y){
    check(i<=last&&fabsf(vertices[i].x-x)<.001f&&fabsf(vertices[i].y-y)<.001f,"incomplete viewport");
   };
   check(n==4&&p==SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,"full-resolution colour copy");
   point(data[0],0,0);point(data[1],pg::W,0);
   point(data[2],0,pg::H);point(data[3],pg::W,pg::H);
   ++verifiedFills;
  }else check(program!=_vita2d_colorVertexProgram&&n==3,"unexpected first draw");
 }
 ++drawCount;indices+=n;
 return pgstCheckedDraw(c,p,fmt,src,n);
}
int __wrap_sceGxmTerminate(){
 using namespace gpucheck;
 const bool ranges=gxmRangeSelfTest();
 const bool order=pgstValidateOrder(7104);
 pg::log("GXM immutable bindings: projection=%u tint=%u",projections,tints);
 pg::log("GPU bindings: vertex_program=%u texture=%u",programs,textures);
 pg::log("Overlay bindings: white=%u black=%u",whiteBindings,blackBindings);
 check(whiteBindings&&blackBindings,"missing overlay formats");
 pg::log("Atmosphere bindings: grain=%u smoke=%u",grainBindings,smokeBindings);
 check(grainBindings&&smokeBindings,"missing battle overlays");
 pg::log("GPU memory: maps=%u unmaps=%u live=%u peak=%u draws=%u texture=%u color=%u clear=%u indices=%llu",maps,unmaps,memory.size(),peak,drawCount,textured,colours,clears,(unsigned long long)indices);
 pg::log("Verified full-screen replacements: %u",verifiedFills);
 check(ranges&&order&&maps&&maps==unmaps&&!memory.size()&&drawCount==textured+colours+clears&&textured&&colours&&clears+verifiedFills==ends&&indices,"audit result");
 const int rc=__real_sceGxmTerminate();
 check(rc>=0,"terminate failed");
 pg::log("GPU bounds and lifetime: PASS");return rc;
}
}
