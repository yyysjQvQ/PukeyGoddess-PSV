// Separate homebrew title for measuring a real Vita. No real player journals.
#include "perf.hpp"
extern "C"{ unsigned int _newlib_heap_size_user=96*1024*1024; }
using namespace pg;
static Game game;
static DeviceReport device;
static unsigned buttons(){
 SceCtrlData pad{};
 return sceCtrlPeekBufferPositive(0,&pad,1)>0?pad.buttons:0;
}
static bool storeReport(){
 string s="\xEF\xBB\xBF"+device.report();
 FILE*f=fopen("ux0:data/PGST90001/summary.txt","wb");
 if(!f)return false;
 bool ok=fwrite(s.data(),1,s.size(),f)==s.size()&&fflush(f)==0;
 if(fclose(f)!=0)ok=false;
 if(!ok)return false;
 f=fopen("ux0:data/PGST90001/summary.txt","rb");
 if(!f)return false;
 string data(s.size(),0);
 ok=fread(&data[0],1,data.size(),f)==data.size()&&fgetc(f)==EOF&&s==data;
 fclose(f);
 return ok;
}
static int benchmark(){
 sceIoMkdir("ux0:data",0777);
 sceIoMkdir("ux0:data/PGST90001",0777);
 sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
 scePowerSetArmClockFrequency(444);
 scePowerSetBusClockFrequency(222);
 // Keep the system GPU settings used by the game.
 device.armMHz=scePowerGetArmClockFrequency();
 device.gpuMHz=scePowerGetGpuClockFrequency();
 log("PGST90001 device diagnostic %s CPU=%d GPU=%d",appVersion,device.armMHz,device.gpuMHz);
 if(!gpu::init(false)){log("GPU initialization failed");return 2;}
 if(!game.init(true,true)){
  log("Data initialization failed");game.close();gpu::shutdown();return 3;
 }
 // Front button input is ignored by the staged gameplay. START cancels.
 u64 opened=micros();
 while(elapsed(opened)<3.f){
  if(buttons()&SCE_CTRL_START){device.cancelled=true;break;}
  device.intro(game.p);gpu::present();sleepUs(28000);
 }
 volatile gpu::FrameTrace record{};
 gpu::attachTrace(&record);
 Perf perf{device,game};
 int code=device.cancelled?0:perf.run();
 gpu::attachTrace(nullptr);
 game.sound.close();
 if(device.cancelled){
  log("Cancelled by player. Previous summary was not replaced.");
  game.p.close();gpu::shutdown();return 0;
 }
 device.gaps=game.sound.gaps();
 device.missing=game.p.art.missing+game.words.misses+game.sound.misses+game.p.body.missing+game.p.title.missing+game.p.score.missing+game.p.price.missing;
 device.errors+=perf.fails;
 if(device.n!=9||device.frames!=7104)device.errors++;
 device.written=storeReport();
 log("REPORT scenes=%d frames=%d fps=%.3f >50ms=%d load=%.3f min_memory=%.1f audio_gaps=%d missing=%d errors=%d saved=%d",
  device.n,device.frames,device.rate(),device.stalls,device.loading,device.minFree,device.gaps,device.missing,device.errors,int(device.written));
 if((!device.written||device.errors||device.missing)&&!code)code=6;
 // The report remains on disk after automatic exit.
 auto stamp=micros();
 while(elapsed(stamp)<60.f){
  device.results(game.p);gpu::present();
  if(elapsed(stamp)>.45f&&(buttons()&(SCE_CTRL_CROSS|SCE_CTRL_CIRCLE|SCE_CTRL_START)))break;
  sleepUs(44000);
 }
 log("UI missing glyphs=%d",game.p.body.missing+game.p.title.missing+game.p.score.missing+game.p.price.missing);
 if(game.p.body.missing+game.p.title.missing+game.p.score.missing+game.p.price.missing&&!code)code=8;
 game.p.close();gpu::shutdown();
 return code;
}
int main(){
 int code=benchmark();log("Exit %d",code);sceKernelExitProcess(code);return code;
}
