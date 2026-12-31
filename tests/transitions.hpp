#pragma once
#include "game.hpp"
#include "flipbooks.inc"
#include "journal_io.hpp"
namespace pg {
// Exercise the illustrations and effects skipped by the fast campaign tests.
// The fixtures use normal game steps, decoding, rendering and presentation.
// A cue is left on screen for at least 12 frames, longer on the two opening
// sequences. Count waiting frames separately from time spent on a game tick.
struct Transitions {
 Game&g;
 FramePacer pacer{};
 int frames=0,slow=0,worst=0,late=0,missing=0;
 int run(){
  using S=Story;
#ifdef __vita__
  if(!concurrentJournal())return 71;
#endif
  if(!g.p.world.load())return 2;
  g.p.art.warm(true);
#ifndef __vita__
  // A normal start, an immediate start and a start while the room is
  // being prepared must all expose exactly the same geometry to GXM.
  for(unsigned prefix:{1u,96u,512u,877u,878u}){
   const auto& original=g.p.world;
   World split;
   for(const auto& m:original.mats)split.mats.emplace(m.first,Tex{});
   // Match the packed material bindings without sharing texture handles.
   for(int i=0;i<Cabinet::count;++i)split.cabinet.loaded[i]=original.cabinet.loaded[i];
   if(!split.readGeometry(1437)||split.geometryRead!=1437||split.bindGeometry(1)||split.data)++missing;
   if(!split.readGeometry(0xffffffffu)||!split.bindGeometry(prefix)||split.data||
      !split.bindGeometry(3000)||!split.outlinesReady||
      split.scannedItems!=original.items.size()||split.scannedBytes!=original.baseBytes||
      split.baseBytes!=original.baseBytes||split.geometrySize!=original.geometrySize||
      split.geometrySize<=split.baseBytes||split.batches.size()!=93||split.batches.size()!=original.batches.size()||
      split.foreground.size()!=original.foreground.size()||
      memcmp(split.geometryData,original.data,original.geometrySize))++missing;
   // The geometry cursor ends at the original 878 ranges. The detail
   // suffix is bound once after it, including on an exact final prefix.
   if(split.items.size()!=original.items.size()||!split.bindGeometry(1)){
    ++missing;split.close();continue;
   }
   // The current LOD1 bank packs 340 opaque parts into 93 local batches.
   // Count bindings too, so a missing member cannot hide behind an unchanged group count.
   size_t packed=0;
   for(size_t i=0;i<split.items.size();i++){
    const auto& a=original.items[i];const auto& b=split.items[i];
    if(b.batch)++packed;
    if(a.metal!=b.metal||a.panel!=b.panel)++missing;
    if(b.panel>=0&&b.t!=&split.cabinet.image)++missing;
    if(bool(a.batch)!=bool(b.batch)||(a.batch&&b.batch&&
       a.batch-original.batches.data()!=b.batch-split.batches.data()))++missing;
    for(int q=0;q<2;q++){
     if(a.metalFirst[q]!=b.metalFirst[q])++missing;
     auto p=a.detail[q],r=b.detail[q];
     if(p.count!=r.count||(p.count&&memcmp(p.ptr,r.ptr,sizeof(u16)*p.count)))++missing;
    }
   }
   if(packed!=340)++missing;
   for(int k=0;k<23;k++){
    for(int q=0;q<2;q++)if(original.rims[k][q].ids!=split.rims[k][q].ids||
       original.rims[k][q].indices!=split.rims[k][q].indices)++missing;
    const auto& a=original.shapes[k];const auto& b=split.shapes[k];
    if(a.head.ni!=b.head.ni||a.head.nv!=b.head.nv||
       (a.head.ni&&memcmp(a.ind,b.ind,sizeof(u16)*a.head.ni))||
       (a.head.nv&&memcmp(a.v,b.v,sizeof(Vtx)*a.head.nv)))++missing;
   }
   split.close();
  }
  log("Room binding: 5 partial starts, %u batches, %d errors",unsigned(g.p.world.items.size()),missing);
#endif
  g.opts.autoText=0;
  g.profile.seenHelp=7;
  u64 start=micros();
  for(S seq:{S::Intro,S::Meet,S::Accept,S::Room,S::End2,S::End3,S::End8,S::End9,S::Intro,S::Meet}){
   int count=0;
   for(int index=0;!index||index<count;index++){
    int delay=0,peak=0;bool active=true;
    for(int tick=0;tick<(seq==S::Intro||seq==S::Meet?22:12);tick++){
     u64 now=micros();
     if(!tick){
      if(!index){g.play(seq);count=int(g.lines.size());}
      else g.cue(index);
     }
     Input pad;
     g.step(pad,1.f/30);
     if(g.screen!=Screen::Script||g.story!=seq||g.current!=index){active=false;break;}
     u64 step=micros();g.render();u64 draw=micros();gpu::present();
     int us=int(micros()-now);
     bool waiting=g.p.art.bank.find(tag(g.backdrop))&&!g.p.art.images.count(tag(g.backdrop));
     delay+=waiting;
     if(us>50000)log("FRAME n=%d story=%d cue=%d age=%d step %.1f draw %.1f present %.1f total %.1f",frames,int(seq),index,tick,
      (step-now)*.001f,(draw-step)*.001f,(now+us-draw)*.001f,us*.001f);
     peak=max(peak,us);worst=max(worst,us);slow+=us>50000;late+=us>33367;
     frames++;
#ifdef __vita__
     pacer.finish(now);
#endif
    }
    if(active&&delay>=12)++missing;
    log("Transition story=%d cue=%d %s %08x wait_frames=%d peak_ms=%.2f",int(seq),index,g.lines[index].view.c_str(),tag(g.lines[index].view),delay,peak*.001f);
   }
  }
  // Three different layer pairs, a threshold crossing, the final
  // idle pose and a strong-drink movie, reached via the real judgement.
  int scores=0,scorePeak=0,scoreLate=0,scoreSlow=0;
  struct Take{int tier,points,power,effects;const char* clip;int rule=NoRule;};
  for(auto k:{Take{1,0,1,1,"pair:judgeB"},Take{2,0,1,2,"pair:judgeA"},Take{2,26,1,2,"pair:judgeB"},
              Take{3,40,1,2,"pair:judgeC"},Take{4,5,1,2,"pair:idle"},Take{1,0,5,1,"T_FAM_RESULT_A_TYPEA_02"},
              Take{2,43,1,2,"pair:judgeB"},Take{2,43,1,2,"pair:judgeB",Twice},
              Take{2,25,1,2,"pair:judgeB",Twice},Take{2,43,5,2,"T_FAM_RESULT_A_TYPEB_02",Twice}}){
   g.layer=Layer::None;g.run=Run{};g.run.firstWin=1;g.run.tier=k.tier;g.run.look=k.tier-1;
   g.opts.effects=k.effects;g.opts.animation=1;g.beginDuel();
   auto& d=g.d;d.player=0;d.femme=k.points;d.cap=d.fcap=99;g.late=false;
   d.rules[0]=k.rule;d.rules[1]=NoRule;int m=d.multi();d.count=0;
   d.cups[0]={k.power==5?2:1,k.power*m,0,1,1};d.cups[1]={1,m,0,0,1};d.cups[2]={1,m,0,2,1};d.chosen=1;
   g.setPhase(Phase::Drink,4.53f);g.pt=2.43f;g.reacted=true;g.transition=g.tipTime=g.saveInd=0;
   int peak=0;u32 before=g.p.art.resultLoads;
   for(int f=0;f<112;f++){
    u64 now=micros();g.step(Input{},1.f/30);g.render();gpu::present();
    int us=int(micros()-now);
    if(g.phase==Phase::Judge){
     ++scores;scoreLate+=us>33367;scoreSlow+=us>50000;peak=max(peak,us);scorePeak=max(scorePeak,us);
    }
    frames++;worst=max(worst,us);slow+=us>50000;late+=us>33367;
#ifdef __vita__
    pacer.finish(now);
#endif
   }
   auto actual=g.famMotion(g.resultStrong()?FamMotion::ResultStrong:FamMotion::ResultWeak).clip;
   if(g.phase!=Phase::Judge||d.femme!=k.points+m||d.player!=k.power*m||strcmp(k.clip,actual)||(g.p.art.worker&&strcmp(k.clip,g.nextResult)))++missing;
   if(k.tier==1){
    int expected=k.power==5?6:Art::sleeveLight;
    if(g.scoreLighting(4,actual)!=expected||g.p.actor.grade!=4||g.p.art.grade!=4)++missing;
    if(k.power==5){
     const auto& movie=g.p.overlay.clip==tag(k.clip)?g.p.overlay:g.p.actor;
     if(movie.clip!=tag(k.clip)||movie.loadedGrade!=expected)++missing;
    }else{
     for(u32 id:{tag("scorePoseB01"),tag("scorePoseB10"),tag("scorePoseB13")})
      if(!g.p.art.images.count(id^(u32(expected)*0x3c6ef365u)))++missing;
    }
    log("Score exposure %s active=%d restored=%d foreground=%u",actual,expected,g.p.art.grade,g.p.art.resultLoads-before);
   }
   log("Score take %s grade=%d before=%d after=%d foreground=%u peak=%.2f",actual,g.p.art.grade,k.points,d.femme,g.p.art.resultLoads-before,peak*.001f);
  }
  log("Score checks frames=%d >33ms=%d >50ms=%d peak=%.2f foreground=%u",scores,scoreLate,scoreSlow,scorePeak*.001f,g.p.art.resultLoads);
  // Score through the first reaction using the same two grades that
  // appear in the story. A fixture also starts with a stale story time.
  for(int take=0;take<5;take++){
   bool lose=take==2;
   g.layer=Layer::None;g.run=Run{};g.run.firstWin=1;g.run.tier=1+take%2;g.run.look=g.run.tier-1;
   g.opts.effects=take>=3?2:1;g.opts.animation=1;g.run.candles=2;
   g.beginDuel();g.transition=g.tipTime=g.saveInd=0;g.viewTime=71.25f;
   auto& d=g.d;d.player=lose?19:0;d.femme=lose?0:8;d.cap=20;d.fcap=9;d.count=0;
   d.rules[0]=d.rules[1]=0;d.chosen=1;d.kiss=d.canDouble=0;
   d.cups[0]={1,1,0,1,1};d.cups[1]={1,1,0,0,1};d.cups[2]={1,1,0,2,1};
   g.setPhase(Phase::Drink,4.53f);g.pt=3.90f;g.reacted=true;g.late=false;
   int peak=0,lost=0,longFrames=0,poses=0,talk=0;u32 foreground=0;
   for(int f=0;f<235;f++){
    u64 now=micros();Input pad;
    if(g.screen==Screen::Result&&poses>=49)pad.pressed=Ok;
    u32 before=g.p.art.foregroundLoads;
    g.step(pad,1.f/30);
    if(g.screen==Screen::Script&&talk==0){
     if(g.viewTime!=0||g.story!=(lose?S::Loss:S::Win))++missing;
    }
    g.render();gpu::present();
    int us=int(micros()-now);
    bool focus=g.screen==Screen::Result||g.screen==Screen::Script;
    if(focus){
     if(g.screen==Screen::Result){++poses;foreground+=g.p.art.foregroundLoads-before;}
     else ++talk;
     if(us>33367)log("Reaction delay take=%d frame=%d screen=%d %.2f ms",take,f,int(g.screen),us*.001f);
     peak=max(peak,us);lost+=us>33367;longFrames+=us>50000;
    }
    frames++;worst=max(worst,us);slow+=us>50000;late+=us>33367;
#ifdef __vita__
    pacer.finish(now);
#endif
    if(talk==22)break;
   }
   if(poses<45||talk!=22||g.outcome!=(lose?Defeat:Victory))++missing;
   log("Reaction take=%d tier=%d frames=%d dialogue=%d >33ms=%d >50ms=%d peak=%.2f foreground=%u",
       take,g.run.tier,poses,talk,lost,longFrames,peak*.001f,foreground);
  }
  // A full bar with all six hosts. Sweep the camera around the detailed
  // armour, then read the offer, decline and greet the bartender.
  {
   int peak=0,lost=0,longFrames=0,triangles=0,submissions=0,reads=0,chat=0;
   g.layer=Layer::None;g.run=Run{};g.run.firstWin=1;g.introBattle=0;
   g.opts.effects=1;g.opts.fov=80;g.visit=Visit{};
   for(int i=0;i<6;i++)g.visit.offers[i]=i==2?Dareka:Pride;
   g.openBar(true);int armor=-1;
   for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::FirstSoul&&g.points[i].owner==9)armor=i;
   if(armor<0||!g.p.world.shapes[9].t||!g.p.world.rim.handle)++missing;
   if(armor>=0)g.moveTo(armor);
   for(int f=0;f<360;f++){
    u64 now=micros();Input pad;
    if(f<120)pad.rx=f<30||f>=90?-.45f:.45f;
    if(f==121&&armor>=0)g.moveTo(armor);
    if(f==152||f==288)pad.pressed=Ok;
    if(f==240)pad.pressed=Back;
    if(f==252)pad.pressed=Square;
    g.step(pad,1.f/30);g.render();gpu::present();
    reads+=g.screen==Screen::Soul;chat+=g.screen==Screen::Bar;
    triangles=max(triangles,g.p.world.tris);submissions=max(submissions,g.p.world.calls);
    int us=int(micros()-now);
    if(us>33367)log("Search delay %d screen=%d us=%d draws=%d tris=%d",f,int(g.screen),us,g.p.world.calls,g.p.world.tris);
    peak=max(peak,us);lost+=us>33367;longFrames+=us>50000;
    frames++;worst=max(worst,us);slow+=us>50000;late+=us>33367;
#ifdef __vita__
    pacer.finish(now);
#endif
   }
   if(reads!=88||chat!=72)++missing;
   log("Search details frames=360 offer=%d bar=%d >33ms=%d >50ms=%d peak=%.2f max_draws=%d max_tris=%d",
      reads,chat,lost,longFrames,peak*.001f,submissions,triangles);
  }
  log("TRANSITIONS frames=%d wall=%.2f >33ms=%d >50ms=%d worst_ms=%.2f missing=%d",frames,elapsed(start),late,slow,worst*.001f,missing);
  return missing||frames<600?24:0;
 }
};
}
