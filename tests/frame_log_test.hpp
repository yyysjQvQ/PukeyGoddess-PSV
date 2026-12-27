#pragma once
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
 char s[840];va_list a;va_start(a,format);vsnprintf(s,sizeof(s),format,a);va_end(a);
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
 printf("Timing: 30/60, window boundary, quality, reuse, slow frame context and waits passed\n");
}
}
