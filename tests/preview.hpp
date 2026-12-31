#pragma once
#include "game.hpp"
#include "walk.hpp"
#ifdef __vita__
#include <vitasdk.h>
#endif
namespace pg {
// A reproducible first encounter. These are ordinary inputs, with an offline
// audio clock. Native preview frames come from the front buffer after GXM.
struct Preview {
 Game&g;
 bool dry=false,failed=false;
 int frames=0;
 FILE* audio=nullptr;
 string folder{};
 void check(bool test,const char* what){
  if(!test&&!failed){
   log("PREVIEW failed at %d: %s; screen=%d phase=%d layer=%d",frames,what,int(g.screen),int(g.phase),int(g.layer));
   failed=true;
  }
 }
 void frame(u32 button=0,float right=0,float forward=0,float turn=0,float tilt=0){
  if(failed)return;
  Input in;in.held=in.pressed=button;in.lx=right;in.ly=-forward;in.rx=turn;in.ry=tilt;
  g.step(in,1.f/30);
  if(!dry){
   g.render();
   string out=folder+fmt("/frame%05d.ppm",frames);
#ifdef __vita__
   gpu::present();
   gpu::capture(out.c_str());
#else
   if(frames%30==0)gpu::capture(out.c_str());
   gpu::present();
#endif
   int16_t pcm[3200];
   g.sound.mix(pcm,1024);g.sound.mix(pcm+2048,576);
   check(fwrite(pcm,sizeof(int16_t),3200,audio)==3200,"write pcm");
  }
  frames++;
  if(frames%180==0)log("preview %d frames, screen %d, phase %d",frames,int(g.screen),int(g.phase));
  check(frames<8600&&g.running,"runtime");
 }
 void wait(float s){for(int i=0;i<int(s*30+.5f)&&!failed;++i)frame();}
 void skip(){
  frame(Start);wait(.53f);frame(Left);wait(.43f);frame(Ok);
 }
 void toward(int target){
  for(int i=0;i<3&&g.glass!=target&&!failed;i++){frame(Right);wait(.18f);}
 }
 void finishScene(Story id){
  while(g.screen==Screen::Script&&g.story==id&&!failed){
   const Cue&c=g.lines[g.current];
   check(c.answers.empty(),"unexpected choice");
   float waitFor=id==Story::Intro?2.45f:max(1.95f,g.voiceLen+.35f);
   if(c.view=="soul-rank"||c.view=="soul-result")waitFor=3.10f;
   frame(c.view!="wave"&&c.duration<=0&&g.fully&&g.cueTime>waitFor?u32(Ok):0u);
  }
  check(g.screen==Screen::Explore,"back in bar");
 }
 void settle(){
  while(!failed&&g.screen==Screen::Battle){
   if(g.layer==Layer::Guide){wait(1.63f);frame(Ok);continue;}
   if(g.phaseLen>0){frame();continue;}
   auto& d=g.d;
   if(g.phase==Phase::Bottle||g.phase==Phase::Rules){
    log("turn %d player=%d foe=%d bottles %d/%d/%d",d.turn,d.player,d.femme,d.bottles[0],d.bottles[1],d.bottles[2]);
    wait(2.37f);
    if(g.phase==Phase::Bottle&&d.turn==1&&!d.changes){
     frame(Down);wait(1.30f);check(g.bottleFocus==1&&g.boardFlip==1,"read bottle");
     frame(Left);wait(1.05f);frame(Back);wait(.52f);
    }
    if(g.phase==Phase::Bottle&&d.turn==2&&!d.changes&&d.count>0){
     frame(Up);check(g.layer==Layer::Inspect,"inspect cards");wait(1.38f);
     if(d.count>1){frame(Right);wait(1.18f);}
     frame(Back);wait(.5f);
    }
    if(g.phase==Phase::Bottle&&d.turn>1&&!d.changes&&d.bottles[0]==1&&d.bottles[1]==1&&d.bottles[2]==1)frame(Square);
    else frame(Ok);
   }else if(g.phase==Phase::Hand){
    wait(d.usedCards?.61f:1.55f);
    int checkAt=-1;
    if(!d.usedCards)for(int i=0;i<d.count;i++)if(d.cards[i].id==Check&&d.status(g.profile,g.run,i)==Usable){checkAt=i;break;}
    if(checkAt>=0){
     for(int i=0;i<d.count&&g.hand!=checkAt&&!failed;i++){frame(Right);wait(.37f);}
     frame(Ok);
    }else frame(Square);
   }else if(g.phase==Phase::Target){
    wait(.9f);frame(Ok);
   }else if(g.phase==Phase::Glass){
    wait(1.2f);
    if(d.turn==1){
     frame(Tri);wait(1.24f);check(g.seeTable(),"status shows bottles");frame(Back);wait(.5f);
    }
    if(d.cups[g.glass].known&&d.cups[g.glass].power>=5){toward((g.glass+1)%3);wait(.58f);}
    frame(Ok);
   }else if(g.phase==Phase::Discard){wait(.65f);frame(g.discardCount==g.d.count-g.d.handMax?Square:g.discardMask&(1u<<g.hand)?Right:Ok);}
   else check(false,"unknown phase");
  }
  log("result %d player=%d foe=%d coins=%d time=%.1f",g.outcome,g.d.player,g.d.femme,g.profile.coins,frames/30.f);
  check(g.screen==Screen::Result&&g.outcome==Victory,"win");
 }
 void stairTour(){
  // Separately labelled capture of the post-loss level. Set up one scene
  // with two candles remaining, then use only controls until the next round.
  log("Stair chapter starts at frame %d",frames);
  g.run.prepareVisit(g.rng,g.profile,true,false);g.lifeBefore=3;g.run.candles=2;
  g.play(Story::Loss);
  for(int j=0;j<int(g.lines.size());++j)if(g.lines[j].view=="life"){g.cue(j);break;}
  check(g.backdrop=="life","post-loss candle cue");
  while(g.screen==Screen::Script&&g.story==Story::Loss&&!failed){
   frame(g.layer==Layer::Guide||(g.showingLevel()&&g.cueTime>2.65f)?u32(Ok):0u);
  }
  check(g.screen==Screen::Explore&&g.visit.room==1,"tour start");
  Sticks<Preview> s{*this,g};wait(.66f);
  s.look(-45,-8,.42f);wait(.77f);s.aim(s.find(Place::Mirror));wait(1.34f);
  s.look(-158,2,.52f);s.aim(s.find(Place::Bar));wait(.72f);frame(Ok);
  check(g.visit.room==1&&g.visit.x> -1320&&g.screen==Screen::Explore,"tour landing");
  wait(.73f);s.look(30,34);s.go(-980,-287,.60f);
  s.look(3,34,.43f);wait(.68f);s.look(30,31,.54f);
  s.go(-620,-79,.68f);s.look(30,0,.5f);s.go(-530,-27,.58f);
  s.aim(s.find(Place::Bar));s.report("stair tour");wait(.71f);frame(Ok);
  check(g.screen==Screen::Script&&g.story==Story::WelcomeBack,"tour return");
  wait(2.77f);
 }
 int run(bool simulate=false){
  dry=simulate;
#ifdef __vita__
  folder=string(userdir)+"preview";sceIoMkdir(folder.c_str(),0777);
#else
  folder="build/screens";
#endif
  if(!dry){audio=fopen((folder+"/audio.pcm").c_str(),"wb");if(!audio)return 15;}
  Input tap;tap.held=tap.pressed=Ok;
  check(g.screen==Screen::Disclaimer,"disclaimer at boot");
  for(int n=0;n<18;++n)g.step(Input{},1.f/30);
  g.step(tap,1.f/30);
  check(g.screen==Screen::Notice,"preserve the game warning after the disclaimer");
  g.step(tap,1.f/30);g.step(tap,1.f/30);
  check(g.screen==Screen::Title,"title");
  wait(3.2f);frame(Ok);wait(1.75f);frame(Ok);wait(.3f);
  check(g.screen==Screen::Opening,"opening");
  wait(g.openingLead+.13f);
  check(g.screen==Screen::Script&&g.story==Story::Intro,"welcome directly enters the prologue");
  finishScene(Story::Intro);log("Start entrance walk frame %d",frames);
  check(g.screen==Screen::Explore&&g.introBattle,"street to bar");
  Sticks<Preview> s{*this,g};wait(1.98f);
  s.entrance();wait(1.14f);s.crossThreshold();
  check(g.screen==Screen::Script&&g.story==Story::Meet,"first conversation");log("First dialogue frame %d",frames);
  wait(2.3f);skip();
  settle();
  // Let the first line type out naturally when the result panel
  // has already yielded to the dialogue. Confirm only a pending result.
  wait(g.resultLead()+.43f);frame(g.screen==Screen::Result?u32(Ok):0u);wait(1.75f);
  check(g.screen==Screen::Script&&g.story==Story::FirstWin,"first win board");
  for(int j=0;j<20&&!g.showingLevel()&&g.screen==Screen::Script;j++){
   frame(Ok);if(!g.showingLevel())wait(.95f);
  }
  check(g.showingLevel(),"level after dialogue");wait(1.80f);
  if(g.layer==Layer::Guide){wait(1.2f);frame(Ok);}
  wait(1.6f);frame(Ok);
  check(g.screen==Screen::Explore,"exploration");log("Start victory walk frame %d",frames);wait(2.28f);
  s.look(-166,1);s.go(-110,5);
  s.look(99,16);wait(.44f);s.go(115,-13);
  s.look(144,17);wait(1.15f);s.report("paintings");
  int index=-1;
  for(int i=0;i<(int)g.points.size();++i)if(g.points[i].kind==Place::FirstSoul&&g.run.cost(g.points[i].id)<=g.profile.coins){index=i;break;}
  check(index>=0,"soul");
  if(!failed){
   auto point=g.points[index];s.look(point.x<g.visit.x?179.f:1.f,0.f);
   s.go(point.x,point.y);s.aim(index);s.report("soul");
  }
  wait(1.4f);frame(Ok);
  check(g.screen==Screen::Soul,"inspect soul");log("Inspect soul frame %d",frames);wait(3.1f);
  int before=g.profile.coins;frame(Ok);
  check(g.screen==Screen::Script&&g.story==Story::AcquireSoul&&g.profile.coins<before,"buy soul");
  finishScene(Story::AcquireSoul);wait(2.12f);
  log("Soul result closed frame %d",frames);
  s.look(-90,0);s.go(3,10);s.aim(s.find(Place::Femme));s.report("back at bar");
  wait(.94f);frame(Ok);
  check(g.screen==Screen::Bar,"bar");
  wait(.92f);frame(Down);wait(.37f);frame(Down);wait(1.f);frame(Ok);wait(1.5f);
  check(g.screen==Screen::Script&&g.story==Story::DrinkTogether&&g.lines[g.current].view=="first","toast selection");
  frame(Ok);wait(3.75f);
  check(g.screen==Screen::Script&&g.story==Story::DrinkTogether,"toast");
  finishScene(Story::DrinkTogether);wait(2.75f);
  if(!failed){
   // Walk the long way around the end of the bar. No fast travel,
   // camera writes or injected collectibles in this part of the recording.
   log("Notebook walk starts at frame %d",frames);
   Sticks<Preview> tour{*this,g};
   int rabbit=g.visit.rabbit;
   auto findRabbit=[&](){
    int target=tour.find(Place::Rabbit);
    if(failed)return;
    log("Rabbit position %d frame %d",rabbit,frames);
    auto point=g.points[target];
    tour.go(point.x,point.y);tour.aim(target);
    int before=g.profile.coins;
    wait(1.25f);frame(Ok);wait(3.35f);
    check(g.screen==Screen::Memo&&g.profile.coins==before+50&&g.noteSeen(0),"rabbit and first tip");
    frame(Back);wait(.77f);check(g.screen==Screen::Explore,"back from rabbit");
   };
   if(rabbit==1||rabbit==2){
    tour.look(177,0);findRabbit();tour.look(0,0);tour.go(3,10);
   }
   tour.look(0,0);tour.go(479,24);tour.look(-90,0);tour.go(479,-185);
   tour.look(-145,0);tour.go(410,-275);
   if(rabbit==5||rabbit==8){
    tour.look(-120,-5);findRabbit();tour.look(170,1);tour.go(410,-275);
   }
   tour.go(243,-314);
   if(rabbit==3||rabbit==4){
    tour.look(180,0);tour.go(116,-314);
    if(rabbit==3)tour.go(-120,-314);
    findRabbit();tour.look(0,0);
    if(rabbit==3)tour.go(-120,-314);
    tour.go(243,-314);
   }
   tour.go(226,-261);
   tour.aim(tour.find(Place::Notebook));tour.report("book pile");
   wait(1.48f);frame(Ok);
   check(g.layer==Layer::Book&&g.tab==1,"read by the stack");
   log("Notebook open frame %d memos=%05x",frames,g.profile.memos);
   wait(1.7f);
   check(g.noteSeen(g.page),"found note visible on first page");
   if(g.noteSeen(g.page)){
    frame(Ok);wait(2.46f);check(g.bookDetail==g.page,"read unlocked memo");frame(Back);wait(.53f);
   }
   frame(Back);wait(1);
   check(g.screen==Screen::Explore&&g.layer==Layer::None,"leave notebook at the same spot");
   tour.look(-122,1);tour.go(104,-314);tour.look(180,1);tour.go(-97,-314);tour.go(-138,-267);
   tour.aim(tour.find(Place::Room));wait(1.7f);tour.report("locked room");
  }
  if(!failed)stairTour();
  check(!g.sound.gaps(),"stream underrun");
  if(audio)fclose(audio);
  log("Preview: %d frames / %0.3f sec, errors=%d",frames,frames/30.f,int(failed));
  return failed||g.sound.misses||g.words.misses||g.p.art.missing?16:0;
 }
};
}
