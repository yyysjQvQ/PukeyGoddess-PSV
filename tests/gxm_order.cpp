// Link-time instrumentation for the probe and gxmcheck ARM tests only. No timing assumptions.
// A real GPU is allowed to be late. Keep work pending until its matching
// completion API returns, even if a particular emulator finishes earlier.
#include "gpu.hpp"
#include <vitasdk.h>
#include <vita2d.h>
namespace {
unsigned ends,flips,rt,barriers,drains,resets,unfenced,reused,overlap,freed,queueOverlap,invalid;
bool drawing,pending,queued;
void reset(){
 ++resets;
 if(drawing)++invalid;
 if(pending)++reused;
}
void start(){
 if(drawing)++invalid;
 if(pending)++overlap;
 drawing=true;
}
}
extern "C" {
void __real_vita2d_start_drawing();
void __real_vita2d_start_drawing_advanced(vita2d_texture*,unsigned);
void __real_vita2d_pool_reset();
void __real_vita2d_end_drawing();
void __real_vita2d_swap_buffers();
void __real_vita2d_free_texture(vita2d_texture*);
void __real_sceGxmFinish(SceGxmContext*);
int __real_sceGxmDisplayQueueFinish();
void __wrap_vita2d_start_drawing(){reset();start();__real_vita2d_start_drawing();}
void __wrap_vita2d_start_drawing_advanced(vita2d_texture* target,unsigned flags){
 start();if(target)++rt;
 __real_vita2d_start_drawing_advanced(target,flags);
}
void __wrap_vita2d_pool_reset(){reset();__real_vita2d_pool_reset();}
void __wrap_vita2d_end_drawing(){
 if(!drawing)++invalid;
 __real_vita2d_end_drawing();
 drawing=false;pending=true;++ends;
}
void __wrap_sceGxmFinish(SceGxmContext* ctx){
 if(drawing)++invalid;
 __real_sceGxmFinish(ctx);
 if(pending)++barriers;
 pending=false;
}
int __wrap_sceGxmDisplayQueueFinish(){
 int rc=__real_sceGxmDisplayQueueFinish();
 if(rc>=0){if(queued)++drains;queued=false;}else ++invalid;
 return rc;
}
void __wrap_vita2d_swap_buffers(){
 if(drawing)++invalid;
 if(pending)++unfenced;
 if(queued)++queueOverlap;
 __real_vita2d_swap_buffers();
 ++flips;queued=true;
}
void __wrap_vita2d_free_texture(vita2d_texture* t){
 if(pending)++freed;
 __real_vita2d_free_texture(t);
}
bool pgstValidateOrder(unsigned frames){
 pg::log("GPU order: frames=%u passes=%u offscreen=%u completed=%u swaps=%u retired=%u",resets,ends,rt,barriers,flips,drains);
 pg::log("GPU risks: pool=%u scene=%u early_swap=%u queued=%u free=%u invalid=%u",reused,overlap,unfenced,queueOverlap,freed,invalid);
 return frames==flips&&frames==resets&&rt>0&&ends==frames+rt&&ends==barriers&&flips==drains&&
        !reused&&!overlap&&!unfenced&&!queueOverlap&&!freed&&!invalid&&!drawing&&!pending&&!queued;
}
}
#ifdef PGST_GXM_AUDIT
#include "gxm_memory_hooks.hpp"
#endif
