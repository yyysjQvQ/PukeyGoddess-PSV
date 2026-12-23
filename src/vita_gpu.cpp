#ifdef __vita__
#include "gpu.hpp"
#include <vitasdk.h>
#include <vita2d.h>
extern "C" {
extern float _vita2d_ortho_matrix[16];
extern SceGxmVertexProgram *_vita2d_textureVertexProgram;
extern SceGxmFragmentProgram *_vita2d_textureTintFragmentProgram;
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
static vita2d_texture* tex(Tex&t){return reinterpret_cast<vita2d_texture*>(t.handle);}
bool init(bool){
 if(vita2d_init_advanced_with_msaa(poolSize,SCE_GXM_MULTISAMPLE_NONE)<=0)return false;
 ctx=vita2d_get_context();vita2d_set_clear_color(rgb(14,6,14));vita2d_set_vblank_wait(1);
 vita2d_texture_set_alloc_memblock_type(SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE);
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
static bool offscreen=false;
void prepareLens(){
 if(lens.handle)return;
 SceKernelFreeMemorySizeInfo mem{};mem.size=sizeof(mem);
 if(sceKernelGetFreeMemorySize(&mem)<0||mem.size_user<160*1024*1024)return;
 // One optional surface, reused by the soft cut-in and by the drinking
 // camera. Keep the display buffer, textures and HUD separate on GXM.
 auto t=vita2d_create_empty_texture_rendertarget(W,H,SCE_GXM_TEXTURE_FORMAT_A8B8G8R8);
 if(!t)return;
 lens={W,H,reinterpret_cast<uintptr_t>(t)};
 vita2d_texture_set_filters(t,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR);
 sceGxmTextureSetUAddrMode(&t->gxm_tex,SCE_GXM_TEXTURE_ADDR_CLAMP);
 sceGxmTextureSetVAddrMode(&t->gxm_tex,SCE_GXM_TEXTURE_ADDR_CLAMP);
 log("Battle lens %dx%d, GXM render target",W,H);
}
void shutdown(){wait();log("GXM finished frames=%u passes=%u poolMax=%u skips=%u",frames,passes,highWater,skips);destroy(lens);finalizing=true;vita2d_fini();finalizing=false;}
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
bool create(Tex&t,int w,int h,bool repeat){
 if(w<=0||h<=0||w>4096||h>4096)return false;
 vita2d_texture *img=vita2d_create_empty_texture(w,h);
 if(!img||!vita2d_texture_get_datap(img))return false;
 // Plain textures have no render target. Some vita2d versions leave these fields unset.
 img->gxm_rtgt=nullptr;img->depth_UID=0;img->palette_UID=0;
 t={w,h,reinterpret_cast<uintptr_t>(img)};
 vita2d_texture_set_filters(img,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR);
 SceGxmTextureAddrMode mode=repeat?SCE_GXM_TEXTURE_ADDR_REPEAT:SCE_GXM_TEXTURE_ADDR_CLAMP;
 sceGxmTextureSetUAddrMode(&img->gxm_tex,mode);sceGxmTextureSetVAddrMode(&img->gxm_tex,mode);
 return true;
}
void upload(Tex&t,const u8* b,int w,int h){
 if(!b||!t.handle||w<=0||h<=0||w>t.w||h>t.h){skip("upload extent");return;}
 auto dst=(u8*)vita2d_texture_get_datap(tex(t));int stride=vita2d_texture_get_stride(tex(t));
 if(!dst||stride<4*w){skip("upload stride");return;}
 if(stride==4*w)memcpy(dst,b,4*w*h);
 else for(int i=0;i<h;i++)memcpy(dst+i*stride,b+4*i*w,4*w);
}
void uploadStrip(Tex&t,const u8* pixels,int firstRow,int rows){
 if(!pixels||!t.handle||firstRow<0||rows<0||rows>t.h||firstRow>t.h-rows){skip("strip extent");return;}
 auto dst=(u8*)vita2d_texture_get_datap(tex(t));int stride=vita2d_texture_get_stride(tex(t));
 const int bytes=t.w*4;
 if(!dst||stride<bytes){skip("strip stride");return;}
 dst+=firstRow*stride;pixels+=firstRow*bytes;
 if(stride==bytes)memcpy(dst,pixels,rows*bytes);
 else for(int i=0;i<rows;i++)memcpy(dst+i*stride,pixels+bytes*i,bytes);
}
void destroy(Tex&t){if(t.handle)vita2d_free_texture(tex(t));t={};}
static void clearViewport(float k){
 sceGxmSetFrontDepthFunc(ctx,SCE_GXM_DEPTH_FUNC_ALWAYS);
 sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_ENABLED);
 sceGxmSetViewport(ctx,W*.5f,W*.5f,H*.5f,-H*.5f,1.f,0.f);
 vita2d_clear_screen();
 sceGxmSetViewport(ctx,W*k,W*k,H*k,-H*k,.5f,.5f);
}
void begin(Lens mode){
 // The previous scene has finished. The display callback owns only
 // its scanout buffer. Retire it at present() after preparing this frame.
 draws=renderWait=displayWait=0;
 offscreen=mode!=Lens::None&&lens.handle!=0;
 if(trace)trace->lens=offscreen?u32(mode):0;
 stage(Stage::Start);
 if(offscreen){
  vita2d_pool_reset();
  vita2d_start_drawing_advanced(tex(lens),0);
 }else vita2d_start_drawing();
 stage(Stage::Draw);
 clearViewport(offscreen&&mode==Lens::Focus?.25f:.5f);
}
Tex* resolveLens(){
 if(!offscreen)return nullptr;
 // Set output alpha to 1 without modifying RGB after alpha-blended layers.
 // Both scenes share the same transient pool. Do not reset between them.
 additive(true);rect(0,0,W,H,black);additive(false);
 // Finish writing the colour attachment before the next scene samples it.
 endAndWait();
 stage(Stage::Composite);
 vita2d_start_drawing_advanced(nullptr,0);
 clearViewport(.5f);
 offscreen=false;
 return &lens;
}
void finish(){assert(!offscreen);endAndWait();}
void present(){
 drainDisplay();
 stage(Stage::Swap);
 vita2d_swap_buffers();
 queued=true;
 stage(Stage::Pace);noteSwap();
}
static bool outside(float x,float y,float w,float h){
 return (x<=0&&x+w<=0)||(x>=W&&x+w>=W)||(y<=0&&y+h<=0)||(y>=H&&y+h>=H);
}
void rect(float x,float y,float w,float h,u32 c){if(!outside(x,y,w,h)&&space(256))vita2d_draw_rectangle(x,y,w,h,c);}
void additive(bool enabled){vita2d_set_blend_mode_add(enabled?1:0);}
void quad(Tex&t,float x,float y,float w,float h,u32 c,float a,float sx,float sy,float sw,float sh){
 if(!t.handle||sw==0||sh==0||(!a&&outside(x,y,w,h))||!space(256))return;
 if(a!=0)vita2d_draw_texture_part_tint_scale_rotate(tex(t),x+w*.5f,y+h*.5f,sx,sy,sw,sh,w/sw,h/sh,a,c);
 else vita2d_draw_texture_tint_part_scale(tex(t),x,y,sx,sy,sw,sh,w/sw,h/sh,c);
}
void glyphs(Tex&t,const Vtx*v,int n,u32 c){
 if(n<=0)return;
 if(!v||!t.handle||n>65535||n%3){skip("glyph ranges");return;}
 if(!space(n*sizeof(Vtx)+512))return;
 auto tmp=(vita2d_texture_vertex*)vita2d_pool_memalign(n*sizeof(Vtx),4);
 if(!tmp){skip("glyph allocation");return;}
 memcpy(tmp,v,n*sizeof(Vtx));vita2d_draw_array_textured(tex(t),SCE_GXM_PRIMITIVE_TRIANGLES,tmp,n,c);
}
// Sample the same curved grid on each focus tap. The UVs are shifted on
// CPU vertices, then copied once into an immutable stream for that draw.
// The index data and projection are shared for the duration of this pass.
void lensGrid(Tex& t,Vtx* points,int nx,int ny,const LensTap* tap,int count){
 if(!t.handle||!points||!tap||nx<1||ny<1||nx>64||ny>64||count<1||count>4){
  skip("lens dimensions");return;
 }
 const unsigned nv=(nx+1)*(ny+1),ni=nx*ny*6;
 const unsigned ib=ni*sizeof(u16),vb=nv*sizeof(Vtx);
 if(!space(ib+vb*count+32))return;
 auto* ids=(u16*)vita2d_pool_memalign(ib,4);
 auto* vertex=(Vtx*)vita2d_pool_memalign(vb*count,4);
 if(!ids||!vertex){skip("lens grid allocation");return;}
 unsigned cursor=0;
 for(int y=0;y<ny;++y)for(int x=0;x<nx;++x){
  const u16 a=y*(nx+1)+x,b=a+nx+1;
  ids[cursor++]=a;ids[cursor++]=a+1;ids[cursor++]=b+1;
  ids[cursor++]=a;ids[cursor++]=b+1;ids[cursor++]=b;
 }
 sceGxmSetVertexProgram(ctx,_vita2d_textureVertexProgram);
 sceGxmSetFragmentProgram(ctx,_vita2d_textureTintFragmentProgram);
 void* buffer=nullptr;
 sceGxmReserveVertexDefaultUniformBuffer(ctx,&buffer);
 checked("lens projection",sceGxmSetUniformDataF(buffer,_vita2d_textureWvpParam,0,16,_vita2d_ortho_matrix));
 sceGxmSetBackPolygonMode(ctx,SCE_GXM_POLYGON_MODE_TRIANGLE_FILL);
 checked("lens texture",sceGxmSetFragmentTexture(ctx,0,&tex(t)->gxm_tex));
 for(int k=0;k<count;++k){
  for(unsigned j=0;j<nv;++j){points[j].u+=tap[k].du;points[j].v+=tap[k].dv;}
  memcpy(vertex,points,vb);
  float tint[4];
  for(int j=0;j<4;++j)tint[j]=float((tap[k].color>>(8*j))&255)/255.f;
  sceGxmReserveFragmentDefaultUniformBuffer(ctx,&buffer);
  checked("lens tint",sceGxmSetUniformDataF(buffer,_vita2d_textureTintColorParam,0,4,tint));
  checked("lens stream",sceGxmSetVertexStream(ctx,0,vertex));
  sceGxmDraw(ctx,SCE_GXM_PRIMITIVE_TRIANGLES,SCE_GXM_INDEX_FORMAT_U16,ids,ni);
  vertex+=nv;
 }
}
// Bind each material and constant colour once per consecutive run.
static uintptr_t boundTexture=0;
static float boundColor[4];
void begin3D(const Camera& c){
 boundTexture=0;
 sceGxmSetFrontDepthFunc(ctx,SCE_GXM_DEPTH_FUNC_LESS_EQUAL);
 sceGxmSetFrontDepthWriteEnable(ctx,SCE_GXM_DEPTH_WRITE_ENABLED);
 depthWriting=true;
 sceGxmSetCullMode(ctx,SCE_GXM_CULL_NONE);
 sceGxmSetVertexProgram(ctx,_vita2d_textureVertexProgram);
 sceGxmSetFragmentProgram(ctx,_vita2d_textureTintFragmentProgram);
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
 void *uniform=nullptr;float c[4];
 for(int i=0;i<4;i++)c[i]=light?light[i]:float((chunk.color>>(8*i))&255)/255.f;
 if(!boundTexture||memcmp(c,boundColor,sizeof(c))){
  sceGxmReserveFragmentDefaultUniformBuffer(ctx,&uniform);
  checked("tint",sceGxmSetUniformDataF(uniform,_vita2d_textureTintColorParam,0,4,c));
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
