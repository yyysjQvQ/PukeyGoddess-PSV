#pragma once
#include "game.hpp"
#include "flipbooks.inc"
#include "board_motion.hpp"
namespace pg {
const char* actionMovie(int);
struct MotionAudit{
 Game&g;
 int frames=0,errors=0;
 void check(bool valid,const char*what){if(!valid){log("Motion error: %s",what);++errors;}}
 void render(const string&name=""){
  g.transition=0;g.render();
  if(!name.empty())gpu::capture(("build/screens/motion-"+name+".ppm").c_str());
  gpu::present();++frames;
 }
 void setup(){
  g.live=Record{};g.opts=Options{};g.profile.level=14;g.profile.seenHelp=7;g.profile.coins=1286;
  g.run.firstWin=1;g.introBattle=0;g.run.candles=3;
  g.beginDuel();g.d.roll(g.profile,g.run,g.rng);g.d.shuffle(g.profile,g.rng);
  g.setPhase(Phase::Bottle);g.d.player=7;g.visualP=7;g.speakTime=0;
  g.layer=Layer::None;g.sel=1;g.started=true;
 }
 void cardErrors(){
  setup();g.setPhase(Phase::Hand);g.camTilt=1;
  g.d.count=0;g.d.limit=0;g.d.add(Check);g.d.add(Multiply);
  g.d.player=0;g.hand=0;g.pt=.5f;
  auto coins=g.profile.coins;
  check(g.d.status(g.profile,g.run,0)==NeedDrunk,"unplayable check at zero");
  g.selectTrick(0);
  check(g.rejectedCard==0&&g.phase==Phase::Hand,"denied card stays in hand");
  for(int n=0;n<=10;n++){
   g.pt=.5f+float(n)/60;
   check(g.rejectionOffset(1)==0,"other card stays still");
   if(n==3)check(fabsf(g.rejectionOffset(0)-5.f)<.001f,"Error track peak");
   if(n==0||n>=9)check(fabsf(g.rejectionOffset(0))<.001f,"Error track bounds");
   render();
  }
  check(g.d.count==2&&g.profile.coins==coins,"rejected card is free");
  g.d.player=10;g.selectTrick(0);
  check(g.phase==Phase::Target&&g.rejectedCard<0&&g.rejectionOffset(0)==0&&g.d.count==2,"successful use clears error animation");
  g.opts.animation=0;g.setPhase(Phase::Hand);g.d.player=0;
  g.selectTrick(0);g.pt=.05f;check(!g.rejectionOffset(0),"animation switch");
 }
 void battleSpeech(){
  setup();
  // Only test-local copies of the narrative PRNG are advanced here.
  // Exercise the pools from the nine Chobi graphs, checking both banks.
  const u32 beforeVoice=g.decor.value,beforeDeal=g.rng.value;
  vector<string> keys;
  auto sample=[&](const char* type,int count){
   Random local{149218943};
   vector<string> sub;
   for(int i=0;i<256;i++){
    string name=g.battleVoice(type,local);
    if(std::find(sub.begin(),sub.end(),name)!=sub.end())continue;
    sub.push_back(name);
    if(std::find(keys.begin(),keys.end(),name)!=keys.end())continue;
    keys.push_back(name);
    check(!g.get(name).empty()&&g.sound.has(name),"missing battle voice or text");
   }
   check(int(sub.size())==count,"wrong battle speech pool size");
   return sub;
  };
  auto exists=[](const vector<string>&a,const char* s){return std::find(a.begin(),a.end(),s)!=a.end();};
  g.run.challenge=g.run.finale=0;g.d.turn=1;g.d.femme=0;
  check(sample("B-CHOICE",1)[0]=="BATTLE_B-CHOICE_PHASE000_000","first glass line");
  g.d.turn=2;
  check(!exists(sample("B-CHOICE",5),"BATTLE_B-CHOICE_PHASE000_000"),"first-turn glass line repeated");
  for(int level=1;level<=3;level++){
   g.run.tier=level;
   vector<string> normal=sample("BOTTLE",5);
   check(exists(normal,fmt("BATTLE_BOTTLE_PHASE000_%d20",level-1).c_str()),"story level speech");
   g.run.challenge=1;
   g.run.round=g.battleRound=level==1?1:level==2?32:61;
   check(g.run.stage().pressure==level,"challenge table level");
   vector<string> challenge=sample("BOTTLE",15);
   for(const auto&key:normal)check(exists(challenge,key.c_str()),"shared challenge lines");
   check(exists(challenge,"BATTLE_BOTTLE_PHASE000_490"),"challenge extension");
   g.run.challenge=0;
  }
  g.run.tier=2;g.run.wins=1;g.run.round=g.battleRound=5;
  check(g.roundTitle()=="等级 2   轮 2","round display restarts at a new level");
  g.run.tier=3;g.run.wins=3;g.run.round=g.battleRound=10;
  check(g.roundTitle()=="等级 3   轮 4","extra level rounds remain visible");
  for(int i=0;i<5;i++){
   g.run.tier=i==4?4:3;
   g.d.fcap=168;g.d.femme=i==4?78:i==3?41:i==2?27:i==1?14:0;
   check(g.famMotion(FamMotion::Idle).phase==i,"voice stage");
   if(i)sample("BOTTLE",i==1?3:i==4?5:4);
   sample("B-CANCEL",i==4?6:4);sample("B-CONFIRM",i==4?6:4);
   sample("D-TRICK",4);sample("CHEERS",i<2?5:6);
   sample("D-LOW",4);sample("D-HIGH",i==4?6:5);
  }
  check(!exists(sample("BOTTLE",5),"BATTLE_BOTTLE_PHASE040_110"),"before midpoint");
  g.d.femme=88;
  check(exists(sample("BOTTLE",5),"BATTLE_BOTTLE_PHASE040_110"),"after midpoint");
  g.run.wins=2;g.run.finale=1;g.d.femme=142;
  check(sample("CHEERS",1)[0]=="BATTLE_CHEERS_PHASE999_000","decisive toast line");
  g.run.challenge=1;g.run.round=g.battleRound=56;
  check(g.roundTitle()==g.get("SYS_05BTN_TTL_005")+"   轮 56","challenge header");
  g.run.challenge=g.run.finale=0;g.d.over=0;g.run.tier=1;g.d.femme=6;
  auto stage0=sample("WIN",3);
  check(exists(stage0,"BATTLE_WIN_PHASE000_010"),"low phase win line");
  g.d.femme=20;g.d.deltaF=1;
  auto normal=sample("WIN",3);
  check(exists(normal,"BATTLE_WIN_PHASE010_040")&&!exists(normal,"BATTLE_WIN_PHASE010_010"),"regular win vs overkill");
  g.d.over=1;
  auto over=sample("WIN",2);
  check(exists(over,"BATTLE_WIN_PHASE010_010")&&exists(over,"BATTLE_WIN_PHASE010_030"),"overkill voice pair");
  g.run.tier=4;g.d.over=0;
  check(exists(sample("WIN",2),"BATTLE_WIN_PHASE040_010"),"last phase win");
  check(keys.size()==139&&g.decor.value==beforeVoice&&g.rng.value==beforeDeal,"complete voice set and isolated random draws");
  log("Battle dialogue: %d different original lines, 35 groups, 9 scripts",int(keys.size()));
 }
 void reactions(){
  setup();
  using M=FamMotion;using P=Phase;
  int matched=0;
  for(const auto& row:famChoices){
   g.run.challenge=row.level==5;g.run.tier=min(4,row.level);
   g.battleRound=g.run.round=row.tenth==1?10:9;g.run.finale=0;
   g.run.look=0;g.d.femme=row.low;g.visualF=float(g.d.femme);g.d.fcap=72;
   g.d.over=false;g.actorFace=1;g.stageTime=.21f;
   check(&g.famMotion(row.action)==&row,"lower bound");
   g.d.femme=min(row.high,200);check(&g.famMotion(row.action)==&row,"upper bound");
   g.d.femme=row.low;
   g.setScreen(Screen::Battle);g.setPhase(P::Bottle);g.pt=.39f;g.t=.35f;
   switch(row.action){
    case M::Idle:g.pt=2.2f;break;
    case M::Suggest:g.d.choices[0]=Spirit;g.setPhase(P::Rules);g.pt=.39f;break;
    case M::SuggestYes:g.sel=1;g.setPhase(P::RulesPick,1.64f);g.pt=1.09f;break;
    case M::Cheers:g.setPhase(P::Cheers,1.44f);g.pt=1.19f;break;
    case M::DrinkWeak:case M::DrinkStrong:g.late=row.action==M::DrinkStrong;g.setPhase(P::Drink,3.f);g.pt=1.1f;break;
    case M::ResultWeak:case M::ResultStrong:g.late=row.action==M::ResultStrong;g.setPhase(P::Judge,1.9f);g.pt=.19f;break;
    case M::Puke:g.outcome=Victory;g.setScreen(Screen::Result);g.t=.53f;break;
   }
   string clip=row.clip;
   bool capture=row.level==4||(row.action==M::Idle&&row.level==3)||row.action==M::Puke;
   string key=fmt("%02d-",matched)+clip.substr(clip.size()>14?clip.size()-14:0);
   std::replace(key.begin(),key.end(),':','-');
   render(capture?key:"");
   if(clip.rfind("pair:",0)==0){
    for(int i=0;i<42;i++){
     g.time=(i+.13f)/30.f;
     if(row.action==M::Puke)g.t=(i+.13f)/24.f;else g.pt=g.time;
     render();
    }
   }else if(clip=="T_FAM_STANDBY_A_TYPEC_04")
    check(g.p.overlay.clip==tag(row.clip),row.clip);
   else check(g.p.actor.clip==tag(row.clip),row.clip);
   if(clip=="T_FAM_CHEERS_A_TYPEA"){
    for(int n=0;n<24;n++){
     g.pt=(n+.1f)/24.f;render();
     auto &images=g.p.art.images;
     // The turned-on table light and the raw atlas can hold separate
     // textures. Verify the actual source frame used by this render.
     u32 expected=tag(flips::FAM_CHEERS_A_TYPEA.at(g.pt));int submitted=0;
     for(const auto& item:images)if(item.second.last==g.p.art.frame&&item.second.t.sourceID==expected)++submitted;
     check(submitted==1,"toast cel");
    }
   }
   if(row.level==4&&clip=="T_FAM_STANDBY_A_TYPEC_07"){g.pt=.9f;render("flatten");}
   if(row.level==4&&clip=="T_FAM_STANDBY_A_TYPEC_05"){
    for(int n=0;n<24;n++){g.pt=(n+.1f)/24.f;render(n%4==0?fmt("hands-%d",n):"");}
   }
   ++matched;
  }
  check(matched==94,"chooser row count");
  log("Checked %d actor rows at both alcohol limits, including challenge tenth rounds",matched);
  setup();
  // Stay at the first selection through a full blink. A short playthrough
  // can confirm its first cup before the 5.75-second cycle is reached.
  g.d.femme=0;g.actorFace=1;g.pt=5.8f;
  for(int animation:{0,1})for(float sec:{5.74f,5.75f,5.81f,5.84f,5.90f,5.97f,6.01f}){
   g.opts.animation=animation;g.phaseLen=1.5f;g.stageTime=sec;
   render(animation?sec==5.81f?"blink-open":sec==5.90f?"blink-closed":sec==5.97f?"blink-back":"":"");
   bool blink=sec>=5.75f&&sec<5.99f;
   const char* movie=blink?"T_FAM_STANDBY_A_TYPEA_MABATAKI":"T_FAM_STANDBY_A_TYPEA_01";
   check(g.p.actor.clip==tag(movie),"idle before, during and after a blink");
   if(blink){
    int expected=42+int((sec-5.75f)*24);
    log("Eye frame animation=%d stage=%.2f index=%d expected=%d",animation,sec,g.p.actor.index,expected);
    check(g.p.actor.index==expected,"idle must reach the closing and reopening frames");
   }
  }
  setup();
  g.run.tier=4;g.run.finale=1;g.run.wins=2;g.d.femme=g.d.fcap-1;
  g.setPhase(P::Cheers,1.44f);g.pt=.91f;render("finalcheer");
  check(g.p.actor.clip==tag("T_FAM_CHEERS_A_TYPEC_02"),"final toast");
  for(int mode=0;mode<3;mode++){
   setup();g.outcome=mode==0?Defeat:Victory;g.setScreen(Screen::Result);
   g.d.over=mode>0;g.run.tier=mode==2?4:2;
   for(int i=0;i<46;i++){g.t=i/30.f;render();}
  }
 }
 void tabletop(){
  using P=Phase;
  setup();g.opts.effects=1;g.opts.animation=1;g.d.count=0;
  for(int side=0;side<2;++side){
   g.sel=side;g.setPhase(P::BottlePick,side?g.rackKeep:g.rackChange);
   if(!side)g.d.changes=1;
   int n=int(ceilf((side?flips::Choise_Yes:flips::Choise_No).duration()*30));
   unsigned shown=0;bool idle=false;
   for(int i=0;i<n;++i){
    float sec=(i+.05f)/30.f;
    if(!side&&sec>=g.rackChange&&g.phase==P::BottlePick)g.setPhase(P::Bottle);
    g.pt=sec-(g.phase==P::Bottle?g.rackChange:0.f);render();
    auto& strip=side?flips::Choise_Yes:flips::Choise_No;
    // Measured input-to-pose offsets. The rest of the 41-frame strip
    // repeats its final cel after the PC widget has gone back to idle.
    // The first new hand drawing is visible on the second 30 Hz
    // tick after the choice in all three recorded acceptances.
    bool moving=i>=2&&(side||sec<1.40f);
    const char* key=moving?strip.at(max(0.f,sec-(side?.097f:.072f))):flips::Choise_Wait.at(g.time+side*.5f,true);
    const auto it=g.p.art.images.find(tag(key));
    bool ok=it!=g.p.art.images.end()&&it->second.last==g.p.art.frame;
    check(ok,"choice hand cel");
    if(moving&&ok)shown|=1u<<(key[strlen(key)-1]-'0');
    if(!side&&sec>1.41f&&ok)idle=true;
   }
   check(shown==(side?31u:63u),"all original choice poses used");
   if(!side)check(idle,"rejection releases into idle");
  }
  auto visible=[this](const string& key){
   auto it=g.p.art.images.find(tag(key));
   return it!=g.p.art.images.end()&&it->second.last==g.p.art.frame;
  };
  // GlassValue is a separately lit copy. Verify that this frame used
  // the glass brush and not the cream-coloured score digit of the same name.
  auto glassDigit=[this](int value){
   const u32 id=tag(fmt("digit%d",value));
   for(const auto& entry:g.p.art.images){
    const auto& sprite=entry.second;
    if(sprite.last==g.p.art.frame&&sprite.t.sourceID==id&&entry.first!=id)return true;
   }
   return false;
  };
  g.setPhase(P::Glass);g.camTilt=1;
  for(int i=0;i<48;i++){
   g.time=g.pt=g.focusTime=(i+.1f)/30.f;
   g.d.needed=i>=17?2:1;g.d.chosen=i>=17;
   g.d.cups[0].side=i>=17;g.glass=1;g.d.cups[1].known=i>17;g.d.cups[1].power=i%10;
   g.d.cups[2].known=true;g.d.cups[2].power=(i+1)%10;
   render();
   if(i>=18){
    check(visible("dialogueMain"),"SelectGlassGuide brush");
    check(visible(fmt("focusDigit%d",i%10)),"focused revealed glass");
    check(glassDigit((i+1)%10),"neutral revealed glass");
   }
  }
  g.d.needed=1;g.d.chosen=1;g.setPhase(P::Reveal,1.28f);
  for(int n=-1;n<=10;n++){
   g.d.cups[0].side=1;g.d.cups[1].side=2;g.d.cups[2].side=0;
   g.d.cups[0].power=g.d.cups[1].power=n;g.d.cups[2].power=3;
   g.pt=.08f*(n+2);render(n==10?"held-cup":"");
  }
  g.d.cups[0].kind=1;g.d.cups[1].kind=2;g.d.cups[2].kind=3;
  g.beforeP=g.d.player;g.beforeF=g.d.femme;
  g.setPhase(P::Judge,g.scoreDuration());
  g.d.cups[0].power=5;g.d.cups[1].power=1;
  for(float sec:{.04f,.16f,.69f,.735f,.90f,1.15f}){
   g.pt=sec;render();
   check(visible("bottle2")&&visible("bottle1")==bool(sec>.71f),"separate bottle slots");
   check(visible("digit1")==bool(sec>.118f)&&visible("digit5")==bool(sec>.818f),"bottle number fade order");
  }
  for(int power=-3;power<20;power++){
   g.pt=1.3f;g.d.cups[0].power=power;g.d.cups[2].side=power%2?1:0;render();
   check(visible(fmt("digit%d",abs(power)%10)),"result number");
   if(power<0)check(visible("digit-"),"negative drink sign");
   if(power%2)check(visible("bottle3"),"double bottle slot");
  }
  for(auto&c:g.d.cups)c.side=0;
  g.setPhase(P::Shuffle,1.60f);
  for(int i=0;i<48;i++){g.time=g.pt=(i+.1f)/30.f;render();}
  g.setPhase(P::FlipCoin);
  for(int i=0;i<120;i++){g.coinTime=i/60.f;render();}
  for(int type=1;type<=10;type++){
   g.used=type;g.usedLv=1;g.usedAt=0;g.target=1;
   g.skillDuration=g.length(actionMovie(type));
   check(g.skillDuration>.15f,"skill film");
   g.setPhase(type==Kiss?P::KissAction:P::Skill,g.skillDuration);
   if(type==Kiss){g.kissVariant=0;g.camTilt=0;}else g.camTilt=1;
   for(int i=0;i<int(g.phaseLen*30);i++){
    g.time=g.pt=(i+.05f)/30.f;
    render(type==Flip&&(i==14||i==32)?fmt("flip-%d",i):"");
   }
   if(type!=Kiss&&g.trickEffectDuration()>0){
    g.setPhase(P::SkillEffect,g.trickEffectDuration());
    for(int i=0;i<int(ceilf(g.phaseLen*30));++i){
     g.time=g.pt=(i+.05f)/30.f;render();
     if(type==Smash||type==Multiply||type==Check||type==Flip){
      using namespace flips;
      auto& strip=type==Smash?TRICKEFFECT_HAMMER_A:type==Multiply?TRICKEFFECT_THUNDER_A:type==Flip?TRICKEFFECT_SMOKE_A:TRICKEFFECT_FIRE_A;
      // Count from the first visible frame of the recorded reveal,
      // independently of the floating-point clock in the renderer.
      const char* expected=strip.at(g.pt);
      if(type==Check){
       check(strip.size==35&&strip.rate==24,"source flame sheet");
       expected=strip.cells[min(34,(i+1)*24/30)];
       if(i==26)check(!strcmp(expected,"T_TRICKEFFECT_FIRE_A_0022"),"79.5 second ribbon");
      }
      auto it=g.p.art.images.find(tag(expected));
      check(it!=g.p.art.images.end()&&it->second.last==g.p.art.frame,"registered glass effect cel");
     }
    }
   }
   if(type==Flip){
    bool was=g.devilCoin;g.setPhase(P::CoinResult,1.92f);
    for(bool side:{false,true}){
     g.devilCoin=side;g.pt=1.08f;
     render(side?"coin-devil":"coin-water");
     auto it=g.p.art.images.find(tag(side?"coinTail":"coinFace"));
     check(it!=g.p.art.images.end()&&it->second.last==g.p.art.frame,"wrong final coin side");
    }
    g.devilCoin=was;
   }
  }
  g.camTilt=0;
  for(int a:{Water,Headache,Twice})for(int b:{0,int(Water),int(Headache),int(Twice)}){
   g.d.choices[0]=a;g.d.choices[1]=b;g.setPhase(P::Cutin,1.75f);
   for(int i=0;i<96;i++){g.pt=(i+.1f)*g.phaseLen/96.f;render();}
  }
  g.d.choices[1]=0;
  for(int a:{Twice,Triple,Water,Spirit,Astar,Ban,EndTimes,Limit}){
   g.d.rules[0]=a;g.setPhase(P::BottlePick,.52f);g.sel=(a&1);
   for(int i=0;i<12;i++){
    g.d.bottles[i%3]=i+1;g.pt=.52f*(i+.1f)/12.f;render();
   }
  }
  setup();g.d.count=0;g.d.player=g.d.cap=60;g.setPhase(P::Hand);g.camTilt=1;
  for(int lv=1;lv<=4;lv++){
   g.run.soul[Dareka]=lv-1;
   for(int id=Pride;id<=Gluttony;id++)g.run.soul[id]=lv;
   for(int id=1;id<=Hangover;id++){
    g.d.count=0;g.d.add(id,lv);g.hand=0;render();
   }
  }
  setup();g.d.count=0;g.d.handMax=2;g.d.add(Check);g.d.add(Cool);g.d.add(Multiply);
  g.setPhase(P::Discard);g.camTilt=1;g.focusTime=.05f;render("discard-idle");
  g.focusTime=.65f;render("discard");
  g.setPhase(P::Bottle);g.camTilt=0;
  for(int n=0;n<12;n++){
   g.boardIndex=g.bottleFocus=n%3;g.d.bottles[g.boardIndex]=n+1;g.boardFlip=1;g.pt=.64f;
   render(fmt("label-%d",n+1));
  }
  g.setPhase(P::Judge);g.camTilt=0;g.pt=.8f;
  g.d.cups[0]={2,5,1,1,1};g.d.cups[1]={3,-3,1,1,1};g.d.cups[2]={5,1,1,2,1};
  render("two-shots");g.d.cups[1].side=2;render("two-foe");
  setup();g.outcome=Victory;g.profile.level=g.d.startLv+1;g.setScreen(Screen::Result);g.t=4.f;render("level");
  log("Tabletop motion: all ten actions, 12 cut-in combinations, 12 bottles, eight illustrated rules");
 }
 void tour(){
  setup();g.play(Story::Intro);
  for(int q=0;q<int(g.lines.size());++q)if(g.lines[q].view=="wave"){
   g.cue(q);for(int i=0;i<28;i++){g.viewTime=(i+.1f)/24.f;render();}
  }
  setup();g.visit.room=1;g.visit.x=-1417;g.visit.y=-567;g.visit.yaw=-111;
  g.lifeBefore=3;g.run.candles=2;g.play(Story::Loss);
  for(int q=0;q<int(g.lines.size());++q)if(g.lines[q].view=="life"){
   g.cue(q);for(int i=0;i<100;i++){g.time=g.cueTime=g.viewTime=5+i/30.f;render();}
  }
  setup();g.visit.room=0;g.visit.rabbit=1;g.openBar();
  for(int j=0;j<int(g.points.size());j++)if(g.points[j].kind==Place::Rabbit){
   g.moveTo(j);g.locate();g.interact(j);break;
  }
  check(g.screen==Screen::Memo,"rabbit");for(int i=0;i<24;i++){g.t=g.time=(i+.2f)/30.f;render();}
  for(int id=0;id<SoulCount;id++){
   g.run=Run{};g.run.firstWin=1;g.run.soul[id]=0;
   g.visit.room=id==Ice?1:0;
   if(id==Silver||id==Gold)g.visit.key=id;
   else if(id!=Ice)g.visit.offers[0]=id;
   g.openBar();int slot=-1;
   for(int i=0;i<int(g.points.size());i++)if((g.points[i].kind==Place::FirstSoul||g.points[i].kind==Place::Mirror)&&g.points[i].id==id){slot=i;break;}
   if(slot<0){check(false,"missing soul");continue;}
   g.moveTo(slot);g.locate();g.interact(slot);
   check(g.screen==Screen::Soul,"soul at location");
   // Interactive spirits run on the local screen clock, independently of
   // the long-running idle motions. Check every unique frame of the loop.
   const int kind=soulDetail(id).sprite;
   u32 observed=0;
   for(int n=0;n<16;n++){
    g.sel=n/8;g.t=(n+.25f)/16.f;g.time=301.f+g.t;
    const char* cel=flips::ghost[kind].at(g.t,true);
    observed|=1u<<(cel[strlen(cel)-1]-'0');
    render(n==0||n==15?fmt("offer-%d-%d",id,n):"");
   }
   check(observed==255,"registered spirit loop");
  }
  for(int i=0;i<11;++i){
   g.startEnding(i);g.started=true;g.t=3.f;g.sel=i%2;render(fmt("retry-%d",i));
  }
  log("Tour motion: waving hand, candle extinction, smoke and %d soul offers",SoulCount);
 }
 void dialogue(){
  setup();
  const int sizes[]={26,19,15,13,27};
  std::unordered_map<string,int> seen;
  int poses=0,lips=0;
  for(int mode=0;mode<5;mode++){
   g.run.tier=mode==4?1:mode+1;g.run.challenge=mode==4;
   g.run.round=1;g.run.keys=3;
   g.profile.unlockedLust=1;g.profile.memos|=(1<<1)|(1<<15);
   for(int i=0;i<sizes[mode];++i){
    auto before=g.rng.value;
    g.play(Story::DrinkTogether);
    check(g.lines.size()==6&&g.rng.value==before,"bar talk must not reroll a battle");
    for(int q=4;q<=5;q++){
     g.cue(q);const auto& c=g.lines[q];
     check(c.text.rfind("BAR_TALK_",0)==0&&++seen[c.text]==1,"distinct talk");
     check(g.sound.has(c.text)&&!g.sound.curve.empty()&&g.speakLength>0,"voice with mouth data");
     g.fully=true;g.t=1;g.cleanView=false;
     for(int level=0;level<3;level++){
      const auto& curve=g.sound.curve;
      auto pos=std::find(curve.begin(),curve.end(),level);
      if(pos==curve.end())continue;
      float sec=(float(pos-curve.begin())+.33f)/46.875f;
      if(sec>=g.speakLength)continue;
      g.cueTime=g.viewTime=sec;g.speakTime=g.speakLength-sec;
      check(g.sound.mouth(sec)==level,"speech curve");
      render((!i&&q==4&&level==2)?fmt("talk-%d",mode):"");
      if(level)++lips;
      check(g.p.actor.clip==tag(fmt("T_FAM_STANDBY_A_TYPEA_%02d",c.actor)),"speaking pose matches scene");
     }
     poses|=1<<c.actor;
    }
   }
  }
  check(seen.size()==200,"all bar dialogue reached");
  for(int i=0;i<4;i++)g.profile.talks[i]=0;
  g.profile.unlockedLust=0;g.profile.memos=0;g.run.keys=0;g.run.challenge=0;
  for(int tier:{3,4})for(int i=0;i<40;i++){
   g.run.tier=tier;g.play(Story::DrinkTogether);
   const string& k=g.lines[4].text;
   check(k!="BAR_TALK_PHASE020_130_000"&&k!="BAR_TALK_PHASE020_140_000"&&k!="BAR_TALK_PHASE030_090_000","hidden talk before discovery");
  }
  int n=0;while(poses){++n;poses&=poses-1;}
  log("Bar talk: %d voiced lines, %d poses, %d mouth samples, 80 negative checks",int(seen.size()),n,lips);
 }
 void scoreImpact(){
  using boardMotion::impact;
  auto rest=[&](float t,int n){
   auto p=impact(t,n,.21f);
   check(p.angle==0&&p.liftZ==0,"quiet score board");
  };
  rest(.1f,0);rest(-.01f,1);rest(.4f,1);rest(1.27f,5);
  for(int hz:{30,60,120}){
   float peak=0;
   for(int f=0;f<=hz;f++){
    auto p=impact(float(f)/hz,1,.21f);
    check(p.angle>=0&&p.angle<=3.f*Deg+.00001f,"clockwise board limits");
    if(f*5>=hz*2)check(p.angle==0&&p.liftZ==0,"impact settled");
    peak=max(peak,p.angle);
   }
   check(fabsf(peak-3.f*Deg)<.00001f,"same board peak at all refresh rates");
  }
  for(int i=0;i<5;++i){
   const float restart=i*(13.f/60.f);
   const auto at=impact(restart,5,.21f);
   check(at.angle<.00001f&&fabsf(at.liftZ)<.00001f,"repeated board trigger");
   const auto peak=impact(restart+2.f/60.f,5,.21f);
   check(fabsf(peak.angle-3.f*Deg)<.00001f,"point impact amplitude");
  }
  check(fabsf(impact(.08233267f,1,.21f).liftZ-.1850934f)<.00001f,"board lift");
  check(fabsf(impact(.11905533f,1,.21f).liftZ+.08895534f)<.00001f,"board return");
  check(impact(.21f,1,.21f).liftZ==0,"vertical curve holds its final key");
  check(impact(.99f+1.f/60.f,100,.01f).angle>0&&impact(1.4f,100,.01f).angle==0,"large point count");
 }
 void scoreExposures(){
  const auto run=g.run;
  const auto settings=g.opts;
  for(int fx:{0,1,2})for(int room=0;room<=3;room++){
   g.opts.effects=fx;g.run.look=room;
   for(int base:{0,1,2,4,5,6}){
    const bool change=fx&&room==0&&base==4;
    const bool second=fx==2&&room==1&&base==1;
    check(g.scoreLighting(base,"pair:judgeB")== (second?Art::secondSleeveLight:change?Art::sleeveLight:base),"sleeve light isolation");
    check(g.scoreLighting(base,"T_FAM_RESULT_A_TYPEA_02")== (change?6:base),"score film light isolation");
    for(auto* clip:{"pair:idle","pair:judgeA","pair:judgeC","T_FAM_CHEERS_A_TYPEA"})
     check(g.scoreLighting(base,clip)==base,"unrelated lights unchanged");
   }
  }
  g.run=run;g.opts=settings;
  const u8 source[]={0,0,0,0,42,42,45,19,162,154,132,174,237,222,223,255};
  const u8 expected[]={0,0,0,0,24,34,33,19,150,139,113,174,255,248,248,255};
  u8 graded[sizeof(source)];
  applyActorLUT(graded,4,Art::sleeveLight,source);
  check(!memcmp(graded,expected,sizeof(source)),"score colour landmarks and unchanged alpha");
  memcpy(graded,source,sizeof(source));applyActorLUT(graded,4,Art::sleeveLight);
  check(!memcmp(graded,expected,sizeof(source)),"same score colour for decoded layers");
 }
 int run(){
  scoreImpact();scoreExposures();
  if(!g.p.world.load())return 9;
  g.title();g.t=g.titleTime=2.f;g.held=Ok;render("title-hold");g.held=0;
  battleSpeech();cardErrors();reactions();tabletop();tour();dialogue();
  check(!g.p.art.missing&&!g.words.misses&&!g.sound.misses,"asset lookup");
  log("Motion audit: %d rendered frames, %d failures",frames,errors);
  return errors?31:0;
 }
};
}
