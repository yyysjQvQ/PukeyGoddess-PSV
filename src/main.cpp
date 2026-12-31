#include "game.hpp"
#ifdef __vita__
#include <vitasdk.h>
#ifdef PGST_EXTERNAL_DATA
#include "split_data.hpp"
#endif
extern "C"{ unsigned int _newlib_heap_size_user=96*1024*1024; }
namespace pg {
#include "frame_log.inc"
static float axis(int v){
 float x=(v-127.5f)/127.5f;
 if(fabsf(x)<.22f)return 0;
 float w=(fabsf(x)-.22f)/.78f;return copysignf(w*w*.35f+w*.65f,x);
}
static bool desktopInput(Input&in,bool freeLook){
 SceCtrlData pad{};
 if(sceCtrlPeekBufferPositive(0,&pad,1)<=0){pad.lx=pad.ly=pad.rx=pad.ry=128;}
 constexpr unsigned keys[]={SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_SQUARE,SCE_CTRL_TRIANGLE,SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER,SCE_CTRL_START,SCE_CTRL_SELECT};
 for(int i=0;i<12;i++)if(pad.buttons&keys[i])in.held|=1u<<i;
 in.lx=axis(pad.lx);in.ly=axis(pad.ly);in.rx=axis(pad.rx);in.ry=axis(pad.ry);
 SceTouchData touch{};static FrontTouch front;
 if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&touch,1)>0){
  if(touch.reportNum){
   auto&r=touch.report[0];front.sample(in,freeLook,r.id,clamp(int(r.x/2),0,W-1),clamp(int(r.y/2),0,H-1));
  }else front.sample(in,freeLook);
 }
 return true;
}
}
#else
namespace pg{bool desktopInput(Input&);}
#endif
#if !defined(__vita__) || defined(PGST_CHECK)
#include "../tests/journey.hpp"
#endif
using namespace pg;
static Game game;
static int runApp(int argc,char**argv){
 bool check=false,offline=false;
#ifdef PGST_CHECK
 check=true;
#ifdef PGST_PREVIEW
 offline=true;
#endif
#elif !defined(__vita__)
 check=argc>1;offline=check;
#endif
#ifdef __vita__
 sceIoMkdir("ux0:data",0777);
 sceIoMkdir("ux0:data/PGST00001",0777);
 sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
 sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
 scePowerSetArmClockFrequency(444);
 scePowerSetBusClockFrequency(222);
 // Let the system manage GPU and crossbar clocks.
#endif
 log("PGST Vita %s, %s",appVersion,check?"check":"play");
#ifdef PGST_EXTERNAL_DATA
 if(!split::ready())return 3;
#endif
 if(!gpu::init(!check)){log("GPU initialization failed");return 2;}
 if(!game.init(!offline,check)){log("Data initialization failed");game.close();gpu::shutdown();return 3;}
 int code=0;
#if !defined(__vita__) || defined(PGST_CHECK)
 if(check){
  code=journey(game,argc,argv);
 }else
#endif
 {
  Repeat rep;FramePacer pacer;
#ifdef __vita__
  FrameLog performance{};
  volatile gpu::FrameTrace record{};
  gpu::attachTrace(&record);
  // A held shoulder at startup selects a cap even if the player cannot
  // reach settings. L wins when both are held.
  SceCtrlData boot{};
  if(sceCtrlPeekBufferPositive(0,&boot,1)>0){
   if(boot.buttons&SCE_CTRL_LTRIGGER)game.opts.fpsLimit=30;
   else if(boot.buttons&SCE_CTRL_RTRIGGER)game.opts.fpsLimit=60;
  }
  log("Display limit %d FPS, vsync on",game.opts.fpsLimit);
#endif
  u64 stamp=micros();float avg=0,probe=0;int samples=0;
  while(game.running){
   Input input;
#ifdef __vita__
   if(!desktopInput(input,game.screen==Screen::Explore&&game.layer==Layer::None))break;
#else
   if(!desktopInput(input))break;
#endif
   u64 begin=micros();
   float dt=clamp((begin-stamp)*1.e-6f,.001f,.1f);stamp=begin;
   game.mapInput(input,rep,dt);
   game.step(input,dt);
#ifdef __vita__
   u32 priorReused=game.p.reuseCount;
   gpu::markFrame(game.frame,u32(game.screen),u32(game.layer),u32(game.phase),game.p.art.bytes);
#endif
   game.render();gpu::present();
#ifdef __vita__
   performance.add(begin,micros(),game.opts.fpsLimit,record,game.device.preset(),priorReused,
                   game.syncAtmosphere()?1u+unsigned(game.battleLoad.compact):0u);
#endif
   samples++;probe+=dt;
   if(probe>=.55f){avg=samples/probe;game.fps=avg;samples=0;probe=0;}
   pacer.finish(begin,game.opts.fpsLimit);
  }
#ifdef __vita__
  gpu::attachTrace(nullptr);
#else
  if(game.screen==Screen::Explore&&!game.introBattle)game.checkpoint(InBar);
#endif
 }
 log("Art high %.1f MiB, misses art=%d text=%d audio=%d",game.p.art.peak/1048576.f,game.p.art.missing,game.words.misses,game.sound.misses.load());
 log("Prepared %u illustrations, unavailable glyphs %d",game.p.art.prepared,game.p.body.missing+game.p.title.missing+game.p.score.missing+game.p.price.missing);
 if(check&&(game.p.body.missing||game.p.title.missing||game.p.score.missing||game.p.price.missing)&&!code)code=8;
 log("Video frames: %d prefetched, %d immediate, %d from prepared starts",game.p.actor.hits+game.p.overlay.hits,game.p.actor.syncs+game.p.overlay.syncs,game.p.actor.prepared+game.p.overlay.prepared);
#ifdef __vita__
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
 {
  const auto& a=game.p.actor;const auto& b=game.p.overlay;
  log("Film transfers: uploads=%u reused=%u saved=%u shared=%u",a.writes+b.writes,a.reuses+b.reuses,a.avoided+b.avoided,a.linked+b.linked);
  log("Film transfers: masked=%u saved=%llu",a.trimUploads+b.trimUploads,(unsigned long long)(a.trimSaved+b.trimSaved));
 }
#endif
 log("Movie lighting: %d prepared, %d immediate",game.p.actor.gradedAhead+game.p.overlay.gradedAhead,game.p.actor.gradedHere+game.p.overlay.gradedHere);
#endif
 game.close();gpu::shutdown();
 log("Audio prefetch %d pages, %d gaps",game.sound.reads.load(),game.sound.gaps());
 log("Exit %d",code);return code;
}
int main(int argc,char**argv){
 int code=runApp(argc,argv);
#ifdef __vita__
 sceKernelExitProcess(code);
#endif
 return code;
}
