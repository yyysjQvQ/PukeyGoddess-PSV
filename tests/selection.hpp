#pragma once
#include "game.hpp"
#ifdef __vita__
#include <vitasdk.h>
#endif
#ifdef PGST_METER
#include "choice_meter.hpp"
#endif
namespace pg {
// Deterministic rack/hand dwell, repeat navigation, inspection and rapid
// card changes under 3 lighting and dose combinations. No saves or UI input.
// Only host --choices proof reads pixels. Never use that pass for timing.
struct Selections {
 Game&g;
#ifdef PGST_METER
 ChoiceReport& report;
#endif
 int fails=0,total=0;
#ifndef __vita__
 FILE *frames=nullptr,*ticks=nullptr;
 bool capture(){
  frames=fopen("build/choice-frames.csv","w");
  ticks=fopen("build/choice-ticks.csv","w");
  return frames&&ticks;
 }
 void closeProof(){
  if(frames&&fclose(frames)!=0)++fails;
  if(ticks&&fclose(ticks)!=0)++fails;
  frames=ticks=nullptr;
 }
#endif
 void require(bool cond,const char* key){if(!cond){log("FAIL selection %s",key);++fails;}}
 void loop(const char* label,Phase stage,int n,int mode){
#ifdef PGST_METER
  if(report.cancelled)return;
  unsigned synced=0,compact=0;
#endif
  const u32 before=g.p.reuseCount;
  unsigned stores=0,work=0,peak=0,peakTri=0,loading=g.p.art.foregroundLoads,late=0,missed=0;
  u64 pixels=0,tri=0,cpu=0,render=0,display=0;
  int actions=0;
  vector<u32> wall,active;
  wall.reserve(n);active.reserve(n);
#ifdef __vita__
  FramePacer pacer;
  volatile gpu::FrameTrace trace{};
  gpu::attachTrace(&trace);
#endif
  const auto begin=micros();
  for(int i=0;i<n;++i){
   const auto start=micros();
#ifdef PGST_METER
   SceCtrlData pad{};
   if(sceCtrlPeekBufferPositive(0,&pad,1)>0&&(pad.buttons&SCE_CTRL_START)){
    report.cancelled=true;break;
   }
#endif
   Input input;
   if(mode==1&&i%15==0)input.held=input.pressed=(i/15)%2?Right:Left;
   if(mode==2&&i%20==0)input.held=input.pressed=!i||i==n-20?Down:Right;
   if(mode==3&&i%19==0)input.held=input.pressed=Right;
   if(mode==4&&i%6==0)input.held=input.pressed=Left;
   actions+=!!input.pressed;
   g.step(input,1.f/60);
   if(g.phase!=stage||g.screen!=Screen::Battle||g.layer!=Layer::None){require(false,"phase changed");break;}
#ifdef __vita__
   gpu::markFrame(total+i+1,u32(g.screen),u32(g.layer),u32(g.phase),g.p.art.bytes);
#endif
   const auto prior=g.p.reuseCount;
   g.render();
   const auto drawn=micros();
#ifndef __vita__
   auto w=gpu::work();
   if(frames){
    static Bytes b;gpu::framePixels(b);
    static_assert(W*H*3%8==0,"RGB proof stride");
    unsigned long long crc=0;
    for(size_t j=0;j<b.size();j+=8){
     unsigned long long v;
     memcpy(&v,&b[j],8);
     crc=crc*1315423911ULL+v;
    }
    if(fprintf(frames,"%s,%d,%d,%llu\n",label,i,(int)g.phase,crc)<0)++fails;
   }
   if(ticks&&fprintf(ticks,"%s,%d,%d,%d,%d,%d,%u,%u,%.6f,%d,%d,%d,%d,%d,%d,%d,%d,%u\n",label,i,(int)g.phase,g.hand,g.sel,g.bottleFocus,w.draws,w.triangles,w.pixels/(W*H),g.p.reuseCount>prior,!!g.p.cachedScene,g.p.world.calls,g.run.look,g.p.actor.index,int(g.p.actor.clip),g.d.player,g.d.cap,unsigned(g.p.overlay.clip))<0)++fails;
   pixels+=u64(w.pixels);tri+=w.triangles;peakTri=max(peakTri,w.triangles);
   const unsigned calls=w.draws;
   stores+=g.p.cachedScene&&g.p.reuseCount==prior;
#endif
   gpu::present();
#ifdef __vita__
#ifdef PGST_METER
   synced+=g.syncAtmosphere();
   compact+=g.syncAtmosphere()&&g.battleLoad.compact&&g.run.look==2&&
            g.opts.effects==2&&g.p.world.quality==Quality::Fast&&g.p.art.redEdge.handle;
#endif
   const auto cost=gpu::frameCost();
   const unsigned calls=cost.draws;
   render+=cost.renderWait;display+=cost.displayWait;
   cpu+=max(0,int(drawn-start)-int(cost.renderWait));
   stores+=g.p.cachedScene&&g.p.reuseCount==prior;
   require(!cost.skips,"skipped draw");
   pacer.finish(start,60);
#endif
   work+=calls;peak=max(peak,calls);
   u32 duration=u32(micros()-start);wall.push_back(duration);active.push_back(u32(drawn-start));late+=duration>25000;missed+=duration>33334;
  }
#ifdef __vita__
  gpu::attachTrace(nullptr);
#endif
  u64 us=micros()-begin;
#ifdef PGST_METER
  if(report.cancelled)return;
  report.append(stage==Phase::Hand,strstr(label,"In")!=nullptr,g.run.look,wall,us,late,synced,compact);
#endif
  if((int)wall.size()!=n){require(false,"selection length");return;}
  std::sort(wall.begin(),wall.end());std::sort(active.begin(),active.end());total+=n;
  log("SELECT %s frames=%d actions=%d look=%d dose=%d time_us=%llu fps=%.3f work50=%u work95=%u p95=%u over25=%u over33=%u main=%.2f gfx=%.2f flip=%.2f draws=%u peak=%u tris=%llu triPeak=%u pixels=%llu copies=%u reuse=%u loads=%u",
      label,n,actions,g.run.look,g.d.player,(unsigned long long)us,1e6*n/us,active[n/2],active[n*95/100],wall[n*95/100],late,missed,
      cpu*.001/n,render*.001/n,display*.001/n,work,peak,(unsigned long long)tri,peakTri,(unsigned long long)pixels,stores,g.p.reuseCount-before,g.p.art.foregroundLoads-loading);
 }
 int run(bool proof=false){
  if(!g.p.world.load())return 9;
#ifndef __vita__
  if(proof&&!capture()){closeProof();return 5;}
#endif
  g.p.art.warm(true);
  for(int take=0;take<3;++take){
#ifdef PGST_METER
   if(report.cancelled)return 0;
#endif
   g.live=Record{};g.opts=Options{};g.opts.animation=1;g.opts.effects=take==2?2:1;
   g.opts.fpsLimit=60;g.profile.seenHelp=7;g.profile.hasIntro=1;g.profile.level=14;g.profile.coins=2500;
   g.run.firstWin=1;g.run.round=6;g.run.tier=1+take;g.run.look=take;g.run.candles=3;
   g.run.soul[Lust]=1;g.run.soul[Pride]=1;g.layer=Layer::None;g.beginDuel();
   auto& d=g.d;d.cap=30;d.fcap=55;d.player=take==2?21:8;d.femme=12;d.drinks=3;
   g.visualF=d.femme;g.visualP=d.player;d.rules[0]=Twice;d.rules[1]=0;
   d.bottles[0]=1;d.bottles[1]=6;d.bottles[2]=2;d.tallyBottles();
   d.count=0;d.chosen=0;d.handMax=4;d.add(Check);d.add(DoubleDrink);d.add(Cool);d.add(Bell);
   d.cups[0]={1,1,0,0,1};d.cups[1]={1,1,0,0,1};d.cups[2]={2,5,0,0,1};
   g.t=g.time=g.stageTime=2.f;g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
   g.sel=1;g.hand=0;g.actorFace=1;g.keyHints=true;
   auto series=[&](Phase p,const char* name,int n,int mode=0){
    string label=fmt("%s%d",name,take);loop(label.c_str(),p,n,mode);
   };
   using P=Phase;
   g.setPhase(P::Bottle);
   series(P::Bottle,"rackIn",60);series(P::Bottle,"rackIdle",300);
   series(P::Bottle,"rackMove",180,1);series(P::Bottle,"rackRead",200,2);
   series(P::Bottle,"rackVoice",120);
   g.setPhase(P::Hand);g.firstHand=true;g.handEnter=0;
   series(P::Hand,"fanIn",60);series(P::Hand,"fanIdle",300);
   series(P::Hand,"fanMove",190,3);series(P::Hand,"fanFast",120,4);
  }
#ifndef __vita__
  closeProof();
#endif
#ifdef PGST_METER
  if(report.cancelled)return 0;
#endif
  require(total==4590,"frame count");
  log("SELECTION frames=%d failures=%d",total,fails);
  return fails||g.words.misses||g.p.art.missing||g.sound.misses?6:0;
 }
};
}
