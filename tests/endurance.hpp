#pragma once
#include "game.hpp"
#ifdef __vita__
#include <vitasdk.h>
#endif
namespace pg {
// Real-time control of the same campaign. Inputs wait for cutscenes, dialogue
// and table animations. On Windows only the control path is dry-run.
struct Endurance {
 static constexpr int window=60*60;
#ifdef PGST_OPENING_TEST
 static constexpr int limit=3*window,minWrites=1;
#else
 static constexpr int limit=30*window,minWrites=10;
#endif
#ifdef __vita__
 int frameBuckets[502]{};
#ifdef PGST_ENDURANCE
 u64 maxBank=0,maxLog=0;unsigned bankCalls=0,logCalls=0;
#endif
 int percentile(int percentage)const{
  int goal=(frames*percentage+99)/100;
  for(int n=0;n<=501;n++)if((goal-=frameBuckets[n])<=0)return n;
  return 501;
 }
#endif
 int missed=0;
 int frames=0,wins=0,losses=0,draws=0,slow=0,late=0,high=0,worst=0,actions=0;
 int played=0,explored=0,reading=0,spoken=0,lastScreen=-1;
 u64 first=0,stamp=0,mark=0;
 FramePacer pacer;
 bool waitForInput(Game&g){
  using S=Screen;
  if(g.layer!=Layer::None)return g.lt<(g.layer==Layer::Guide?2.35f:.47f);
  switch(g.screen){
  case S::Disclaimer:case S::Notice:case S::Logo:case S::Opening:return true;
  case S::Title:return g.t<1.6f;
  case S::Difficulty:return g.t<1.2f;
  case S::Credits:return g.t<8.f;
  case S::Ending:return g.t<max(2.f,g.speakLength+.2f);
  case S::Result:return g.t<2.1f;
  case S::Explore:return g.t<1.0f;
  case S::Soul:case S::Memo:return g.t<2.2f;
  case S::Bar:return g.t<1.15f;
  case S::Script:
   if(g.current<int(g.lines.size())){
    auto&cue=g.lines[g.current];
    if(!cue.answers.empty())return g.cueTime<.92f;
    if(cue.duration>0)return true;
    return g.cueTime<max(1.7f,g.voiceLen+.35f)||!g.fully;
   }
   return false;
  case S::Battle:
   return g.phaseLen>0||g.pt<(g.phase==Phase::FlipCoin?0.f:.58f);
  default:return false;
  }
 }
 void frame(Game&g,Input&in){
#if defined(__vita__) && defined(PGST_ENDURANCE)
  mainTiming()={};
#endif
  u64 start=micros();
  if(!first){first=mark=start;}
  float dt=1.f/60;
#ifdef __vita__
  if(stamp)dt=clamp(float(start-stamp)*.000001f,.001f,.1f);
#endif
  stamp=start;
  if(in.held)++actions;
  g.step(in,dt);
  ++frames;
  if(g.screen==Screen::Result&&lastScreen!=int(g.screen)){
   wins+=g.outcome==Victory;losses+=g.outcome==Defeat;draws+=g.outcome==Draw;
  }
  lastScreen=int(g.screen);
  played+=g.screen==Screen::Battle;
  explored+=g.screen==Screen::Explore;
  reading+=g.screen==Screen::Script;
  spoken+=g.speakTime>0;
#ifndef __vita__
  if(frames%120==0){g.render();gpu::present();}
#else
  u64 draw=micros();g.render();u64 flip=micros();gpu::present();
  int cost=int(micros()-start);
  ++frameBuckets[clamp((cost+999)/1000,0,501)];
  slow+=cost>50000;late+=cost>33367;missed+=cost>25000;
  high=max(high,cost);worst=max(worst,cost);
#ifdef PGST_ENDURANCE
  const auto io=mainTiming();
  bankCalls+=io.reads;logCalls+=io.messages;
  maxBank=max(maxBank,io.bank);maxLog=max(maxLog,io.logTime);
  if(cost>50000)log("IO frame=%d reads=%u bytes=%u bank_ms=%.3f log_lines=%u log_ms=%.3f",frames,io.reads,io.bytes,io.bank*.001,io.messages,io.logTime*.001);
#endif
  if(cost>50000)log("LONG FRAME n=%d screen=%d phase=%d story=%d cue=%d view=%s duration_ms=%.2f step=%.2f draw=%.2f swap=%.2f",frames,lastScreen,int(g.phase),int(g.story),g.current,g.screen==Screen::Script?g.backdrop.c_str():"-",cost*.001f,(draw-start)*.001f,(flip-draw)*.001f,(start+cost-flip)*.001f);
  pacer.finish(start,60);
#endif
  if(frames%window==0){
   float freeMiB=0;
#ifdef __vita__
   SceKernelFreeMemorySizeInfo mem{};mem.size=sizeof(mem);
   if(sceKernelGetFreeMemorySize(&mem)>=0)freeMiB=mem.size_user/1048576.f;
#endif
   double rate=window/(double(micros()-mark)*1.e-6);
   log("Minute %d fps=%.2f max_ms=%.2f free=%.1f art=%.1f wins=%d losses=%d saves=%u round=%d turn=%d scene=%d",
      frames/window,rate,high*.001f,freeMiB,g.p.art.bytes/1048576.f,wins,losses,g.saved.writes,g.run.round,g.d.turn,lastScreen);
   mark=micros();high=0;
  }
 }
 int finish(Game&g){
  log("ENDURANCE frames=%d seconds=%.2f actions=%d W/L/D=%d/%d/%d f_battle=%d f_walk=%d f_script=%d f_speech=%d",
      frames,elapsed(first),actions,wins,losses,draws,played,explored,reading,spoken);
#ifdef __vita__
  log("ENDURANCE fps=%.3f >33ms=%d >50ms=%d max_ms=%.2f",frames/elapsed(first),late,slow,worst*.001f);
  log("Frames over 25 ms: %d",missed);
  log("Processing + swap ceil ms p50=%d p95=%d p99=%d (>500 grouped in 501)",percentile(50),percentile(95),percentile(99));
  log("Score foreground loads: %u",g.p.art.resultLoads);
#ifdef PGST_ENDURANCE
  log("Main frame IO: %u bank reads max_frame_ms=%.3f, %u log lines max_frame_ms=%.3f",bankCalls,maxBank*.001,logCalls,maxLog*.001);
#endif
  Save file;
  if(!g.disk.read(file)||file.writes!=g.saved.writes||!file.valid()||int(file.writes)<minWrites)return 21;
  log("Final endurance journal read back, %u updates",file.writes);
#endif
#ifdef PGST_OPENING_TEST
  return frames>=limit&&reading>400&&spoken>300&&g.p.world.data?0:22;
#else
  return frames>=limit&&wins>=3&&played>20000&&explored>200&&reading>400&&spoken>1000?0:22;
#endif
 }
};
}
