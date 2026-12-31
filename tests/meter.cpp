// Separate homebrew title for measuring a real Vita. No real player journals.
#include "perf.hpp"
#include "selection.hpp"
#include "action_route.hpp"
extern "C"{ unsigned int _newlib_heap_size_user=96*1024*1024; }
using namespace pg;
static Game game;
static DeviceReport device;
static ChoiceReport choices;
static unsigned buttons(){
 SceCtrlData pad{};
 return sceCtrlPeekBufferPositive(0,&pad,1)>0?pad.buttons:0;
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
 bool selection=true;
 u64 opened=micros();
 while(elapsed(opened)<3.f){
  unsigned held=buttons();
  if(held&SCE_CTRL_START){device.cancelled=true;break;}
  if(held&SCE_CTRL_TRIANGLE){selection=true;choices.actions=true;}
  else if(held&SCE_CTRL_LTRIGGER){selection=false;choices.actions=false;}
  else if(held&SCE_CTRL_RTRIGGER){selection=true;choices.actions=false;}
  device.intro(game.p,selection,choices.actions);gpu::present();sleepUs(28000);
 }
 auto target=gpu::targetSize();
 if(!game.device.directScene()||target.w!=W||target.h!=H){
  log("Test target allocation failed");game.close();gpu::shutdown();return 5;
 }
 volatile gpu::FrameTrace record{};
 gpu::attachTrace(&record);
 Perf perf{device,game};
 int code=device.cancelled?0:choices.actions?ActionRoute{game,choices}.run():
          selection?Selections{game,choices}.run():perf.run();
 device.cancelled|=choices.cancelled;
 gpu::attachTrace(nullptr);
 game.sound.close();
 if(device.cancelled){
  log("Cancelled by player. Previous summary was not replaced.");
  game.p.close();gpu::shutdown();return 0;
 }
 device.gaps=game.sound.gaps();
 device.missing=game.p.art.missing+game.words.misses+game.sound.misses+game.p.body.missing+game.p.title.missing+game.p.score.missing+game.p.price.missing;
 if(choices.actions){
  bool saved=choices.finish("ux0:data/PGST90001/actions.txt",device.armMHz,device.gpuMHz,device.missing+int(code!=0),device.gaps);
  log("ACTION REPORT frames=%u action=%.3f film=%.3f errors=%d gaps=%d saved=%d",
      choices.row[0].frames,choices.row[0].fps(),choices.row[1].fps(),choices.errors,choices.gaps,int(saved));
  if(!saved&&!code)code=6;
 }else if(selection){
  bool saved=choices.finish("ux0:data/PGST90001/choices.txt",device.armMHz,device.gpuMHz,device.missing+int(code!=0),device.gaps);
  log("CHOICE REPORT frames=%u bottle=%.3f hand=%.3f errors=%d gaps=%d saved=%d",
      choices.row[0].frames+choices.row[1].frames+choices.row[4].frames+choices.row[5].frames,
      choices.row[0].fps(),choices.row[1].fps(),choices.errors,choices.gaps,int(saved));
  if(!saved&&!code)code=6;
 }else{
 device.errors+=perf.fails;
 if(device.n!=9||device.frames!=7104)device.errors++;
 device.reused=game.p.reuseCount;
 bool saved=device.store("ux0:data/PGST90001/");
 log("Mode report %s saved=%d",device.profileName(),int(device.perPreset));
 log("REPORT scenes=%d frames=%d fps=%.3f >50ms=%d load=%.3f min_memory=%.1f audio_gaps=%d missing=%d errors=%d saved=%d",
  device.n,device.frames,device.rate(),device.stalls,device.loading,device.minFree,device.gaps,device.missing,device.errors,int(device.written));
 if((!saved||device.errors||device.missing)&&!code)code=6;
 }
 // The report remains on disk after automatic exit.
 auto stamp=micros();
 while(elapsed(stamp)<60.f){
  if(selection)choices.results(game.p);else device.results(game.p);
  gpu::present();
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
