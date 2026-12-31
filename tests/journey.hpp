#pragma once
#include "game.hpp"
#include "score_pose.hpp"
#include "perf.hpp"
#if defined(PGST_CHOICES) || !defined(__vita__)
#include "selection.hpp"
#endif
#ifdef PGST_PREFETCH_TEST
#include "prefetch.hpp"
#endif
#if !defined(__vita__) || defined(PGST_TRANSITIONS)
#include "transitions.hpp"
#endif
#include "walk.hpp"
#ifndef __vita__
#include "coverage.hpp"
#include "recovery.hpp"
#include "achievements.hpp"
#include "portraits.hpp"
#include "roam.hpp"
#include "motion.hpp"
#endif
#if !defined(__vita__) || defined(PGST_CAMPAIGN)
#include "campaign.hpp"
#endif
#if !defined(__vita__) || defined(PGST_PREVIEW)
#include "preview.hpp"
#include "comparison.hpp"
#endif
namespace pg {
struct Rig{
 Game&g;
 int count=0,failures=0;
 void check(bool value,const char*s){if(!value){log("TEST FAILED %s",s);failures++;}}
 void render(const char*name=nullptr){
  g.render();
#ifndef __vita__
  if(name)gpu::capture(fmt("build/screens/%s.ppm",name).c_str());
  gpu::present();
#else
  gpu::present();
  if(name)gpu::capture(fmt("ux0:data/PGST00001/%s.ppm",name).c_str());
#endif
  ++count;
 }
 void input(u32 button=0,float dt=.04f,bool paint=false){
  Input i;i.pressed=i.held=button;
  g.step(i,dt);if(paint)render();
 }
 void pass(float time){while(time>0){float step=min(.08f,time);input(0,step);time-=step;}}
 void shot(const char*name,float delay=.3f){pass(delay);render(name);}
 void screens();
 void walkTest();
 void launch();
 void recorded();
#ifndef __vita__
 // Exercise real gameplay cameras at each selectable colour stage, before and
 // after revealing the painting. No dummy sprites or test-only draw calls.
 void lighting(){
  if(!g.p.world.data)check(g.p.world.load(),"lighting geometry");
  g.live=Record{};g.opts.speed=3;g.opts.autoText=0;g.opts.animation=1;
  g.layer=Layer::None;g.profile.seenHelp=15;g.profile.hasIntro=1;
  g.profile.coins=216;g.run.firstWin=1;g.introBattle=0;
  g.run.tier=3;g.run.keys=7;g.play(Story::Fragment);
  int index=-1;
  for(int j=0;j<int(g.lines.size());++j)if(g.lines[j].view=="fragment-pick")index=j;
  check(index>=0,"fragment wait available");if(index<0)return;
  g.cue(index);g.sound.hush();g.speakTime=0;
  auto variants=[&](int kind){
   for(int effect:{0,1,2})for(int look=0;look<=4;++look)for(int seen:{0,2}){
    g.opts.effects=effect;g.run.look=look;g.run.paintings=seen;
    g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
    g.pt=g.t=g.viewTime=g.stageTime=g.time=1.5f;g.focusTime=.4f;
    render(fmt("stage-%s-%d-%d-%d",kind==2?"cup":kind==1?"counter":"pick",effect,look,seen).c_str());
    int grade=effect==2&&look>0&&look<3?look:(kind!=1&&effect?4:0);
    check(g.p.actor.grade==grade&&g.p.art.grade==grade,"matching stage and actor lighting");
    check(g.p.world.calls>0,"visible bar composition");
    if(kind==1)check(g.p.world.calls==(seen?2:1),"counter painting layer follows discovery");
   }
  };
  variants(0);
  g.play(Story::End7);index=-1;
  for(int j=0;j<int(g.lines.size());++j)if(g.lines[j].view=="limit-board")index=j;
  check(index>=0,"limit board scene available");if(index<0)return;
  g.cue(index);g.sound.hush();g.speakTime=0;
  variants(1);
  g.run.look=0;g.run.paintings=0;g.run.keys=0;g.run.tier=1;g.layer=Layer::None;
  g.d=Duel{};g.beginDuel();g.sound.hush();g.speakTime=0;
  g.d.cups[0]={1,1,0,0,1};g.d.cups[1]={1,1,0,0,1};g.d.cups[2]={2,5,0,0,1};
  g.actorFace=1;g.glass=0;g.camTilt=0;g.setPhase(Phase::Glass);
  variants(2);
  log("Stage coverage: 3 cameras x 3 effect settings x 5 looks x 2 painting states");
 }
#endif

