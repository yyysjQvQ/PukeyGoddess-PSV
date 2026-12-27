#pragma once
#include "game.hpp"
#ifdef __vita__
#include <vitasdk.h>
#endif
#ifdef PGST_METER
#include "meter.hpp"
#endif
namespace pg{
struct Perf{
#ifdef PGST_METER
 DeviceReport& device;
 bool abort(){
  SceCtrlData pad{};
  if(sceCtrlPeekBufferPositive(0,&pad,1)>0&&(pad.buttons&SCE_CTRL_START))device.cancelled=true;
  return device.cancelled;
 }
#endif
 Game&g;int fails=0,total=0,totalSlow=0;
 void memory(){
#ifdef __vita__
  SceKernelFreeMemorySizeInfo m{};m.size=sizeof(m);
  if(sceKernelGetFreeMemorySize(&m)>=0){
   log("Free user memory %.1f MiB, sprite resident %.1f MiB",m.size_user/1048576.f,g.p.art.bytes/1048576.f);
#ifdef PGST_METER
   device.remember(m.size_user/1048576.f);
#endif
  }
#endif
 }
 void verify(bool test,const char*what){if(!test){log("FAIL perf %s",what);++fails;}}
 void loop(const char*label,int count,int mode){
  // Keep the original duration and input trajectory at twice the rate.
  count*=2;
  vector<int> times;times.reserve(count);
  u64 cpu=0,render=0,display=0;unsigned maxDraws=0,missed=0;
#ifdef __vita__
  const auto initialSkips=gpu::frameCost().skips,initialReuse=g.p.reuseCount;
#endif
  u64 begin=micros();int late=0,stalls=0;FramePacer pacer;
  for(int i=0;i<count;++i){
   u64 start=micros();
#ifdef PGST_METER
   if(abort())return;
#endif
   int tick=i/2;
   Input input;
   if(mode==1){
    input.rx=tick%301<177?.56f:-.64f;input.ry=sinf(i*.025f)*.18f;input.ly=-.43f;
   }else if(mode==2){
    if(g.layer!=Layer::None)input.held=input.pressed=Back;
    else if(g.screen==Screen::Battle){
     switch(g.phase){
     case Phase::Bottle:case Phase::Rules:if(g.pt>.65f)input.held=input.pressed=Ok;break;
     case Phase::Hand:if(g.pt>.65f)input.held=input.pressed=Square;break;
     case Phase::Glass:if(g.pt>.57f)input.held=input.pressed=Ok;break;
     case Phase::Discard:if(g.pt>.4f)input.held=input.pressed=g.discardCount==g.d.count-g.d.handMax?Square:g.discardMask&(1u<<g.hand)?Right:Ok;break;
     default:break;
     }
    }else if(g.screen==Screen::Result&&g.t>1)g.beginDuel();
   }else if(mode==3&&i%42==0){
    int id=(i/42)%11;
    g.startEnding(id);
   }else if(mode==4&&i%156==0){
    int idx=1+(i/156)%10;
    g.beginDuel();g.d.count=0;g.d.cap=50;g.d.player=idx==Kiss?47:15;g.d.add(idx);g.d.add(Check);
    g.setPhase(Phase::Hand);g.selectTrick(0);
    if(g.phase==Phase::Target)g.activate(0,1);
   }else if(mode==5&&i%48==0){
    g.play(Story::Meet);g.cue((i/48)%2);
   }
   g.step(input,1.f/60);
#ifdef __vita__
   gpu::markFrame(total+i+1,u32(g.screen),u32(g.layer),u32(g.phase),g.p.art.bytes);
#endif
   u64 beforeDraw=micros();g.render();u64 beforeFlip=micros();gpu::present();
   int us=int(micros()-start);
   if(us>50000&&stalls<6)log("Frame %s #%d phase=%d step %.1f draw %.1f present %.1f",label,i,int(g.phase),
    float(beforeDraw-start)/1000,float(beforeFlip-beforeDraw)/1000,float(start+us-beforeFlip)/1000);
   times.push_back(us);late+=us>33334;stalls+=us>50000;
#ifdef __vita__
   auto cost=gpu::frameCost();
   if(g.phase==Phase::Skill&&g.screen==Screen::Battle){
    verify(!g.p.overlay.compact,"full action crop");
    if(g.p.overlay.index>=0&&size_t(g.p.overlay.index)<g.p.overlay.entries.size()){
     const auto& f=g.p.overlay.entries[g.p.overlay.index];
     verify(g.p.overlay.rawPixels().size()==size_t(f.w)*f.h*4,"action bytes");
    }
   }
   maxDraws=max(maxDraws,cost.draws);
   render+=cost.renderWait;display+=cost.displayWait;
   cpu+=max(0,int(us)-int(cost.renderWait+cost.displayWait));
   missed+=us>25000;
   pacer.finish(start,60);
#endif
  }
  float wall=elapsed(begin);
  std::sort(times.begin(),times.end());
#ifdef __vita__
  verify(gpu::frameCost().skips==initialSkips,"GXM skipped work");
  log("COST %s frames=%d main_ms=%.2f gfx_wait_ms=%.2f flip_wait_ms=%.2f max_draws=%u >25ms=%u gpuMHz=%d quality=%d sceneW=%d sceneH=%d reused=%u",
      label,count,cpu*.001/count,render*.001/count,display*.001/count,maxDraws,missed,scePowerGetGpuClockFrequency(),g.device.preset(),
      gpu::targetSize().w,gpu::targetSize().h,g.p.reuseCount-initialReuse);
#endif
#ifdef PGST_METER
  device.add(count,stalls,wall,times[count*95/100]*.001f,times.back()*.001f,cpu*.001f/count,render*.001f/count,display*.001f/count,missed,scePowerGetGpuClockFrequency());
#endif
  log("BENCH %s frames=%d wall=%d fps=%.1f ms50=%.2f ms95=%.2f max=%.2f >33ms=%d >50ms=%d",
   label,count,int(wall*1000),count/wall,times[count/2]*.001f,times[count*95/100]*.001f,times.back()*.001f,late,stalls);
  total+=count;totalSlow+=stalls;
 }
 int run(){
#ifdef PGST_METER
  u64 loadBegin=micros();
#endif
  g.opts.fpsLimit=60;
  verify(g.device.directScene()&&g.p.world.quality==Quality::Fast,"panel performance path");
  verify(g.p.world.load(),"world");
  if(fails)return 3;
  g.p.art.warm(true);
#ifdef PGST_METER
  device.loading=elapsed(loadBegin);
#endif
  g.profile.seenHelp=7;g.profile.level=14;g.profile.coins=2500;g.run.firstWin=1;g.run.round=6;g.run.tier=2;
  g.run.candles=3;g.run.soul[Lust]=1;g.run.soul[Pride]=1;
  g.checkpoint(BeforeDuel,false);
#ifdef __vita__
#ifdef PGST_METER
  sceIoMkdir("ux0:data/PGST90001/test",0777);
  g.disk.directory="ux0:data/PGST90001/test/";
#else
  sceIoMkdir("ux0:data/PGST00001/test",0777);
  g.disk.directory="ux0:data/PGST00001/test/";
#endif
  g.disk.enabled=true;
  Save loaded;g.disk.read(loaded);g.saved.writes=loaded.writes;
  for(int i=1;i<=5;i++){
   g.profile.coins=2500+i;g.checkpoint(BeforeDuel);
   verify(g.disk.read(loaded)&&loaded.current.profile.coins==2500+i,"verified journal write");
  }
  g.disk.enabled=false;
#endif
  memory();
  g.title();loop("title",150,0);
  g.setScreen(Screen::Opening);g.started=false;loop("intro",210,0);
  g.opts.effects=2;g.run.look=1;g.beginDuel();loop("counter",300,0);memory();
  g.opts.effects=1;g.run.look=0;
  g.beginDuel();loop("duel",810,2);memory();
  g.run.prepareVisit(g.rng,g.profile,false,false);g.openBar(true);loop("walk",480,1);memory();
  loop("talk",150,5);loop("skills",780,4);
#ifdef PGST_METER
  // Use another walk instead of showing the player's ending illustrations.
  g.run.prepareVisit(g.rng,g.profile,true,false);g.openBar();loop("washroom",462,1);memory();
#else
  loop("endings",462,3);memory();
#endif
  g.run.prepareVisit(g.rng,g.profile,false,true);g.openBar(true);loop("return",210,1);
  log("STRESS %d frames, %d above 50 ms, %d assertions failed",total,totalSlow,fails);
  return fails||g.words.misses||g.p.art.missing||g.sound.misses?6:0;
 }
};
}
