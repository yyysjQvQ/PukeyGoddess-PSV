#pragma once
#include "game.hpp"
// The frame timer attributes a long start-to-start interval to the work
// performed before it. Test it without a device clock or writing a log.
namespace timingTest {
namespace gpu {
struct FrameTrace {u32 frame=0,screen=0,layer=0,phase=0,lens=0,used=0;};
struct FrameCost {u32 renderWait=0,displayWait=0,draws=0,skips=0;};
static FrameCost cost;
struct Target {int w,h;};
static Quality requested=Quality::Fast;
static Target targetSize(){return requested==Quality::Fast?Target{576,320}:Target{736,416};}
static FrameCost frameCost(){return cost;}
}
static string last;
static int reports;
static int scePowerGetGpuClockFrequency(){return 166;}
static void log(const char* format,...){
 char s[1024];va_list a;va_start(a,format);vsnprintf(s,sizeof(s),format,a);va_end(a);
 if(!strncmp(s,"Perf ",5)){last=s;reports++;}
}
#include "../src/frame_log.inc"
static void run(){
 FrameLog logBook;
 gpu::FrameTrace state;
 u64 clock=1;
 auto sample=[&](u32 gap,int hz,int screen=5,bool direct=false){
  state.frame++;state.screen=screen;state.layer=screen==10?1:0;
  state.phase=screen==10?12:0;state.lens=screen==10?3:0;state.used=56000;
  gpu::cost={4000,3000,70,0};
  logBook.add(clock,clock+10000,hz,state,direct?DevicePrefs::directPreset:int(gpu::requested),state.frame/2);clock+=gap;
 };
 auto has=[](const char* needle){return last.find(needle)!=string::npos;};
 // 600 intervals in 10 s. The next interval, right on the window
 // boundary, must be counted exactly once and keep its original screen.
 for(int i=0;i<600;++i)sample(i%3==2?16666:16667,60);
 sample(60000,60,10);
 if(!(reports==1&&has("fps=60.00")&&has("p95_ms=17")&&has("late=0"))){fprintf(stderr,"Timing sample failed at %d: %s\n",__LINE__,last.c_str());std::exit(46);}
 for(int i=0;i<600&&reports<2;++i)sample(16667,60);
 if(!(reports==2&&has("late=1")&&has("max_ms=60.0")&&has("slow_screen=10")&&has("slow_layer=1")&&has("slow_phase=12")&&has("slow_lens=3"))){fprintf(stderr,"Timing sample failed at %d: %s\n",__LINE__,last.c_str());std::exit(46);}
 if(!(has("main_ms=3.00")&&has("gfx_wait_ms=4.00")&&has("flip_wait_ms=3.00"))){fprintf(stderr,"Timing sample failed at %d: %s\n",__LINE__,last.c_str());std::exit(46);}
 for(int i=0;i<301;++i)sample(i%3==2?33334:33333,30);
 if(!(reports==3&&has("cap=30")&&has("fps=30.00")&&has("late=0")&&has("p95_ms=34"))){fprintf(stderr,"Timing sample failed at %d: %s\n",__LINE__,last.c_str());std::exit(46);}
 assert(has("quality=0 sceneW=576 sceneH=320 reused=150"));
 for(int i=0;i<122;i++)sample(33333,30);
 gpu::requested=Quality::Balanced;
 for(int i=0;i<301;++i)sample(i%3==2?33334:33333,30);
 assert(reports==4&&has("quality=1 sceneW=736 sceneH=416 reused=150")&&has("frames=300"));
 gpu::requested=Quality::Fast;
 for(int i=0;i<301;++i)sample(i%3==2?33334:33333,30,6,true);
 assert(reports==5&&has("quality=3 sceneW=960 sceneH=544 reused=150")&&has("frames=300"));
 for(int i=0;i<301;++i)sample(i%3==2?33334:33333,30);
 assert(reports==6&&has("quality=0 sceneW=576 sceneH=320 reused=150")&&has("frames=300"));
 // The last sample belongs to the preceding phase. Interleave a
 // pause with both selectors and cross the logging interval twice.
 FrameLog selected{};
 auto choose=[&](Phase p,Layer layer,u32 gap,bool sync=false){
  state.screen=u32(Screen::Battle);state.layer=u32(layer);state.phase=u32(p);
  gpu::cost={4000,3000,70,0};
  selected.add(clock,clock+10000,60,state,DevicePrefs::directPreset,0,sync);
  clock+=gap;
 };
 for(int i=0;i<100;++i)choose(Phase::Bottle,Layer::None,20000,i>=40);
 for(int i=0;i<100;++i)choose(Phase::Hand,Layer::None,30000,i<50);
 for(int i=0;i<125;++i)choose(Phase::Hand,Layer::Pause,40000,true);
 choose(Phase::Glass,Layer::None,20000);
 if(!(reports==7&&has("bottle_n=100 bottle_fps=50.00 bottle_late=0")&&
      has("hand_n=100 hand_fps=33.33 hand_late=100")&&
      has("hand_main_ms=3.00 hand_gfx_ms=4.00 bottle_sync=60 hand_sync=50"))){
  fprintf(stderr,"FAIL selection timing %s\n",last.c_str());std::exit(46);
 }
 for(int i=0;i<500;++i)choose(Phase::Glass,Layer::None,20000);
 assert(reports==8&&!has("bottle_n=")&&!has("hand_n="));
 FrameLog action{};
 auto record=[&](Phase p,Layer view,unsigned intensity){
  state.screen=u32(Screen::Battle);state.layer=u32(view);state.phase=u32(p);
  gpu::cost={4000,3000,70,0};
  action.add(clock,clock+10000,60,state,DevicePrefs::directPreset,0,intensity);
  clock+=20000;
 };
 for(int i=0;i<20;i++)record(Phase::Bottle,Layer::None,2);
 for(int i=0;i<20;i++)record(Phase::Hand,Layer::None,1);
 for(auto phase:{Phase::Skill,Phase::SkillEffect,Phase::Target,Phase::FlipCoin,Phase::CoinResult}){
  for(int i=0;i<70;i++)record(phase,Layer::None,i<35?1u:2u);
 }
 for(int i=0;i<110;i++)record(Phase::Skill,Layer::Pause,2);
 record(Phase::Glass,Layer::None,0);
 if(!(reports==9&&has("bottle_n=20")&&has("hand_n=20")&&
      has("skill_n=350 skill_fps=50.00 skill_late=0 skill_main_ms=3.00 skill_gfx_ms=4.00 skill_sync=350")&&
      has("bottle_compact=20 hand_compact=0 skill_compact=175"))){
  fprintf(stderr,"FAIL action and load timing %s\n",last.c_str());std::exit(47);
 }
 printf("Timing: action frames, pressure levels and pause exclusions passed\n");
 printf("Timing: 200 selection intervals, 125 paused excluded, window reset passed\n");
 printf("Timing: 30/60, window boundary, quality, reuse, slow frame context and waits passed\n");
}
}
