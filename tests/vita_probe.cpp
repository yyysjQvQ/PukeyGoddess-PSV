#include "render.hpp"
#include <vitasdk.h>
extern "C"{ unsigned int _newlib_heap_size_user=96*1024*1024; }
using namespace pg;
extern "C" bool pgstValidateOrder(unsigned);
int main(){
 sceIoMkdir("ux0:data/PGST00001",0777);
 log("Starting scene probe");
 if(!gpu::init(false)){log("GPU init failed");return 1;}
 Paint p;log("GPU ready");
 if(!p.init()||!p.world.load()){log("data failed");return 2;}
 log("Scene ready");
 Camera c;
 u64 begin=micros(),step=0,commands=0,pass=0,done=0,flip=0;
 for(int i=0;i<140;++i){
  u64 t0=micros();
  auto lens=static_cast<gpu::Lens>(i%4);
  p.begin(lens);u64 t1=micros();
  c.set({0,-20,170},-90,-4,68);
  p.world.draw(c);
  p.fam("T_FAM_STANDBY_A_TYPEA_01",i*.02f,40,-15,880,495);
  u64 t2=micros();
  if(lens!=gpu::Lens::None)p.compose(lens==gpu::Lens::Sip?.9f:lens==gpu::Lens::Score?-.7f:0.f,lens==gpu::Lens::Focus?.6f:0,lens==gpu::Lens::Focus&&i%8==1?.5f:0);
  u64 t3=micros();
  p.img("box",225,353,510,118);p.center("pink",480,374,300,23);
  p.text("挑战加成",480,362,20,black,1);
  p.text("地狱之酒　酒诡卡　梵·醺儿　12345",480,396,21,paper,1);
  u64 t4=micros();p.finish();u64 t5=micros();gpu::present();u64 t6=micros();
  step+=t1-t0;commands+=t2-t1+t4-t3;pass+=t3-t2;done+=t5-t4;flip+=t6-t5;
  if(i>=32&&i<=37)gpu::capture(fmt("ux0:data/PGST00001/probe-lens-%d.ppm",i).c_str());
  if(i%30==0)log("Frame %d, draws %d, meshes %d",i,p.world.calls,p.world.tris);
 }
 log("Probe 140 fps=%.2f start=%.2f draw=%.2f lens=%.2f finish=%.2f swap=%.2f ms",140/elapsed(begin),step/140000.,commands/140000.,pass/140000.,done/140000.,flip/140000.);
 p.close();gpu::shutdown();
 bool ok=pgstValidateOrder(140);
 log("Probe complete, result=%s",ok?"PASS":"FAIL");
 sceKernelExitProcess(ok?0:4);
 return ok?0:4;
}
