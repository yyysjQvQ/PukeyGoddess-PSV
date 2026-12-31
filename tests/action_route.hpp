// Real input, renderer, movie worker, display and pacing. All state belongs to
// the isolated performance title. Never read or save a player's campaign.
#pragma once
#include "choice_meter.hpp"
namespace pg {
struct ActionRoute {
 Game& g;
 ChoiceReport& report;
 int run(){
  using P=Phase;
  if(!g.p.world.load())return 9;
  g.p.art.warm(true);
  report.reserveActions();
  FramePacer pacer;
  unsigned frames=0;
  for(int take=0;take<3;++take){
   for(int card:{Check,Flip,DoubleDrink,Multiply,Smash,Bell,Cool,Doping,Reset}){
    g.live=Record{};g.opts=Options{};g.opts.effects=take==2?2:1;
    g.opts.fpsLimit=60;g.opts.animation=1;g.profile.seenHelp=7;g.profile.hasIntro=1;
    g.profile.level=14;g.profile.coins=2500;g.run.firstWin=1;g.run.round=6;
    g.run.tier=1+take;g.run.look=take;g.run.candles=3;
    g.run.soul[Lust]=1;g.run.soul[Pride]=1;g.layer=Layer::None;g.beginDuel();
    auto& d=g.d;d.cap=50;d.fcap=55;d.player=take==2?35:15;d.femme=12;d.drinks=3;
    g.visualF=d.femme;g.visualP=d.player;d.rules[0]=Twice;d.rules[1]=0;
    d.bottles[0]=1;d.bottles[1]=6;d.bottles[2]=2;d.tallyBottles();
    d.count=0;d.chosen=0;d.handMax=4;d.add(card);d.add(DoubleDrink);d.add(Cool);d.add(Check);
    d.cups[0]={1,1,0,0,1};d.cups[1]={1,1,0,0,1};d.cups[2]={2,5,0,0,1};
    if(take==1||card==Multiply)d.cups[0].known=1;
    g.t=g.time=g.stageTime=2.f;g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
    g.sel=1;g.hand=0;g.actorFace=1;g.keyHints=true;
    g.setPhase(P::Hand);g.firstHand=true;g.handEnter=0;
    if(d.status(g.profile,g.run,0)!=Usable)return 8;
    bool used=false,acted=false;int tail=0;
    const auto prior=report.row[0].frames;
    const auto stamp=report.row[0].elapsed;
    for(int i=0;i<1400;i++){
     u64 start=micros();
     SceCtrlData pad{};
     if(sceCtrlPeekBufferPositive(0,&pad,1)>0&&(pad.buttons&SCE_CTRL_START)){
      report.cancelled=true;return 0;
     }
     Input in;
     if(!acted){
      if(g.phase==P::Hand&&i==53)in.pressed=Ok;
      if(g.phase==P::Target){
       if(i==77)in.pressed=Right;
       if(i==91)in.pressed=Left;
       if(i==111)in.pressed=Ok;
      }
     }
     if(g.phase==P::FlipCoin&&g.pt>.81f)in.pressed=Ok;
     in.held=in.pressed;g.step(in,1.f/60);
     if(g.screen!=Screen::Battle||g.layer!=Layer::None)return 8;
     gpu::markFrame(++frames,u32(g.screen),u32(g.layer),u32(g.phase),g.p.art.bytes);
     if(g.phase==P::Skill)acted=true;
     if(g.phase==P::Skill&&!g.closingTarget())used=true;
     bool done=acted&&(g.phase==P::Hand||g.phase==P::Glass||g.phase==P::Reveal);
     g.render();gpu::present();
     bool synced=g.syncAtmosphere();
     bool compact=synced&&g.battleLoad.compact&&g.run.look==2&&
                g.opts.effects==2&&g.p.world.quality==Quality::Fast&&g.p.art.redEdge.handle;
     if(gpu::frameCost().skips)return 8;
     pacer.finish(start,60);
     report.timeAction(g.phase,take,u32(micros()-start),synced,compact);
     if(done&&++tail>=12)break;
    }
    if(!used||tail!=12||report.row[0].frames<=prior||report.row[0].elapsed<=stamp)return 8;
    log("ACTION look=%d id=%d frames=%u time_us=%llu",take,card,report.row[0].frames-prior,
        (unsigned long long)(report.row[0].elapsed-stamp));
   }
  }
  return frames==10644?0:8;
 }
};
}