 void lipTest(){
#include "../src/mouth.inc"
  g.sound.hush();g.p.actor.grade=g.p.art.grade=0;g.p.actor.bottom=H;
  g.screen=Screen::Bar;g.saying="test";g.speakLength=g.speakTime=1;
  int tested=0;
  for(const auto&m:shapes){
   const string movie=fmt("T_FAM_STANDBY_A_TYPEA_%02d",m.face);
   for(int variant=0;variant<=2;++variant){
    int i=0;
    for(;i<48&&m.alt[i]!=variant;++i){}
    if(i==48)continue;
    auto sprite=fmt("T_FamMouth_STANDBY_A_TYPEA_%02d_A%d",m.face,m.level);
    if(variant)sprite+=fmt("_V%d",variant);
    Bytes buf,rgba;
    bool ok=g.p.art.bank.bytes(tag(sprite),buf)&&buf.size()>8;
    check(ok,"mouth source");if(!ok)continue;
    int w=get16(buf.data()),h=get16(buf.data()+2);rgba.resize(w*h*4);
    Tex raw{};
    ok=decompress(buf.data()+8,buf.size()-8,rgba.data(),rgba.size())&&gpu::create(raw,w,h);
    check(ok,"mouth upload");if(!ok)continue;
    gpu::upload(raw,rgba.data(),w,h);
    Bytes levelFour(rgba.size());
    applyActorLUT(levelFour.data(),w*h,3,rgba.data());
    check(levelFour==rgba,"level four retains every mouth colour and alpha");
    // Alongside the raw and repaired pair, sample every active character
    // lighting curve at the exact same film frame and articulation.
    constexpr int grades[]={0,0,1,2,4,5,6};
    for(int fixed=0;fixed<(m.face<=5?7:2);fixed++){
     g.p.actor.grade=g.p.art.grade=grades[fixed];
     const int reads=g.p.actor.syncs+g.p.actor.prepared+g.p.actor.hits;
     g.sound.curve.assign(8192,u8(fixed?m.level:0));
     g.p.begin();g.p.rect(0,0,W,H,ink);
     g.femme(movie,(i+.2f)/24.f,-480,-164,1920,1080,true);
     check(g.p.actor.index==i&&g.p.actor.loadedGrade==grades[fixed],"movie frame registration and light");
     if(fixed)check(reads==g.p.actor.syncs+g.p.actor.prepared+g.p.actor.hits,"held face must not decode twice");
     if(!fixed)gpu::quad(raw,-480+m.left*.5f,-164+m.y[i]*.5f,m.width*.5f,m.height*.5f,white,0,0,0,w,h);
     g.p.finish();
     string file=fixed<2?fmt("lip-%02d-%d-%d-%d.ppm",m.face,m.level,variant,fixed):
                          fmt("lip-%02d-%d-%d-g%d.ppm",m.face,m.level,variant,grades[fixed]);
#ifdef __vita__
     gpu::present();gpu::capture((string(userdir)+file).c_str());
#else
     gpu::capture(("build/screens/"+file).c_str());gpu::present();
#endif
     ++count;
    }
    ++tested;gpu::wait();gpu::destroy(raw);
   }
  }
  g.p.actor.grade=g.p.art.grade=0;
  g.sound.curve.clear();g.saying.clear();g.speakTime=g.speakLength=0;
  check(tested==24,"full set of mouth variants");
  log("Lip comparison: %d pairs with matched actor frame and mouth pose",tested);
 }
 void edgeTest(){
  Tex ref{};
  check(gpu::create(ref,800,450),"reference action surface");
  if(!ref.handle)return;
  Bytes compressed,pixels(800*450*4);
  for(int n=0;n<12;n++){
   auto name=fmt("Player_Drink%d",n);
   bool ok=g.p.art.bank.bytes(tag(name),compressed)&&compressed.size()>8&&
    decompress(compressed.data()+8,compressed.size()-8,pixels.data(),pixels.size());
   check(ok,"decode untrimmed player frame");if(!ok)break;
   // Full-canvas reference with the constant clear cell at (0,0) keyed
   // away. Compare this with the compact upload and its clamped edges.
   const u8 field[4]={pixels[0],pixels[1],pixels[2],pixels[3]};
   check(field[0]==0&&field[1]==15&&field[2]==39&&field[3]==32,"hand clear field");
   for(size_t j=0;j<pixels.size();j+=4)
    if(!memcmp(pixels.data()+j,field,4))pixels[j+3]=0;
   gpu::upload(ref,pixels.data(),800,450);
   for(int compact=0;compact<=1;compact++){
    g.p.begin();g.p.rect(0,0,W,H,rgb(192,96,60));
    for(int col=0;col<6;col++)g.p.rect(col*160,0,80,H,rgb(5,63,142));
    if(compact)g.p.img(name,0,0,W,H);
    else gpu::quad(ref,0,0,W,H,white,0,0,0,800,450);
    g.p.finish();
    string f=fmt("edge-%02d-%d.ppm",n,compact);
#ifdef __vita__
    gpu::present();gpu::capture((string(userdir)+f).c_str());
#else
    gpu::capture(("build/screens/"+f).c_str());gpu::present();
#endif
    ++count;
   }
  }
  gpu::wait();gpu::destroy(ref);
 }
};
#include "recorded.hpp"
#include "launch.hpp"
inline void Rig::screens(){
 using S=Screen;using P=Phase;
 shot("00-notice",1.3f);input(Ok);shot("03-op",1.2f);input(Ok);shot("01-title",1.35f);
 input(Ok);shot("02-difficulty");input(Ok);render();pass(.5f);shot("03-door",.46f);
 input(Ok);shot("04-intro",2.4f);
 g.opts.speed=3;g.play(Story::Meet);shot("05-talk",.45f);
 g.profile.seenHelp=7;g.profile.hasIntro=1;g.profile.level=14;g.profile.coins=1286;g.run.candles=3;g.run.tier=2;g.run.round=4;
 g.run.soul[Lust]=1;g.run.soul[Pride]=1;g.run.soul[Greed]=2;
 g.beginDuel();shot("06-round",.75f);pass(1.25f);shot("07-bottle",.8f);
 g.d.player=16;g.d.femme=25;g.d.rules[0]=Twice;g.d.drinks=2;g.d.roll(g.profile,g.run,g.rng);shot("08-bottle",1.1f);
 {
  Duel keep=g.d;int selected=g.sel;
  g.d.count=0;for(int a:{1,4,8,7,9})g.d.add(a);
  input(Up);input(Right);input(Right);for(int i=0;i<16;++i)input(0);shot("08-inspect");input(Back);
  g.d.rules[0]=Blind;input(Up);shot("08-blind");input(Back);
  g.d.count=0;input(Up);shot("08-empty");input(Ok);
  check(g.layer==Layer::None&&g.sel==selected,"inspect stays read only");g.d=keep;
 }
 input(Ok);pass(1);shot("09-shuffle",.2f);pass(1.1f);
 g.d.count=0;for(int a:{1,4,8,7,9})g.d.add(a);g.hand=1;shot("10-hand",.66f);
 g.hand=2;shot("11-flipCard");input(Ok);shot("12-target");input(Ok);shot("13-toss",.25f);input(Ok);
 shot("13-flip",.24f);input(Ok);shot("13-side",.27f);input(Ok);shot("14-effect",.26f);input(Ok);
 pass(.25f);input(Square);shot("15-glass");
 g.d.cups[g.glass].known=1;shot("15-focus");g.d.cups[g.glass].known=0;
 input(Ok);shot("16-reveal");pass(1.2f);shot("17-cheer",.55f);
 pass(.91f);shot("18-drink",.84f);pass(2.2f);shot("19-judge",.51f);
 if(g.screen!=S::Battle){g.beginDuel();pass(1.5f);}
 g.d.choices[0]=Fog;g.d.choices[1]=Blessing;g.setPhase(P::Rules);g.sel=1;shot("20-rules",.62f);
 for(auto a:{Water,Headache,Twice})for(auto b:{0,int(Water),int(Headache),int(Twice)}){
  g.d.choices[0]=a;g.d.choices[1]=b;g.setPhase(P::Cutin,1.75f);
  shot(fmt("cut%d-%d-a",int(a),b).c_str(),.15f);
  shot(fmt("cut%d-%d-b",int(a),b).c_str(),.56f);
  shot(fmt("cut%d-%d-c",int(a),b).c_str(),.70f);
 }
 g.setPhase(P::Hand);g.camTilt=1;g.d.count=0;for(int i=1;i<10;i++)g.d.add(i);g.hand=5;shot("21-full");
 g.pause();shot("22-pause");g.overlay(Layer::Status);shot("23-status");g.overlay(Layer::Settings);shot("24-settings");
 g.instructions(0);shot("25-help");g.tab=0;g.page=6;g.overlay(Layer::Book);shot("26-collection");
 g.d.result=Victory;g.d.over=1;g.d.femme=g.d.fcap+11;g.d.xp=19;g.finishDuel();shot("27-collapse",.81f);shot("27-recover",.93f);shot("27-result",g.resultLead()+.65f);
 g.run.wins=3;g.run.prepareVisit(g.rng,g.profile,false,true);g.run.paintings=2;g.run.visit.rest=0;g.openBar();shot("28-bar");
 input(Select);shot("29-jump");input(Back);g.moveTo(1);shot("30-mirror");g.interact(1);shot("31-soul");
 g.visit.room=1;g.visit.x=-1417;g.visit.y=-567;g.openBar();g.moveTo(1);shot("32-toilet");
 g.visit.room=2;g.visit.x=-636;g.visit.y=-457;g.visit.rest=1;g.openBar();g.moveTo(1);shot("33-room");
 g.visit.rest=0;g.openBar(true);g.startBar();shot("34-choices");g.memo(7);shot("35-memo");
 g.play(Story::Picture1);shot("36-past");g.cue(int(g.lines.size())-1);shot("36-painting");
 g.openBar();g.overlay(Layer::Book);g.tab=1;g.page=18;g.profile.memos|=1<<18;shot("36-painting-note");
 input(Square);shot("36-painting-art");input(Back);input(Back);g.confirm(Prompt::Documents);shot("36-documents");
 g.play(Story::DrinkTogether);shot("36-toast");input(Ok);shot("36-cheer",.7f);shot("36-preview",5.2f);
 g.heading=0;g.play(Story::Confront);g.cue(2);shot("36-drinkkey",.37f);
 g.play(Story::Meet);g.cue(1);g.t=1;g.transition=0;g.fully=true;g.cleanView=true;
 for(int style=0;style<3;style++)for(int stage=1;stage<=3;stage++){
  g.opts.effects=style;g.run.look=stage;render(fmt("grade%d-%d",stage,style).c_str());
 }
 g.opts.effects=1;g.run.look=0;g.cleanView=false;
 g.play(Story::FirstWin);shot("37-won");g.cue(1);shot("37-won1");g.cue(2);shot("37-won2",.7f);
 g.endScript();shot("37-free",.52f);
 g.visit.rest=1;g.openBar();for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::Room){g.moveTo(i);g.interact(i);break;}
 g.cue(1);shot("37-atdoor");g.response=2;g.endScript();g.endScript();input(Back);shot("37-room",.77f);
 {
  g.run.look=0;g.profile.memos&=~(1<<15);g.run.visits=0;
  auto find=[&](Story seq,const string&view,const char*name,float time=.6f,int index=0){
   g.play(seq);
   int f=0;for(;f<int(g.lines.size());f++)if(g.lines[f].view==view&&index--<=0)break;
   if(f==int(g.lines.size())){check(false,name);return;}
   g.cue(f);g.fully=true;shot(name,time);
  };
  find(Story::Room,"lust-soul","37-soul");
  find(Story::Room,"lust-tip","37-tip");
  find(Story::End3,"T_PLAYER_BLOODVOMIT_A","37-ghost",2.5f);
  find(Story::End3,"frozen-corridor","37-corridor");
  find(Story::End4,"death-call","37-death",1.3f);
  find(Story::End7,"limit-board","37-max",1.2f);
  find(Story::End8,"seal-noise","37-noise");
  find(Story::End8,"T_EVENT_050_070","37-seal",.4f,1);
  find(Story::End9,"pain","37-obi",.35f,1);
  g.ending=9;find(Story::ExitEpilogue,"black","37-after");
  find(Story::ExitEpilogue,"T_EVENT_060_040","37-post");
  find(Story::ChallengeEpilogue,"black","37-challenge");
 }
 g.startEnding(2);shot("38-ending",1.8f);
 g.title();g.confirm(Prompt::Challenge);shot("39-confirm");
}
inline void Rig::walkTest(){
 log("Testing menu / combat / bar");
 g.opts.speed=3;
 auto tap=[&](u32 button=0){input(button,1.f/30,true);};
 check(g.screen==Screen::Disclaimer,"port disclaimer at launch");
 for(int i=0;i<18;i++)tap();
 tap(Ok);check(g.screen==Screen::Notice,"original game warning");
 for(int i=0;i<8;i++)tap();
 tap(Ok);tap(Ok);check(g.screen==Screen::Title,"Title");
 for(int i=0;i<40;i++)tap();
 render("title");
 tap(Ok);pass(.44f);render("difficulty");tap(Ok);
 for(int i=0;i<32;i++)tap();
 check(g.screen==Screen::Opening,"Opening");
 tap(Ok);for(int i=0;i<15;i++)tap();
 render("intro");
 tap(Start);tap(Left);tap(Ok);
 if(g.layer==Layer::Guide)tap(Ok);
 check(g.screen==Screen::Battle,"Battle started");
 for(int i=0;i<65;i++)tap();
 render("bottles");
 check(g.phase==Phase::Bottle,"Bottle phase");
 auto intact=g.rng.value;
 tap(Down);for(int i=0;i<11;i++)tap();tap(Left);
 check(g.bottleFocus==0&&g.boardFlip>0&&g.boardFlip<.25f,"begin turn for a different bottle");
 for(int i=0;i<8;i++)tap();
 render("bottle-info");
 check(g.bottleFocus==0&&g.boardFlip==1&&g.phase==Phase::Bottle,"bottle board");
 tap(Back);for(int i=0;i<10;i++)tap();check(g.boardFlip==0&&g.rng.value==intact,"same bottle offer");
 tap(Up);tap(Right);for(int i=0;i<16;++i)tap();render("inspect");check(g.layer==Layer::Inspect,"hand inspection");tap(Back);
 tap(Ok);
 for(int i=0;i<112&&g.phase!=Phase::Glass&&g.layer==Layer::None;i++)tap();
 if(g.layer==Layer::Guide)tap(Ok);
 for(int i=0;i<15;i++)tap();
 render("glass");check(g.phase==Phase::Glass&&g.layer==Layer::None&&g.d.count==0,"start with empty hand");
 tap(Ok);
 // Exercise all three advance commands on the actual ARM build.
 // Their timing must be the same as the no-input capture.
 for(int i=0;i<33;i++)tap(i==22?u32(Ok):0u);
 check(g.phase==Phase::Reveal,"selected drink");render("held-cup");
 for(int i=0;i<70&&g.phase==Phase::Reveal;i++)tap();
 check(g.phase==Phase::Cheers,"cheers follows held cup");
 for(int i=0;i<33;i++)tap(i==15?u32(Back):0u);
 check(g.phase==Phase::Cheers,"back cannot skip toast");render("toast");
 for(int i=0;i<325&&g.phase!=Phase::Judge;i++){
  if(g.phase==Phase::Drink&&g.pt>.48f&&g.pt<.53f){
   Input touch;touch.tx=810;touch.ty=441;g.step(touch,1.f/30);render();
   check(g.phase==Phase::Drink,"touch cannot skip drink");
  }else tap();
 }
 for(int i=0;i<38;i++)tap(i>=12?u32(R):0u);
 check(g.phase==Phase::Judge,"drink result");render("drink-result");
 log("Phase after a round %d, alcohol %d/%d and %d/%d",(int)g.phase,g.d.player,g.d.cap,g.d.femme,g.d.fcap);
 for(int i=0;i<190&&g.phase!=Phase::Bottle&&g.screen==Screen::Battle;i++)tap();
 check(g.d.turn==2&&g.d.count==1&&g.phase==Phase::Bottle,"first deal survives");
 tap(Up);for(int i=0;i<16;++i)tap();render("inspect");tap(Back);
 tap(Ok);
 for(int i=0;i<120&&g.phase!=Phase::Hand;i++)tap();
 for(int i=0;i<15;i++)tap();
 render("hand");check(g.phase==Phase::Hand,"second turn hand");
 g.run.wins=3;g.run.prepareVisit(g.rng,g.profile,false,false);g.openBar(true);
 for(int i=0;i<18;i++)tap();
 render("explore");
 tap(Select);tap(Down);tap(Ok);tap(Ok);for(int i=0;i<12;i++)tap();
 check(g.screen==Screen::Soul,"Soul");render("soul");
 tap(Ok);check(g.run.keys==1,"Key");
 for(int i=0;i<15;i++)tap();
 render("key");
 // Compare the static camera with the complete environment at both extremes.
 for(int i=0;i<4;i++){
  Camera camera;bool high=i<2;
  camera.set({0,-20,170},high?-90.51f:-89.49f,high?-2.25f:-21.5f,81.f);
  auto&w=g.p.world;int paintings=high?3:0,tone=high?0:4;
  g.p.begin();
  if(i&1)w.drawCounter(camera,paintings,tone);
  else w.draw(camera,paintings,tone);
  g.p.finish();
  check(w.calls>0&&(!(i&1)||w.calls==(paintings?2:1)),"counter cache draw count");
  log("Projection %d calls %d triangles %d",i,w.calls,w.tris);
  string name=fmt("projection%d.ppm",i);
#ifdef __vita__
  gpu::present();gpu::capture((string("ux0:data/PGST00001/")+name).c_str());
#else
  gpu::capture(("build/screens/"+name).c_str());gpu::present();
#endif
  ++count;
 }
 WalkAudit explore{g};
 check(explore.run()==0,"controller walking tour");
 count+=explore.count;
#ifdef __vita__
 for(int i=1;i<=3;i++)check(g.p.world.counterLook[i]&&g.p.world.revealLook[i],"background projection loaded");
#endif
 g.play(Story::Meet);g.cue(1);g.t=1;g.transition=0;g.fully=true;g.cleanView=true;
 for(int style=0;style<3;style++)for(int stage=1;stage<=3;stage++){
  g.opts.effects=style;g.run.look=stage;render(fmt("grade%d-%d",stage,style).c_str());
 }
 g.opts.effects=1;g.run.look=0;g.cleanView=false;
 g.profile.memos=0;g.run.visits=0;g.opts.speed=3;g.opts.autoText=0;
 auto extra=[&](Story seq,const string&view,const char*name,int repeat=0){
  g.play(seq);
  int idx=0;for(;idx<int(g.lines.size());idx++)if(g.lines[idx].view==view&&repeat--<=0)break;
  if(idx>=int(g.lines.size())){check(false,name);return;}
  g.cue(idx);g.fully=true;g.t=1;g.transition=0;g.viewTime=.72f;g.cueTime=.72f;
  if(seq==Story::End3&&view=="T_PLAYER_BLOODVOMIT_A")g.viewTime=2.57f;
  if(seq==Story::End2&&view=="T_EVENT_030_030")g.viewTime=2.13f;
  if(view=="lust-soul")g.viewTime=.82f;
  for(int n=0;n<16;n++){render();if(g.p.art.bank.find(tag(view))&&!g.p.art.images.count(tag(view)))sleepUs(5000);}
  render(name);
 };
 g.opts.animation=1;g.opts.speed=3;g.opts.autoText=0;
 g.run=Run{};g.profile.coins=250;g.run.candles=2;g.openBar(true);
 g.run.soul[Charity]=g.run.soul[Drunkard]=g.run.soul[Blessed]=g.run.soul[Pride]=1;
 g.collect(Ice,-1);extra(Story::AcquireSoul,"soul-result","soul-result");
 check(g.profile.coins==240&&g.run.ice==1,"ice stats");
 input(Ok);g.collect(Dareka,-1);
 extra(Story::AcquireSoul,"soul-rank","soul-upgrade");
 input(Right);render("soul-upgrade2");input(Ok);
 g.run.soul[Gluttony]=3;g.collect(Gluttony,-1);
 extra(Story::AcquireSoul,"soul-rank","soul-max");input(Ok);
 for(int i=0;i<SoulCount;++i)g.run.soul[i]=1;
 g.run.soul[Order]=0;g.collect(Order,-1);
 extra(Story::AcquireSoul,"soul-result","soul-full");input(Ok);
 g.run=Run{};g.run.wins=3;g.visit.key=Silver;g.openBar(true);
 auto collectAtMirror=[&](int soul){
  g.visit.key=soul;g.refreshPoints();
  int mirror=-1;
  for(int j=0;j<int(g.points.size());j++)if(g.points[j].kind==Place::Mirror&&g.points[j].id==soul){mirror=j;break;}
  check(mirror>=0,"key mirror");
  if(mirror<0)return;
  g.moveTo(mirror);g.locate();g.interact(mirror);
  check(g.screen==Screen::Soul&&g.soulId==soul,"key at mirror");
  g.collect(soul,-1);
 };
 collectAtMirror(Silver);
 extra(Story::SilverSoul,"key-hand0","key-in-hand");
 extra(Story::SilverSoul,"item0","silver-get");
 collectAtMirror(Gold);extra(Story::GoldSoul,"key-hand1","gold-in-hand");
 extra(Story::GoldSoul,"item1","gold-get");
 g.run.tier=3;g.run.wins=12;g.run.promise=1;g.run.look=2;g.opts.effects=2;g.run.firstWin=1;g.run.keys=3;
 g.profile.level=12;g.profile.xp=29;g.profile.seenHelp|=8;
 g.beginDuel();g.d.xp=38;g.d.femme=134;g.d.player=38;g.d.fcap=78;g.d.cap=40;
 g.d.over=g.d.kiss=1;g.d.result=Victory;g.d.rules[0]=g.d.rules[1]=0;g.d.drinks=3;
 g.profile.coins=999;g.d.rewardStart=945;g.d.reward=688;
 g.finishDuel();g.saveInd=0;
 extra(Story::Fragment,"fragment-pick","fragment-pick");
 Input take;take.tx=478;take.ty=385;g.step(take,.04f);pass(.70f);
 check(g.run.keys==7&&g.backdrop=="item2","pick up fragment before its description");
 render("fragment-get");
 input(Ok);pass(1.43f);check(g.screen==Screen::Result&&g.keepFragmentPose&&g.profile.coins==999,"fragment reward");
 render("fragment-bonus");g.opts.effects=1;
 g.afterDuel();g.cue(int(g.lines.size())-1);pass(1.84f);
 check(g.showingLevel()&&g.experience(g.cueTime).xp==51&&g.profile.xp==67,"partial level replay");
 render("level-count");
 Input finish;finish.tx=810;finish.ty=441;g.step(finish,.0333f);pass(.56f);
 check(g.showingLevel()&&g.experience(g.cueTime).xp==67&&g.run.keys==7,"skip to real balance");
 render("level-complete");
 g.profile.level=1;g.profile.xp=23;g.run=Run{};g.run.firstWin=1;g.beginDuel();
 g.d.xp=19;g.d.result=Victory;g.finishDuel();g.afterDuel();g.cue(int(g.lines.size())-1);pass(2.35f);
 check(g.showingLevel()&&g.profile.level==2&&g.profile.xp==12,"level 2 payout");
 g.touchChoice=true;render("level-up");
 g.run=Run{};g.openBar(true);
 extra(Story::Room,"T_EVENT_040_010","room-bed");
 extra(Story::Room,"T_EVENT_040_020","room-talk");
 extra(Story::Room,"lust-soul","soul-scene");
 extra(Story::Room,"lust-tip","soul-arrival");
 extra(Story::End3,"T_PLAYER_BLOODVOMIT_A","ice-scene",1);
 extra(Story::End3,"frozen-corridor","ice-corridor");
 extra(Story::Room,"T_EVENT_040_030","room-sleeve");
 extra(Story::Room,"T_EVENT_040_040","room-reach");
 extra(Story::End1,"T_EVENT_040_050","room-chain");
 extra(Story::End0,"T_EVENT_020_010","lost-start");
 extra(Story::End0,"T_EVENT_020_020","lost-mid");
 extra(Story::End0,"T_EVENT_020_025","lost-last");
 extra(Story::OpeningDoor,"T_EVENT_030_005","door-hall",1);
 extra(Story::End2,"T_EVENT_030_010","door-glance");
 extra(Story::End2,"T_EVENT_030_020","door-farewell");
 extra(Story::End2,"T_PRERENDER_CORRIDO","door-corridor");
 extra(Story::End2,"T_PRERENDER_TITLE","door-entry");
 extra(Story::End2,"T_EVENT_030_030","door-palm");
 extra(Story::End2,"T_EVENT_030_040","door-fold");
 extra(Story::End2,"T_EVENT_030_050","door-open");
 extra(Story::End2,"T_EVENT_030_060","door-letter");
 extra(Story::End4,"death-call","fall-call");
 g.viewTime=g.cueTime=2.f;render("fall-red");
 extra(Story::End4,"black","fall-after");
 extra(Story::End8,"T_EVENT_050_070","seal-shot");
 extra(Story::End8,"T_EVENT_050_080","seal-last");
 extra(Story::End9,"pain","angel-message",1);
 extra(Story::End9,"T_EVENT_060_020","angel-first");
 extra(Story::End9,"T_EVENT_060_010","angel-next");
 extra(Story::End9,"T_EVENT_060_030","angel-last");
 extra(Story::End9,"black","angel-voice",1);
 extra(Story::Refuse,"T_EVENT_000_120","prologue-decline");
 g.viewTime=5.f;render("prologue-middle");
 g.cue(1);g.fully=true;g.viewTime=10.f;render("prologue-rest");
 g.cleanView=true;render("prologue-full");g.cleanView=false;
 g.ending=9;extra(Story::ExitEpilogue,"black","epilogue");
 extra(Story::ExitEpilogue,"T_EVENT_060_040","postcredits");
 g.play(Story::End8);g.t=1;g.transition=0;
 g.cue(4);g.cueTime=g.viewTime=.5f;g.cleanView=true;
 for(int n=0;n<28;n++){render();if(!g.p.art.images.count(tag(g.backdrop)))sleepUs(5000);}
 render("seal-clean");
 g.cleanView=false;g.run=Run{};g.opts.animation=1;g.opts.speed=3;g.opts.autoText=0;
 g.run.firstWin=1;g.profile.seenHelp=7;g.visit=Visit{};g.openBar(true);g.startBar();
 pass(.84f);g.transition=0;render("greeting");
 g.play(Story::DrinkTogether);pass(.44f);render("bar-cup");input(Ok);pass(.55f);
 check(g.history.back().find("BATTLE_CHEERS_PHASE000_")==0,"bar voice on ARM");render("bar-cheer");
 g.cue(4);g.fully=true;g.cueTime=g.viewTime=.91f;g.transition=0;render("bar-talk");
 g.run.tier=4;g.beginDuel();g.d.roll(g.profile,g.run,g.rng);g.d.shuffle(g.profile,g.rng);
 g.setPhase(Phase::Bottle);g.pt=.39f;g.t=1;g.transition=0;render("late-gesture");
 g.live=Record{};g.opts.effects=2;g.profile.seenHelp=15;
 g.profile.level=6;g.profile.xp=17;g.profile.coins=999;
 g.run.candles=1;g.run.tier=3;g.run.look=2;g.run.wins=1;g.run.firstWin=1;g.run.coolLoss=2;
 g.run.soul[Charity]=g.run.soul[Faith]=g.run.soul[Hope]=g.run.soul[Silver]=g.run.soul[Gold]=1;
 g.run.keys=3;g.run.ice=g.run.soul[Ice]=1;g.visit.remember(6);
 g.beginDuel();g.t=2;g.transition=g.menuVoiceTime=0;
 g.d.bottles[0]=g.d.bottles[1]=2;g.d.bottles[2]=1;g.d.tallyBottles();
 g.setPhase(Phase::Bottle);g.pt=2.2f;g.overlay(Layer::Pause,2);g.lt=1.f;
 check(g.d.cap==38&&g.run.capBonus()==20&&g.d.handMax==6,"pause shows bonuses separately from ice pick");
 render("pause-ice");input(Right);check(g.pauseSoul==0,"read ice");render("pause-ice-read");input(Back);input(Back);
 g.live=Record{};g.profile.seenHelp=15;g.profile.level=4;g.profile.xp=14;g.profile.coins=849;
 g.run.candles=1;g.run.tier=2;g.run.look=1;g.run.wins=1;g.run.firstWin=1;g.run.coolLoss=2;
 g.run.soul[Charity]=g.run.soul[Faith]=g.run.soul[Silver]=g.run.soul[Wrath]=g.run.soul[Dareka]=1;
 g.run.keys=1;g.visit.offers[3]=Charity;g.visit.offers[0]=Wrath;g.visit.offers[1]=Dareka;
 for(int k:{3,0,1})g.visit.remember(k);
 g.openBar(true);g.overlay(Layer::Pause,2);g.menuVoiceTime=g.transition=0;g.lt=1.27f;
 render("pause-souls");input(Right);input(Right);
 check(g.pauseSoul==1&&g.layer==Layer::Pause,"switch soul details");render("pause-soul-read");
 input(Start);check(g.layer==Layer::None&&g.screen==Screen::Explore,"close and walk");
 g.title();g.overlay(Layer::Settings);g.row=6;g.t=1;g.transition=0;render("colour-settings");
}
#ifdef PGST_VIDEO_TEST
int verifyVideo(Paint& paint);
#endif
}
#if !defined(__vita__) || defined(PGST_LOCALES)
#include "locales.hpp"
#ifndef __vita__
#include "workload.hpp"
#include "pickup.hpp"
#include "cabinet.hpp"
#endif
#endif
namespace pg {
static int journey(Game&g,int argc,char**argv){
#if defined(PGST_LOCALES)
 return verifyDevice(g);
#elif !defined(__vita__)
 if(argc>1&&strcmp(argv[1],"--pickup")==0)return pickupChecks(g);
 if(argc>1&&strcmp(argv[1],"--cabinet")==0)return cabinetChecks(g);
 if(argc>1&&strcmp(argv[1],"--portraits")==0)return portraits(g);
 if(argc>1&&strcmp(argv[1],"--recovery")==0)return recoveryTest(g);
 if(argc>1&&strcmp(argv[1],"--achievements")==0)return achievementTest(g);
 if(argc>1&&strcmp(argv[1],"--port-notice")==0){
  Rig r{g};checkPortNotice(r);
  return r.failures?63:0;
 }
 if(argc>1&&strcmp(argv[1],"--locales")==0)return verifyDevice(g);
 if(argc>1&&strcmp(argv[1],"--reuse")==0)return checkReuse(g);
 if(argc>1&&strcmp(argv[1],"--portals")==0)return portalSweep(g);
 if(argc>1&&strcmp(argv[1],"--workload")==0)return workload(g);
 if(argc>1&&strcmp(argv[1],"--films")==0)return checkFilms(g);
 if(argc>1&&strcmp(argv[1],"--cardlight")==0)return checkCardLight(g);
 if(argc>1&&strcmp(argv[1],"--focus")==0)return checkFocus(g);
#endif
#ifdef PGST_PREFETCH_TEST
 return checkPrefetch(g);
#endif
#ifdef PGST_VIDEO_TEST
 return verifyVideo(g.p);
#endif
#ifdef PGST_TRANSITIONS
 return Transitions{g}.run();
#endif
#ifdef PGST_PAIRS
 return Comparison{g}.run();
#elif defined(PGST_PREVIEW)
 return Preview{g}.run();
#endif
#ifdef PGST_ENDURANCE
#ifdef PGST_OPENING_TEST
 sceIoMkdir("ux0:data/PGST00001/opening",0777);
 g.disk.directory="ux0:data/PGST00001/opening/";
#else
 sceIoMkdir("ux0:data/PGST00001/endurance",0777);
 g.disk.directory="ux0:data/PGST00001/endurance/";
#endif
 g.disk.enabled=true;
 g.opts.fpsLimit=60;
 Endurance soak;Campaign longGame{g};longGame.endurance=&soak;
 int status=longGame.run(0);
 return status?status:soak.frames>=Endurance::limit?0:23;
#endif
#if defined(PGST_CAMPAIGN) || !defined(__vita__)
#ifdef __vita__
 {
 sceIoMkdir("ux0:data/PGST00001/campaign",0777);
 g.disk.directory="ux0:data/PGST00001/campaign/";
 {
  Storage journal;
  journal.directory=g.disk.directory+fmt("probe-%llu-",(unsigned long long)micros());
  Save test,reloaded;
  if(journal.read(test)||journal.blocked()){
   int error=sceIoOpen(journal.filename(0).c_str(),SCE_O_RDONLY,0);
   if(error>=0)sceIoClose(error);
   log("Journal expected empty, status=%d open=%08x",int(journal.status),unsigned(error));return 71;
  }
  test.current.checkpoint=InBar;test.current.profile.coins=801;
  test.other.run.challenge=1;test.other.run.round=89;test.other.checkpoint=BeforeDuel;
  test.current.profile.award(26);test.shareUnlocks();
  if(!journal.request(test))return 72;
  test.current.profile.coins=803;
  if(!journal.request(test)||!journal.close()||!journal.read(reloaded)||reloaded.current.profile.coins!=803)return 73;
  if(!writeFileExact(journal.filename(0),"partial",7)||!journal.read(reloaded)||reloaded.current.profile.coins!=801)return 74;
  if(!writeFileExact(journal.filename(1),"X",1)||!journal.read(reloaded)||reloaded.current.profile.coins!=803||
     reloaded.other.run.round!=89||!reloaded.other.profile.trophy(26))return 75;
  if(!writeFileExact(journal.recoveryPath(),"torn",4)||journal.read(reloaded)||journal.request(reloaded))return 76;
  if(!journal.eraseProgress(reloaded)||!journal.read(test)||test.hasRun(true)||test.hasRun(false)||test.current.profile.trophy(26))return 77;
  const string files[]={journal.filename(0),journal.filename(1),journal.recoveryPath()};
  for(const auto&path:files)sceIoRemove(path.c_str());
  log("Journal Vita PASS first launch, queue, one cut, two cuts, rescue, blocked write, explicit clear");
 }
#else
 if(argc>1&&strcmp(argv[1],"--journals")==0){
  g.disk.directory="build/save/campaign-";
#endif
 g.disk.enabled=true;
 // These journals are isolated from the application save. Each route starts from
 // a fresh profile via the title menu. Read back the alternating save files.
 int verified=0;
 Profile earned;
 auto checkAwards=[&](const Save& file,int end){
  if(!file.current.profile.trophy(end==10?24:trophyEnd[end]))return false;
  for(int id=1;id<=AchievementCount;++id){
   if(file.current.profile.trophy(id)!=file.other.profile.trophy(id))return false;
   if(file.current.profile.trophy(id))earned.award(id);
  }
  return true;
 };
 for(int route:{0,1,2,3,4,5,6,7,9,10}){
  Campaign player{g};
  int code=player.run((route==10||route==5)?1:route==9?2:0,route);
  if(code)return code;
  Save file;
  if(!g.disk.read(file)||file.writes!=g.saved.writes||!(file.current.profile.endings&(1<<route)))return 13;
  if(!checkAwards(file,route))return 78;
  verified|=1<<route;
  log("Disk verification ending=%d updates=%u",route,file.writes);
  for(int i=0;i<30&&g.screen!=Screen::Title;i++)player.step(Back);
  if(g.screen!=Screen::Title)return 14;
  for(int j=0;j<6&&g.menu!=3;j++)player.step(Down);
  player.step(Ok);
  if(g.layer!=Layer::Settings)return 15;
  player.step(Up);player.step(Ok);
  if(g.layer!=Layer::Confirm||g.prompt!=Prompt::Reset)return 16;
  player.go(g.option,0);
  if(!g.disk.read(file)||file.current.profile.endings||file.current.checkpoint!=Empty||g.screen!=Screen::Title)return 17;
 }
 Campaign ordinary{g};int result=ordinary.run(0);
 if(result)return result;
 Save snapshot;
 if(g.saved.writes<5||!g.disk.read(snapshot)||snapshot.writes!=g.saved.writes||!(snapshot.current.profile.endings&(1<<8)))return 10;
 if(!checkAwards(snapshot,8))return 79;
 verified|=1<<8;
 if(verified!=2047)return 18;
 log("All 11 endings verified from fresh profiles, %u journal updates",g.saved.writes);
 for(int i=0;i<30&&g.screen!=Screen::Title;i++)ordinary.step(Back);
 if(g.screen!=Screen::Title)return 11;
 Campaign challenge{g};result=challenge.run(1);
 if(result)return result;
 if(!g.disk.read(snapshot)||snapshot.writes!=g.saved.writes||(snapshot.current.profile.endings&0x500)!=0x500)return 12;
 if(!checkAwards(snapshot,10))return 80;
 log("Campaign awards: %d / %d from normal play, mask %08x %08x",earned.trophyCount(),AchievementCount,earned.trophies[0],earned.trophies[1]);
 log("99 wins, both endings preserved, %u journal updates",g.saved.writes);
 return 0;
 }
#endif
#ifdef PGST_CHOICES
 return Selections{g}.run();
#elif defined(PGST_STRESS)
 return Perf{g}.run();
#endif
 Rig rig{g};u64 before=micros();
#ifndef __vita__
 if(argc>1&&strcmp(argv[1],"--longcheck")==0){
  Endurance soak;Campaign game{g};game.endurance=&soak;
  int status=game.run(0);return status?status:soak.frames>=Endurance::limit?0:23;
 }
 if(argc>1&&strcmp(argv[1],"--pairs")==0)return Comparison{g}.run(argc>2);
 if(argc>1&&strcmp(argv[1],"--preview")==0)return Preview{g}.run(argc>2);
 if(argc>2&&strcmp(argv[1],"--ending")==0){
  int target=atoi(argv[2]);
  if(target<0||target>10)return 2;
  return Campaign{g}.run((target==10||target==5)?1:target==9?2:0,target);
 }
 if(argc>1&&strcmp(argv[1],"--campaign")==0)return Campaign{g}.run(argc>2?atoi(argv[2]):0);
 if(argc>1&&strcmp(argv[1],"--choices")==0)return Selections{g}.run(argc>2&&!strcmp(argv[2],"proof"));
 if(argc>1&&strcmp(argv[1],"--stress")==0)return Perf{g}.run();
 if(argc>1&&strcmp(argv[1],"--transitions")==0)return Transitions{g}.run();
 if(argc>1&&strcmp(argv[1],"--walk")==0)return WalkAudit{g}.run();
 if(argc>1&&strcmp(argv[1],"--roam")==0)return Roam{g}.run();
 if(argc>1&&strcmp(argv[1],"--motion")==0)return MotionAudit{g}.run();
 if(argc>1&&strcmp(argv[1],"--suite")==0)return Coverage{g}.run();
 if(argc>1&&strcmp(argv[1],"--lipcheck")==0){rig.lipTest();rig.edgeTest();}
 else if(argc>1&&strcmp(argv[1],"--lighting")==0)rig.lighting();
 else if(argc>1&&strcmp(argv[1],"--recorded")==0){rig.recorded();rig.launch();}
 else if(argc>1&&strcmp(argv[1],"--launch")==0)rig.launch();
 else if(argc>1&&strcmp(argv[1],"--screens")==0)rig.screens();
 else if(argc>1&&strcmp(argv[1],"--walkTest")==0){rig.walkTest();rig.edgeTest();}
 else
#endif
 {
#ifdef PGST_RECORDED
 rig.recorded();
#else
 rig.walkTest();rig.edgeTest();
#ifdef __vita__
 rig.lipTest();rig.recorded();rig.launch();
#endif
#endif
 }
 log("Journey finished, %d rendered, %d ms, %d assertions failed",rig.count,int(elapsed(before)*1000),rig.failures);
 return rig.failures||g.words.misses||g.p.art.missing||g.sound.misses?4:0;
}
}

