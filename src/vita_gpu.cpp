#ifdef __vita__
#include "gpu.hpp"
#include <vitasdk.h>
#include <vita2d.h>
extern "C" {
extern float _vita2d_ortho_matrix[16];
extern SceGxmVertexProgram *_vita2d_textureVertexProgram;
extern SceGxmFragmentProgram *_vita2d_textureTintFragmentProgram,*_vita2d_textureFragmentProgram;
extern const SceGxmProgramParameter *_vita2d_textureWvpParam,*_vita2d_textureTintColorParam;
}
// The bundled vita2d finalizer passes its depth buffer to gpu_free twice.
// Suppress repeated UIDs only during finalization, when no blocks are allocated.
static bool finalizing=false;
extern "C" void __real_gpu_free(SceUID);
extern "C" void __wrap_gpu_free(SceUID uid){
 if(uid<=0)return;
 if(finalizing){
  static SceUID released[40];static unsigned count=0;
  for(unsigned i=0;i<count;i++)if(released[i]==uid)return;
  if(count<40)released[count++]=uid;
 }
 __real_gpu_free(uid);
}
#include "gxm_guard.inc"
namespace pg{
u64 micros(){return sceKernelGetProcessTimeWide();}
void sleepUs(unsigned n){sceKernelDelayThread(n);}
namespace gpu{
static SceUID meshBlock=-1;
static uintptr_t sceneBase=0;
static size_t sceneBytes=0;
static bool inScene(const void* ptr,size_t len){
 uintptr_t a=reinterpret_cast<uintptr_t>(ptr);
 return sceneBase&&a>=sceneBase&&len<=sceneBytes&&a-sceneBase<=sceneBytes-len;
}
static SceGxmContext* ctx=nullptr;
static bool depthWriting=false;
#if defined(PGST_PROBE)||defined(PGST_GXM_AUDIT)
static u32 solidDraws=0,compositeDraws=0,identityDraws=0;
static u32 plainImages=0,plainOpaque=0,hotMasks=0;
u32 opaqueDraws(){return solidDraws-compositeDraws;}
u32 opaqueComposites(){return compositeDraws;}
#endif
#include "solid.inc"
#include "fixed_colors.inc"
// Valid only within one uninterrupted run of textured 2D draws. Reset
// on every render pass, program change, blend change or resource teardown.
static struct SpriteBindings{
 uintptr_t texture=0;
 SceGxmFragmentProgram* program=nullptr;
 u32 color=0,generation=0;
 void reset(){texture=0;}
} sprite;
static vita2d_texture* tex(Tex&t){return reinterpret_cast<vita2d_texture*>(t.handle);}
u32 frameSerial(){return frames;}
#ifdef PGST_VIDEO_TEST
// Video checks never draw. Compare the strided upload itself on a hit,
// even when no CPU copy of the graded pixels was retained.
bool matchesFilm(Tex& t,const Bytes& expected,int w,int h,int x0,int y0,int x1,int y1){
 if(w<=0||h<=0||!t.handle||w>t.w||h>t.h||expected.size()!=size_t(w*h*4))return false;
 auto* src=static_cast<const u8*>(vita2d_texture_get_datap(tex(t)));
 int stride=vita2d_texture_get_stride(tex(t));
 if(!src||stride<w*4)return false;
 if(x1==-1)x1=w;
 if(y1==-1)y1=h;
 if(x0<0||y0<0||x1>w||y1>h||x0>=x1||y0>=y1)return false;
 for(int y=y0;y<y1;++y)
  if(memcmp(src+y*stride+x0*4,expected.data()+4*(y*w+x0),4*(x1-x0)))return false;
 return true;
}
#endif
static SceUID streamBlock=-1;
static void openStreams(){
 const unsigned size=(DrawStreams::bytes+4095u)&~4095u;
 void* p=nullptr;
 auto block=sceKernelAllocMemBlock("PGST.type",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,size,nullptr);
 if(block<0)return;
 if(sceKernelGetMemBlockBase(block,&p)<0||!p||sceGxmMapMemory(p,size,SCE_GXM_MEMORY_ATTRIB_READ)<0){
  sceKernelFreeMemBlock(block);return;
 }
 streamBlock=block;streams={};streams.base=static_cast<Vtx*>(p);
}
static void closeStreams(){
 streams.report();
 if(streamBlock>=0){
  checked("stream unmap",sceGxmUnmapMemory(streams.base));
  sceKernelFreeMemBlock(streamBlock);streamBlock=-1;
 }
 streams={};
}
bool init(bool){
 if(vita2d_init_advanced_with_msaa(poolSize,SCE_GXM_MULTISAMPLE_NONE)<=0)return false;
 ctx=vita2d_get_context();vita2d_set_clear_color(rgb(14,6,14));vita2d_set_vblank_wait(1);
 vita2d_texture_set_alloc_memblock_type(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE);
 solid.init();fixedData::init();openStreams();
 log("Solid material program %s",solid.pass?"available":"fallback");
 log("GXM fenced, pool=%u, GPU=%d MHz, xbar=%d MHz",poolSize,scePowerGetGpuClockFrequency(),scePowerGetGpuXbarClockFrequency());
 return ctx!=nullptr;
}
// libvita2d has three scanout buffers but a single scratch vertex pool.
// Finish the 3D/2D work before reusing its inputs. Keep at most one
// outstanding display callback, letting vblank overlap the frame limiter.
static bool queued=false;
static void drainDisplay(){
 if(!queued)return;
 stage(Stage::DisplayWait);
 const u64 stamp=micros();
 checked("display wait",sceGxmDisplayQueueFinish());
 displayWait+=u32(micros()-stamp);
 queued=false;
}
void wait(){vita2d_wait_rendering_done();drainDisplay();}
static void endAndWait(){
 notePass();stage(Stage::End);
 vita2d_end_drawing();
 stage(Stage::Finish);
 const u64 stamp=micros();
 vita2d_wait_rendering_done();
 renderWait+=u32(micros()-stamp);
}
static Tex lens;
static unsigned residentBytes=0,residentHigh=0;
static bool offscreen=false,opaqueSample=false;
Surface targetSize(){return lens.handle?Surface{lens.w,lens.h}:Surface{W,H};}
// The library helper does not initialise all cleanup fields before its
// early returns. Build this optional, replaceable target in stages so a
// failed depth allocation cannot release an uninitialised GPU block.
static vita2d_texture* createTarget(int w,int h){
 if((w%SCE_GXM_TILE_SIZEX)||(h%SCE_GXM_TILE_SIZEY))return nullptr;
 auto* t=vita2d_create_empty_texture(w,h);
 if(!t)return nullptr;
 t->gxm_rtgt=nullptr;t->depth_UID=0;t->palette_UID=0;
 auto fail=[&]()->vita2d_texture*{vita2d_free_texture(t);return nullptr;};
 void* pixels=vita2d_texture_get_datap(t);
 if(!pixels||sceGxmColorSurfaceInit(&t->gxm_sfc,SCE_GXM_COLOR_FORMAT_A8B8G8R8,
     SCE_GXM_COLOR_SURFACE_LINEAR,SCE_GXM_COLOR_SURFACE_SCALE_NONE,
     SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT,w,h,w,pixels)<0)return fail();
 const u32 bytes=(4*w*h+4095u)&~4095u;
 SceUID block=sceKernelAllocMemBlock("PGST.depth",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,bytes,nullptr);
 if(block<0)return fail();
 void* depth=nullptr;
 auto access=static_cast<SceGxmMemoryAttribFlags>(SCE_GXM_MEMORY_ATTRIB_READ|SCE_GXM_MEMORY_ATTRIB_WRITE);
 if(sceKernelGetMemBlockBase(block,&depth)<0||!depth||sceGxmMapMemory(depth,bytes,access)<0){
  sceKernelFreeMemBlock(block);return fail();
 }
 t->depth_UID=block; // Standard mapped allocation, now owned by vita2d_free_texture.
 if(sceGxmDepthStencilSurfaceInit(&t->gxm_sfd,SCE_GXM_DEPTH_STENCIL_FORMAT_S8D24,
     SCE_GXM_DEPTH_STENCIL_SURFACE_TILED,w,depth,nullptr)<0)return fail();
 SceGxmRenderTargetParams params{};
 params.width=w;params.height=h;params.scenesPerFrame=1;
 params.multisampleMode=SCE_GXM_MULTISAMPLE_NONE;params.driverMemBlock=-1;
 SceGxmRenderTarget* rt=nullptr;
 if(sceGxmCreateRenderTarget(&params,&rt)<0||!rt)return fail();
 t->gxm_rtgt=rt;
 return t;
}
void prepareLens(Quality q){
 solid.enabled=q==Quality::Fast;
 auto size=surface(q);
 if(lens.handle&&lens.w==size.w&&lens.h==size.h)return;
 SceKernelFreeMemorySizeInfo mem{};mem.size=sizeof(mem);
 if(sceKernelGetFreeMemorySize(&mem)<0||mem.size_user<12*1024*1024)return;
 // The colour target is sampled every active frame. Prefer dedicated
 // graphics memory but keep headroom and the existing user-memory path.
 bool dedicated=mem.size_cdram>=16*1024*1024;
 if(dedicated)vita2d_texture_set_alloc_memblock_type(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW);
 auto t=createTarget(size.w,size.h);
 if(dedicated)vita2d_texture_set_alloc_memblock_type(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE);
 if(!t&&dedicated){
  dedicated=false;t=createTarget(size.w,size.h);
 }
 if(!t){log("Scene target unavailable, keeping previous surface");return;}
 if(lens.handle){wait();destroy(lens);}
 lens={size.w,size.h,reinterpret_cast<uintptr_t>(t)};
 // Ignore destination alpha while sampling the resolved opaque scene.
 // RGB order stays BGR in memory. An unsupported swizzle retains the
 // previous alpha-only pass and the original format.
 opaqueSample=sceGxmTextureSetFormat(&t->gxm_tex,SCE_GXM_TEXTURE_FORMAT_X8U8U8U8_1BGR)>=0;
 vita2d_texture_set_filters(t,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR);
 sceGxmTextureSetUAddrMode(&t->gxm_tex,SCE_GXM_TEXTURE_ADDR_CLAMP);
 sceGxmTextureSetVAddrMode(&t->gxm_tex,SCE_GXM_TEXTURE_ADDR_CLAMP);
 log("Battle lens %dx%d, GXM render target, dedicated=%d opaque=%d",size.w,size.h,int(dedicated),int(opaqueSample));
}
void shutdown(){
 wait();
#ifdef PGST_GXM_AUDIT
 log("Solid material draws: %u",opaqueDraws());
 log("Opaque composite draws: %u",opaqueComposites());
 log("Identity composite draws: %u",identityDraws);
 log("Direct images: untinted=%u opaque=%u residentMasks=%u",plainImages,plainOpaque,hotMasks);
 log("GXM uniform reservations: vertex=%u fragment=%u",vertexUniforms,fragmentUniforms);
#endif
 log("Resident graphics memory peak=%u left=%u",residentHigh,residentBytes);log("GXM finished frames=%u passes=%u poolMax=%u skips=%u",frames,passes,highWater,skips);destroy(lens);closeStreams();fixedData::close();solid.close();finalizing=true;vita2d_fini();finalizing=false;}
void* arena(size_t n){
 n=(n+4095u)&~4095u;
 meshBlock=sceKernelAllocMemBlock("PGST.scene",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,n,nullptr);
 void* p=nullptr;
 if(meshBlock<0)return nullptr;
 if(sceKernelGetMemBlockBase(meshBlock,&p)<0||sceGxmMapMemory(p,n,SCE_GXM_MEMORY_ATTRIB_READ)<0){sceKernelFreeMemBlock(meshBlock);meshBlock=-1;return nullptr;}
 sceneBase=reinterpret_cast<uintptr_t>(p);sceneBytes=n;
 return p;
}
void releaseArena(void*p){
 if(p&&meshBlock>=0){sceneBase=0;sceneBytes=0;sceGxmUnmapMemory(p);sceKernelFreeMemBlock(meshBlock);meshBlock=-1;}
}
enum class Channels {RGBA,WhiteAlpha,BlackAlpha,Luma,LumaAlpha};
static bool createTexture(Tex&t,int w,int h,bool repeat,bool resident,Channels channels,bool mask=false){
 if(w<=0||h<=0||w>4096||h>4096)return false;
 // Let the six repeatedly sampled single-channel overlays share the
 // fixed texture budget. Keep the 24 MiB limit and 20 MiB reserve.
 // Dynamic movies and the general eviction cache stay in main RAM.
 // The choice is made by the render thread, never the decode workers.
 const u32 unit=256u<<10;
 const u32 bytes=(channels==Channels::RGBA?4u:channels==Channels::LumaAlpha?2u:1u)*((w+7)&~7u)*h;
 const auto format=channels==Channels::RGBA?SCE_GXM_TEXTURE_FORMAT_A8B8G8R8:
    channels==Channels::LumaAlpha?SCE_GXM_TEXTURE_FORMAT_U8U8_GRRR:
    channels==Channels::Luma?SCE_GXM_TEXTURE_FORMAT_U8_1RRR:
    channels==Channels::WhiteAlpha?SCE_GXM_TEXTURE_FORMAT_U8_R111:SCE_GXM_TEXTURE_FORMAT_U8_R000;
 const u32 storage=(bytes+unit-1)&~(unit-1);
 vita2d_texture* img=nullptr;
 bool dedicated=false;
 if((resident||repeat)&&(bytes>=unit||mask)&&residentBytes+storage<=24u*1024u*1024u){
  SceKernelFreeMemorySizeInfo mem{};mem.size=sizeof(mem);
  if(sceKernelGetFreeMemorySize(&mem)>=0&&mem.size_cdram>=int(storage)+(20<<20)){
   auto previous=vita2d_texture_get_alloc_memblock_type();
   vita2d_texture_set_alloc_memblock_type(SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW);
   img=vita2d_create_empty_texture_format(w,h,format);
   vita2d_texture_set_alloc_memblock_type(previous);
   dedicated=img!=nullptr;
  }
 }
 if(!img)img=vita2d_create_empty_texture_format(w,h,format);
 if(!img)return false;
 // Plain textures have no render target. Some vita2d versions leave these fields unset.
 img->gxm_rtgt=nullptr;img->depth_UID=0;img->palette_UID=0;
 if(!vita2d_texture_get_datap(img)||sceGxmTextureGetFormat(&img->gxm_tex)!=format||
    vita2d_texture_get_stride(img)*h!=bytes){
  vita2d_free_texture(img);return false;
 }
 t={w,h,reinterpret_cast<uintptr_t>(img)};
 if(dedicated){
  t.residentBytes=storage;residentBytes+=storage;
  residentHigh=max(residentHigh,residentBytes);
#if defined(PGST_PROBE)||defined(PGST_GXM_AUDIT)
  if(mask)++hotMasks;
#endif
 }
 vita2d_texture_set_filters(img,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR);
 SceGxmTextureAddrMode mode=repeat?SCE_GXM_TEXTURE_ADDR_REPEAT:SCE_GXM_TEXTURE_ADDR_CLAMP;
 sceGxmTextureSetUAddrMode(&img->gxm_tex,mode);sceGxmTextureSetVAddrMode(&img->gxm_tex,mode);
 return true;
}
bool create(Tex&t,int w,int h,bool repeat,bool resident){
 return createTexture(t,w,h,repeat,resident,Channels::RGBA);
}
// Update only the regions a masked film can sample, on the same retired
// slot used by the ordinary upload. Validate every extent before writing.
bool uploadRects(Tex& t,const u8* pixels,int w,int h,const FilmRect* rects,int count){
 if(!pixels||!rects||count<=0||count>filmCopyLimit||!t.handle||!t.generation||
    w<=0||h<=0||w>t.w||h>t.h||t.w!=filmSurfaceW||t.h!=filmSurfaceH)return false;
 auto* dst=static_cast<u8*>(vita2d_texture_get_datap(tex(t)));
 const int stride=vita2d_texture_get_stride(tex(t));
 if(!dst||stride!=4*t.w)return false;
 for(int i=0;i<count;++i){
  const auto& a=rects[i];
  if(a.x0<0||a.y0<0||a.x1>w||a.y1>h||a.x1<=a.x0||a.y1<=a.y0)return false;
 }
 t.modified();
 for(int i=0;i<count;++i){
  const auto& a=rects[i];
  const int bytes=4*(a.x1-a.x0),pitch=4*w;
  const u8* from=pixels+a.y0*pitch+4*a.x0;
  u8* to=dst+a.y0*stride+4*a.x0;
  if(bytes==pitch&&bytes==stride)memcpy(to,from,bytes*(a.y1-a.y0));
  else for(int y=0;y<a.y1-a.y0;++y)memcpy(to+y*stride,from+y*pitch,bytes);
 }
 return true;
}
bool uploadRegion(Tex& t,const u8* pixels,int x,int y,int w,int h){
 if(!t.handle||!pixels||x<0||y<0||w<=0||h<=0||w>t.w||h>t.h||x>t.w-w||y>t.h-h)return false;
 auto* dst=static_cast<u8*>(vita2d_texture_get_datap(tex(t)));
 const int stride=vita2d_texture_get_stride(tex(t));
 if(!dst||stride!=4*t.w)return false;
 for(int row=0;row<h;++row)memcpy(dst+(row+y)*stride+4*x,pixels+4*w*row,4*w);
 t.modified();return true;
}
void upload(Tex&t,const u8* b,int w,int h){
 if(!b||!t.handle||w<=0||h<=0||w>t.w||h>t.h){skip("upload extent");return;}
 auto dst=(u8*)vita2d_texture_get_datap(tex(t));int stride=vita2d_texture_get_stride(tex(t));
 if(!dst||stride<4*w){skip("upload stride");return;}
 t.modified();
 if(stride==4*w)memcpy(dst,b,4*w*h);
 else for(int i=0;i<h;i++)memcpy(dst+i*stride,b+4*i*w,4*w);
}
bool createMask(Tex&t,const u8* rgba,int w,int h,bool blackMask){
 if(w<=0||h<=0||w>2048||h>2048||!Tex::constantRGB(rgba,w*h,blackMask?0:255))return false;
 if(!createTexture(t,w,h,false,true,blackMask?Channels::BlackAlpha:Channels::WhiteAlpha,true))return false;
 // Keep the unpacked source intact. Write whole rows to GPU memory.
 auto* dst=static_cast<u8*>(vita2d_texture_get_datap(tex(t)));
 const int stride=vita2d_texture_get_stride(tex(t));
 u8 row[2048];
 t.modified();
 for(int y=0;y<h;++y,rgba+=4*w,dst+=stride){
  for(int x=0;x<w;++x)row[x]=rgba[4*x+3];
  memcpy(dst,row,w);
 }
 return true;
}
// Only drop duplicate channels. Key names alone do not prove that a
// bank has the expected colour model. A different atlas or unsupported
// stride returns to the RGBA upload with the source left untouched.
bool createLuma(Tex&t,const u8* rgba,int w,int h,bool withAlpha){
 if(!rgba||w<=0||w>512||h<=0||h>512)return false;
 for(int i=0;i<w*h;++i){
  auto* p=rgba+i*4;
  if(p[0]!=p[1]||p[0]!=p[2]||(!withAlpha&&p[3]!=255))return false;
 }
 if(!createTexture(t,w,h,false,false,withAlpha?Channels::LumaAlpha:Channels::Luma))return false;
 auto* dst=static_cast<u8*>(vita2d_texture_get_datap(tex(t)));
 const int stride=vita2d_texture_get_stride(tex(t));
 u8 row[512*2];
 t.modified();
 for(int y=0;y<h;++y,rgba+=4*w,dst+=stride){
  if(withAlpha){
   for(int x=0;x<w;++x){row[2*x]=rgba[4*x];row[2*x+1]=rgba[4*x+3];}
  }else for(int x=0;x<w;++x)row[x]=rgba[4*x];
  memcpy(dst,row,withAlpha?2*w:w);
 }
 return true;
}
bool createAlpha(Tex&t,const u8* mask,int w,int h){
 if(!mask)return false;
 // Glyphs are white with variable alpha. GXM's R111 swizzle maps the
 // stored byte to alpha and supplies three constants before tinting.
 // Keep the coverage byte, linear filter, UVs and vertex colours intact.
 if(createTexture(t,w,h,false,true,Channels::WhiteAlpha)){
  auto* dst=static_cast<u8*>(vita2d_texture_get_datap(tex(t)));
  const int stride=vita2d_texture_get_stride(tex(t));
  t.modified();
  if(stride==w)memcpy(dst,mask,w*h);
  else for(int y=0;y<h;y++)memcpy(dst+stride*y,mask+w*y,w);
  return true;
 }
 // If the driver rejects this storage use the original RGBA representation.
 if(!create(t,w,h,false,true))return false;
 auto* dst=static_cast<u8*>(vita2d_texture_get_datap(tex(t)));
 const int stride=vita2d_texture_get_stride(tex(t));
 t.modified();
 for(int y=0;y<h;y++){
  u32* row=reinterpret_cast<u32*>(dst+stride*y);
  for(int x=0;x<w;x++)row[x]=0x00ffffffu|(u32(*mask++)<<24);
 }
 return true;
}
void uploadStrip(Tex&t,const u8* pixels,int firstRow,int rows){
 if(!pixels||!t.handle||firstRow<0||rows<0||rows>t.h||firstRow>t.h-rows){skip("strip extent");return;}
 auto dst=(u8*)vita2d_texture_get_datap(tex(t));int stride=vita2d_texture_get_stride(tex(t));
 const int bytes=t.w*4;
 if(!dst||stride<bytes){skip("strip stride");return;}
 t.modified();dst+=firstRow*stride;pixels+=firstRow*bytes;
 if(stride==bytes)memcpy(dst,pixels,rows*bytes);
 else for(int i=0;i<rows;i++)memcpy(dst+i*stride,pixels+bytes*i,bytes);
}
void destroy(Tex&t){
 if(t.handle==sprite.texture)sprite.reset();
 if(t.handle){residentBytes-=t.residentBytes;vita2d_free_texture(tex(t));}
 t={};
}
#ifdef PGST_GXM_AUDIT
bool writesOpaque(const SceGxmFragmentProgram* p){return p&&(p==solid.pass||p==solid.copy.pass);}
#endif
static void clearViewport(const Tex* cover=nullptr){
 sprite.reset();
 sceGxmSetFrontDepthFunc(ctx,SCE_GXM_DEPTH_FUNC_ALWAYS);
 sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_ENABLED);
 float w=offscreen?float(lens.w):float(W),h=offscreen?float(lens.h):float(H);
 // Only the display pass can start with an opaque full-panel write.
 // Keep the regular colour/depth clear for 3D, fallback shaders, partial
 // score/sip effects and a small transient pool. A complete 2D pass
 // writes depth at every pixel, just as it did after a clear.
 const bool replace=!offscreen&&cover==&lens&&lens.handle&&opaqueSample&&
   solid.enabled&&solid.pass&&_vita2d_textureTintFragmentProgram==solid.regular&&
   vita2d_pool_free_space()>65536;
 if(!replace){
  sceGxmSetViewport(ctx,w*.5f,w*.5f,h*.5f,-h*.5f,1.f,0.f);
  vita2d_clear_screen();
 }
 w*=.5f;h*=.5f;
 sceGxmSetViewport(ctx,w,w,h,-h,.5f,.5f);
}
void begin(Lens mode,bool blackBase,const Tex* cover){
 // The previous scene has finished. The display callback owns only
 // its scanout buffer. Retire it at present() after preparing this frame.
 draws=renderWait=displayWait=0;
 offscreen=mode!=Lens::None&&lens.handle!=0;
 if(trace)trace->lens=offscreen?u32(mode):0;
 // Clear colour is a uniform of the existing clear draw. Its depth
 // write and the render and display barriers stay in the same order.
 vita2d_set_clear_color(blackBase?black:rgb(14,6,14));
 stage(Stage::Start);
 if(offscreen){
  vita2d_pool_reset();
  vita2d_start_drawing_advanced(tex(lens),0);
 }else vita2d_start_drawing();
 stage(Stage::Draw);
 clearViewport(cover);
}
Tex* resolveLens(bool full){
 if(!offscreen)return nullptr;
 // Set output alpha to 1 without modifying RGB after alpha-blended layers.
 // Both scenes share the same transient pool. Do not reset between them.
 if(!opaqueSample){additive(true);rect(0,0,W,H,black);additive(false);}
 // Finish writing the colour attachment before the next scene samples it.
 endAndWait();
 stage(Stage::Composite);
 vita2d_start_drawing_advanced(nullptr,0);
 offscreen=false;
 clearViewport(full?&lens:nullptr);
 return &lens;
}
void finish(){assert(!offscreen);endAndWait();}
void present(){
 drainDisplay();
 stage(Stage::Swap);
 vita2d_swap_buffers();
 queued=true;
 stage(Stage::Pace);noteSwap();++streams.frame;
}
void handWindow(bool enable,u8 border){
 // Both rectangles are exact multiples of 32 px. Keep the viewport and
 // depth range untouched. Restore the complete inclusive panel before
 // compositing the border, or ending a cached scene.
 const unsigned b=enable?Tex::scissor(border):0;
 sceGxmSetRegionClip(ctx,SCE_GXM_REGION_CLIP_OUTSIDE,b,b,W-1-b,H-1-b);
 inset=u8(b);
}
static bool outside(float x,float y,float w,float h){
 if(inset){
  const int b=inset;
  return (x<b-1&&x+w<b-1)||(x>W-b+1&&x+w>W-b+1)||(y<b-1&&y+h<b-1)||(y>H-b+1&&y+h>H-b+1);
 }
 return (x<=0&&x+w<=0)||(x>=W&&x+w>=W)||(y<=0&&y+h<=0)||(y>=H&&y+h>=H);
}
// Work in the same submission order and vertex format as libvita2d.
// Neighbouring sprites and text can share their program and orthographic
// transform. No vertices or uniforms are overwritten after a submission.
// Only the first, fully opaque sample of a completed X8 surface can
// discard the previous colour. All alpha and additive taps retain their
// current vita2d program. The solid program has the same shader inputs.
static SceGxmFragmentProgram* compositeProgram(const Tex& t,u32 color,bool quad){
 // Large images without a tint can use the same sampler without a
 // colour uniform. Retain the original blend for every alpha edge and
 // never change additive materials or the lens sampling path here.
 if(quad&&color==0xffffffffu&&t.handle!=lens.handle&&t.w*t.h>=65536&&
    solid.enabled&&solid.copy.pass&&_vita2d_textureFragmentProgram==solid.copy.regular&&
    _vita2d_textureTintFragmentProgram==solid.regular){
#if defined(PGST_PROBE)||defined(PGST_GXM_AUDIT)
  ++plainImages;plainOpaque+=t.solid;
#endif
  return t.solid?solid.copy.pass:solid.copy.regular;
 }
 if(offscreen||!opaqueSample||t.handle!=lens.handle||(color>>24)!=255)
  return _vita2d_textureTintFragmentProgram;
 auto* program=solid.select(true);
#if defined(PGST_PROBE)||defined(PGST_GXM_AUDIT)
 if(solid.pass&&program==solid.pass)++compositeDraws;
#endif
 // The first untinted, opaque copy uses vita2d's texture-only shader.
 // Both shaders sample the same image, texel coordinates and filters.
 if(color==0xffffffffu&&solid.pass&&program==solid.pass&&solid.copy.pass&&
    _vita2d_textureFragmentProgram==solid.copy.regular){
#if defined(PGST_PROBE)||defined(PGST_GXM_AUDIT)
  ++identityDraws;
#endif
  return solid.copy.pass;
 }
 return program;
}
static void spriteDraw(Tex& t,const Vtx* data,unsigned n,u32 color,SceGxmPrimitiveType mode,const u16* indices=nullptr){
 static_assert(sizeof(Vtx)==sizeof(vita2d_texture_vertex),"2D vertex layout");
 auto* program=compositeProgram(t,color,n==4&&mode==SCE_GXM_PRIMITIVE_TRIANGLE_STRIP);
 const bool rebind=!sprite.texture||sprite.program!=program;
 if(!sprite.texture){
  sceGxmSetVertexProgram(ctx,_vita2d_textureVertexProgram);
  sceGxmSetBackPolygonMode(ctx,SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
  fixedData::projection();
 }
 if(rebind){
  sceGxmSetFragmentProgram(ctx,program);sprite.program=program;
 }
 if(rebind||sprite.color!=color){
  if(program!=solid.copy.pass&&program!=solid.copy.regular)fixedData::tint(nullptr,color);
  sprite.color=color;
 }
 if(rebind||sprite.texture!=t.handle||sprite.generation!=t.generation){
  checked("sprite texture",sceGxmSetFragmentTexture(ctx,0,&tex(t)->gxm_tex));
  sprite.texture=t.handle;sprite.generation=t.generation;
 }
 checked("sprite stream",sceGxmSetVertexStream(ctx,0,data));
 sceGxmDraw(ctx,mode,SCE_GXM_INDEX_FORMAT_U16,indices?indices:vita2d_get_linear_indices(),n);
}
void rect(float x,float y,float w,float h,u32 c){
 if(outside(x,y,w,h)||!space(256))return;
 sprite.reset();vita2d_draw_rectangle(x,y,w,h,c);
}
// The action-button plate and border are nine ordered rectangles.
// Per-vertex colours preserve each original blend, including corners.
void rectangles(const Fill* fills,int count){
 if(!fills||count<1||count>32){skip("rectangle count");return;}
 const u32 bytes=count*6*sizeof(vita2d_color_vertex);
 if(!space(bytes+256))return;
 auto* data=static_cast<vita2d_color_vertex*>(vita2d_pool_memalign(bytes,4));
 if(!data){skip("rectangle array");return;}
 auto* v=data;
 for(int k=0;k<count;k++){
  const auto& f=fills[k];
  v[0]={f.x,f.y,.5f,f.color};v[1]={f.x+f.w,f.y,.5f,f.color};
  v[2]={f.x,f.y+f.h,.5f,f.color};v[3]=v[2];v[4]=v[1];
  v[5]={f.x+f.w,f.y+f.h,.5f,f.color};v+=6;
 }
 sprite.reset();
 vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLES,data,count*6);
}
void additive(bool enabled){
 sprite.reset();vita2d_set_blend_mode_add(enabled?1:0);
}
void submitQuad(Tex&t,float x,float y,float w,float h,u32 c,float a,float sx,float sy,float sw,float sh){
 if(!t.handle||sw==0||sh==0||(!a&&outside(x,y,w,h))||!space(256))return;
 auto* v=static_cast<Vtx*>(vita2d_pool_memalign(4*sizeof(Vtx),4));
 if(!v){skip("sprite allocation");return;}
 // Preserve the library's scale rounding, signed dimensions and pivot.
 float u0=sx/t.w,u1=(sx+sw)/t.w,v0=sy/t.h,v1=(sy+sh)/t.h;
 float dx=sw*(w/sw),dy=sh*(h/sh);
 float x0=x,y0=y,x1=x+dx,y1=y+dy;
 if(a!=0){x1=dx*.5f;y1=dy*.5f;x0=-x1;y0=-y1;}
 v[0]={x0,y0,.5f,u0,v0};v[1]={x1,y0,.5f,u1,v0};
 v[2]={x0,y1,.5f,u0,v1};v[3]={x1,y1,.5f,u1,v1};
 if(a!=0){
  float co=cosf(a),si=sinf(a);
  for(int k=0;k<4;k++){
   float px=v[k].x,py=v[k].y;
   v[k].x=px*co-py*si+(x+w*.5f);
   v[k].y=px*si+py*co+(y+h*.5f);
  }
 }
 spriteDraw(t,v,4,c,SCE_GXM_PRIMITIVE_TRIANGLE_STRIP);
}
void glyphs(Tex&t,const Vtx*v,int n,u32 c){
 if(n<=0)return;
 if(!v||!t.handle||n>65535||n%3){skip("glyph ranges");return;}
 if(streams.owns(v,unsigned(n))){
  spriteDraw(t,v,unsigned(n),c,SCE_GXM_PRIMITIVE_TRIANGLES);return;
 }
 if(inset==Tex::border&&aboveWindow(v,n))return;
 if(!space(n*sizeof(Vtx)+512))return;
 auto* tmp=static_cast<Vtx*>(vita2d_pool_memalign(n*sizeof(Vtx),4));
 if(!tmp){skip("glyph allocation");return;}
 memcpy(tmp,v,n*sizeof(Vtx));spriteDraw(t,tmp,unsigned(n),c,SCE_GXM_PRIMITIVE_TRIANGLES);
}

// Bind each material and constant colour once per consecutive run.
static uintptr_t boundTexture=0;
static float boundColor[4];
static SceGxmFragmentProgram* current3D=nullptr;
void begin3D(const Camera& c){
 sprite.reset();boundTexture=0;
 sceGxmSetFrontDepthFunc(ctx,SCE_GXM_DEPTH_FUNC_LESS_EQUAL);
 sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_ENABLED);
 depthWriting=true;
 sceGxmSetCullMode(ctx,SCE_GXM_CULL_NONE);
 sceGxmSetVertexProgram(ctx,_vita2d_textureVertexProgram);
 current3D=nullptr;
 void *uniform=nullptr;
 sceGxmReserveVertexDefaultUniformBuffer(ctx,&uniform);
 sceGxmSetUniformDataF(uniform,_vita2d_textureWvpParam,0,16,c.m);
}
void geometry(Tex&t,const Chunk& chunk,const Vtx*v,const u16*indices,const float*light){
 if(!t.handle||!v||!indices||!chunk.nv||chunk.nv>65535||!chunk.ni||chunk.ni%3||chunk.ni>1000000){
  skip("geometry ranges");return;
 }
 // Only mapped, aligned ranges may be passed to GXM directly. This also
 // covers temporary CPU billboards, the rim and odd triangle offsets.
 const u32 vb=chunk.nv*sizeof(Vtx),ib=chunk.ni*sizeof(u16);
 if(!inScene(v,vb)||(reinterpret_cast<uintptr_t>(v)&3u)){
  if(!space(vb+32))return;
  auto* dst=(Vtx*)vita2d_pool_memalign(vb,4);
  if(!dst){skip("vertex allocation");return;}
  memcpy(dst,v,vb);v=dst;
 }
 if(!inScene(indices,ib)||(reinterpret_cast<uintptr_t>(indices)&3u)){
  if(!space(ib+32))return;
  auto* ids=(u16*)vita2d_pool_memalign(ib,4);
  if(!ids){skip("index allocation");return;}
  memcpy(ids,indices,ib);indices=ids;
 }
 const bool depth=chunk.flags!=1;
 if(depth!=depthWriting){
  depthWriting=depth;
  sceGxmSetFrontDepthWriteEnable(ctx,depth?SCE_GXM_DEPTH_WRITE_ENABLED:SCE_GXM_DEPTH_WRITE_DISABLED);
 }
 float c[4];
 for(int i=0;i<4;i++)c[i]=light?light[i]:float((chunk.color>>(8*i))&255)/255.f;
 auto* program=solid.select(depth&&t.solid&&c[3]==1.f);
 if(current3D!=program){
  sceGxmSetFragmentProgram(ctx,program);current3D=program;
  boundTexture=0;
 }
 if(!boundTexture||memcmp(c,boundColor,sizeof(c))){
  fixedData::tint(c);
  memcpy(boundColor,c,sizeof(c));
 }
 if(boundTexture!=t.handle){
  checked("texture",sceGxmSetFragmentTexture(ctx,0,&tex(t)->gxm_tex));
  boundTexture=t.handle;
 }
 checked("vertex stream",sceGxmSetVertexStream(ctx,0,v));
 sceGxmDraw(ctx,SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_INDEX_FORMAT_U16,indices,chunk.ni);
}
void end3D(){
 sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_ENABLED);
 sceGxmSetFrontDepthFunc(ctx,SCE_GXM_DEPTH_FUNC_ALWAYS);
}
void capture(const char* name){
 // Test builds call this only after swapping a frame and waiting for GXM.
 wait();const u32* data=(const u32*)vita2d_get_current_fb();
 FILE* f=fopen(name,"wb");if(!f||!data){if(f)fclose(f);return;}
#if defined(PGST_PREVIEW) || defined(PGST_CHECK)
 // Capture runs have enough headroom for one packed RGB frame. Send it
 // in a single request instead of issuing hundreds of filesystem calls.
 static u8 ppm[15+W*H*3];
 static_assert(W==960&&H==544,"capture dimensions");
 memcpy(ppm,"P6\n960 544\n255\n",15);
 for(int i=0;i<W*H;++i){
  u32 c=data[i];u8* q=ppm+15+i*3;
  q[0]=u8(c);q[1]=u8(c>>8);q[2]=u8(c>>16);
 }
 if(fwrite(ppm,1,sizeof(ppm),f)!=sizeof(ppm))log("Partial capture %s",name);
#else
 fprintf(f,"P6\n%d %d\n255\n",W,H);u8 row[W*3];
 for(int y=0;y<H;y++){for(int x=0;x<W;x++){u32 c=data[y*W+x];row[x*3]=u8(c);row[x*3+1]=u8(c>>8);row[x*3+2]=u8(c>>16);}fwrite(row,1,sizeof(row),f);}
#endif
 fclose(f);
}
}
}
#endif
