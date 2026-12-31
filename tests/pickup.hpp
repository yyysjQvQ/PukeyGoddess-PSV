#pragma once
#include "game.hpp"
namespace pg {
// Exercise the three separate clocks at confirmation. The nine 24 Hz
// glass poses, game input and camera are independent of the candle light.
static int pickupChecks(Game& g){
 using P=Phase;
 if(!g.p.world.load())return 9;
 unsigned faults=0;
 auto check=[&](bool ok,const char* s){if(!ok&&++faults<16)log("FAIL pickup %s",s);};
 g.p.art.warm(true);
 const auto uploads=Tex::uploads;
 for(const char* key:flips::GLASS_A_TYPEA_SELECT_cells)
  check(g.p.art.images.count(tag(key))!=0,"all nine selection pictures ready before input");
 for(int grade:{0,1,2,4,6}){
  g.p.art.grade=grade;
  for(const char* key:flips::GLASS_A_TYPEA_SELECT_cells)check(g.p.art.get(tag(key))!=nullptr,"art");
 }
 check(Tex::uploads==uploads,"no selection picture uploads under any table light");
 log("Pickup first-use images %u",Tex::uploads-uploads);
 g.p.art.grade=0;
 int frames=0,held=0;
 Bytes ref,now;
 for(int look:{0,1,2,3}){
  g.live=Record{};g.opts=Options{};g.opts.animation=1;g.opts.effects=2;
  g.opts.fpsLimit=60;g.device.quality=Quality::Fast;g.profile.seenHelp=7;g.profile.hasIntro=1;
  g.profile.level=14;g.profile.coins=811;g.run.firstWin=1;g.run.round=6;g.run.tier=1;g.run.look=look;g.run.candles=3;
  g.layer=Layer::None;g.beginDuel();
  auto& d=g.d;d.turn=1+look;d.cap=25;d.fcap=18;d.player=look*6;d.femme=look*2;d.drinks=3;
  g.visualF=d.femme;g.visualP=d.player;d.rules[0]=0;d.rules[1]=0;
  d.bottles[0]=1;d.bottles[1]=1;d.bottles[2]=6;d.tallyBottles();
  d.count=0;d.chosen=0;d.needed=1;d.breakCup=false;d.handMax=4;d.add(Check);
  d.cups[0]={1,1,0,0,1};d.cups[1]={1,1,look==1?1:0,0,1};d.cups[2]={2,5,0,0,1};
  g.hand=0;g.actorFace=1;g.keyHints=true;g.setPhase(P::Glass);g.glass=1;
  g.t=g.time=g.stageTime=2.1f;g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
  g.dt=1/60.f;g.pt=.64f;
  check(g.lampRate()==12,"glass at rest");
  for(int i=0;i<97;i++){
   if(i==2){g.selectGlass(0);check(g.phase==P::Reveal&&g.picking(),"confirm cup");}
   if(i==3)check(g.syncAtmosphere()&&g.lampRate()==12,"still before hand moves");
   if(i==5){g.opts.fpsLimit=30;check(!g.syncAtmosphere(),"30 fps");g.opts.fpsLimit=60;}
   if(i==7){g.layer=Layer::Pause;check(!g.syncAtmosphere(),"pause");g.layer=Layer::None;}
   if(i==9){d.breakCup=true;check(!g.syncAtmosphere(),"shatter");d.breakCup=false;}
   if(i==10){g.transition=.12f;check(!g.syncAtmosphere(),"fade");g.transition=0;}
   if(i==11){g.opts.effects=0;check(!g.syncAtmosphere(),"effects off");g.opts.effects=2;}
   if(i==14)++g.visualP;
   if(i==15)g.visualP+=.5f;
   if(i==16)g.visualP=float(d.player);
   if(i==17)++g.visualF;
   if(i==18)g.visualF=float(d.femme);
   if(i==32)check(g.lampRate()==24,"moving pickup camera");
   if(i==45)check(g.lampRate()==12,"settled after pickup");
   ++g.frame;
   const auto before=g.p.reuseCount;
   g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();
   if(g.p.reuseCount>before)++held;
   g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
   if(now!=ref&&faults<5)log("Different pickup %d %d",look,i);
   check(now==ref,"identical score, shadow, label and cup");
   g.p.allowReuse=true;g.render();gpu::present();++frames;
   g.t+=g.dt;g.time+=g.dt;g.stageTime+=g.dt;g.pt+=g.dt;
  }
 }
 check(held>=188,"holding stable tables while the cup moves");
 log("Pickup frames=%d held=%d faults=%u",frames,held,faults);
 return faults?36:0;
}
}
