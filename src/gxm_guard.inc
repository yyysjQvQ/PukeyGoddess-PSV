// A small record in runApp's live stack is available to the system dump
// even while a driver call blocks. No saved game contents or input history.
namespace pg::gpu {
static volatile FrameTrace* trace=nullptr;
static u32 draws=0,skips=0,highWater=0,passes=0,frames=0;
static u32 renderWait=0,displayWait=0;
#ifdef PGST_GXM_AUDIT
static u32 vertexUniforms=0,fragmentUniforms=0;
#endif
FrameCost frameCost(){return {renderWait,displayWait,draws,skips};}
static constexpr u32 poolSize=1024u*1024u;
enum class Stage:u32 {Update=1,DisplayWait,Start,Draw,End,Finish,Composite,Swap,Pace};
static void stage(Stage id){
 if(!trace)return;
 trace->draws=draws;
 trace->skips=skips;
 trace->stage=u32(id);
}
void attachTrace(volatile FrameTrace* record){trace=record;}
void markFrame(u32 frame,u32 screen,u32 layer,u32 phase,u32 bytes){
 if(!trace)return;
 trace->frame=frame;trace->screen=screen;trace->layer=layer;trace->phase=phase;
 trace->artBytes=bytes;trace->lens=0;trace->used=0;
 draws=0;stage(Stage::Update);
}
static void fault(const char* api,int rc){
 if(trace)trace->error=u32(rc);
 log("GXM error %s rc=%08x frame=%u stage=%u draws=%u",api,unsigned(rc),trace?trace->frame:frames,trace?trace->stage:0,draws);
 // Never enqueue a failed scene or let the library write a null uniform.
 sceKernelExitProcess(7);
}
static int checked(const char* api,int rc){
 if(rc<0)fault(api,rc);
 return rc;
}
static bool skip(const char* issue){
 if(++skips<=4)log("GXM skipped %s, frame=%u, free=%u",issue,frames,vita2d_pool_free_space());
 return false;
}
static bool space(u32 bytes){
 return vita2d_pool_free_space()>bytes||skip("transient pool full");
}
static void notePass(){
 const u32 used=poolSize-vita2d_pool_free_space();
 highWater=max(used,highWater);++passes;
 if(trace)trace->used=used;
}
static void noteSwap(){
 ++frames;
 if(trace&&frames==1){
  log("GXM frame=%u screen=%u layer=%u phase=%u lens=%u draws=%u poolMax=%u artKiB=%u skips=%u",
      trace->frame,trace->screen,trace->layer,trace->phase,trace->lens,draws,highWater,trace->artBytes>>10,skips);
 }
}
}
// The library exposes void scene/swap functions. Observe the actual GXM
// results without adding notifications to the command stream.
extern "C" {
int __real_sceGxmBeginScene(SceGxmContext*,unsigned,const SceGxmRenderTarget*,const SceGxmValidRegion*,SceGxmSyncObject*,SceGxmSyncObject*,const SceGxmColorSurface*,const SceGxmDepthStencilSurface*);
int __wrap_sceGxmBeginScene(SceGxmContext* c,unsigned flags,const SceGxmRenderTarget* rt,const SceGxmValidRegion* v,SceGxmSyncObject* vs,SceGxmSyncObject* fs,const SceGxmColorSurface* s,const SceGxmDepthStencilSurface* d){
 return pg::gpu::checked("begin",__real_sceGxmBeginScene(c,flags,rt,v,vs,fs,s,d));
}
int __real_sceGxmEndScene(SceGxmContext*,const SceGxmNotification*,const SceGxmNotification*);
int __wrap_sceGxmEndScene(SceGxmContext* c,const SceGxmNotification* vs,const SceGxmNotification* fs){
 return pg::gpu::checked("end",__real_sceGxmEndScene(c,vs,fs));
}
int __real_sceGxmDisplayQueueAddEntry(SceGxmSyncObject*,SceGxmSyncObject*,const void*);
int __wrap_sceGxmDisplayQueueAddEntry(SceGxmSyncObject* old,SceGxmSyncObject* next,const void* data){
 return pg::gpu::checked("swap",__real_sceGxmDisplayQueueAddEntry(old,next,data));
}
int __real_sceGxmDraw(SceGxmContext*,SceGxmPrimitiveType,SceGxmIndexFormat,const void*,unsigned);
int __wrap_sceGxmDraw(SceGxmContext* c,SceGxmPrimitiveType primitive,SceGxmIndexFormat fmt,const void* indices,unsigned n){
 ++pg::gpu::draws;
 return pg::gpu::checked("draw",__real_sceGxmDraw(c,primitive,fmt,indices,n));
}
int __real_sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext*,void**);
int __wrap_sceGxmReserveVertexDefaultUniformBuffer(SceGxmContext* c,void** p){
 int rc=pg::gpu::checked("vertex uniforms",__real_sceGxmReserveVertexDefaultUniformBuffer(c,p));
 if(!*p)pg::gpu::fault("null vertex uniforms",-1);
#ifdef PGST_GXM_AUDIT
 ++pg::gpu::vertexUniforms;
#endif
 return rc;
}
int __real_sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext*,void**);
int __wrap_sceGxmReserveFragmentDefaultUniformBuffer(SceGxmContext* c,void** p){
 int rc=pg::gpu::checked("fragment uniforms",__real_sceGxmReserveFragmentDefaultUniformBuffer(c,p));
 if(!*p)pg::gpu::fault("null fragment uniforms",-1);
#ifdef PGST_GXM_AUDIT
 ++pg::gpu::fragmentUniforms;
#endif
 return rc;
}
}
