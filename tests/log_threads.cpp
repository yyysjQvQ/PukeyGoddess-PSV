// Isolated Vita diagnostic. The caller verifies every line of run.log.
#include "base.hpp"
#include <vitasdk.h>
#include <atomic>
namespace pg {
u64 micros(){return sceKernelGetProcessTimeWide();}
}
namespace {
std::atomic<int> ready{0};
void testLog(int id){
 ready.fetch_add(1,std::memory_order_release);
 while(ready.load(std::memory_order_acquire)<2)sceKernelDelayThread(100);
 for(unsigned i=0;i<512;i++){
  const char* text=id?"Movie preload: 45 surfaces, 42.90 MiB, extra=11, compressed=8 MiB":
                      "Battle lens 960x544, GXM render target, dedicated=1 opaque=1";
  pg::log("Test %d %03u %s",id,i,text);
  if(i%16==15)sceKernelDelayThread(100);
 }
}
int producer(SceSize,void*){testLog(1);return 0;}
}
int main(){
 sceIoMkdir("ux0:data",0777);
 sceIoMkdir("ux0:data/PGST00001",0777);
 pg::log("Journal log test, 2 writers, 512 records each");
 auto id=sceKernelCreateThread("PGST.checkLog",producer,0x10000118,0x18000,0,0,nullptr);
 if(id<0||sceKernelStartThread(id,0,nullptr)<0){pg::log("Exit 1");return 1;}
 testLog(0);
 if(sceKernelWaitThreadEnd(id,nullptr,nullptr)<0){pg::log("Exit 2");return 2;}
 sceKernelDeleteThread(id);
 pg::log("Log test completed");
 pg::log("Exit 0");return 0;
}
