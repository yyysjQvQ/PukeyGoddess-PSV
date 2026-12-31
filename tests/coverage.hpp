#pragma once
#include "game.hpp"
namespace pg {
struct Coverage{
 Game&g;int fails=0,total=0;
 void verify(bool test,const string&what){total++;if(!test){log("FAIL %s",what.c_str());fails++;}}
 void press(u32 key,float delay=.08f){Input p;p.held=p.pressed=key;g.step(p,delay);}
 void wait(float s){while(s>.001f){press(0,min(s,.1f));s-=.1f;}}
 void click(int x,int y){Input tap;tap.tx=x;tap.ty=y;g.step(tap,.08f);}
 void scene(){
  g.render();gpu::present();
 }
 void reset(){
  g.layer=Layer::None;g.live=Record{};g.saved.current=Record{};g.saved.other=Record{};g.opts.speed=3;g.opts.autoText=0;
  g.profile.seenHelp=7;g.profile.coins=2500;g.profile.hasIntro=1;
  g.run.firstWin=1;g.introBattle=0;g.d=Duel{};g.speakTime=0;
  g.checkpoint(InBar,false);g.openBar();
 }
 void skip(){
  press(Start);verify(g.layer==Layer::Confirm,"start skip");
  press(Left);press(Ok);verify(g.layer==Layer::None,"confirm skip");
 }
 void readTail(){
  const auto story=g.story;
  const auto initial=g.current;
  g.opts.autoText=0;wait(.34f);
  verify(!g.comicSkip(),"NoSkip epilogue hides the skip button");
  press(Start);
  verify(g.layer==Layer::None&&g.current==initial,"NoSkip epilogue rejects START");
  if(g.layer!=Layer::None)press(Back);
  press(R,.1f);press(R,.1f);
  verify(g.layer==Layer::None&&g.current==initial,"NoSkip epilogue rejects held R");
  // Move through each line normally. Tapping the page can reveal
  // or advance the current line without jumping to the next scene.
  for(int i=0;i<16&&g.screen==Screen::Script&&g.story==story;i++)press(Ok,.1f);
  verify(g.screen==Screen::Ending,"NoSkip epilogue can be read normally");
 }
 void answer(int i){
  verify(g.screen==Screen::Script&&g.current<int(g.lines.size())&&!g.lines[g.current].answers.empty(),"story response state");
  for(int j=0;j<i;j++)press(Right);
  press(Ok);
 }
 void ending(int n){
  verify(int(g.story)==int(Story::End0)+n,"ending script "+fmt("%d got %d",n,int(g.story)));
  skip();if(g.screen==Screen::Credits)press(Back);
  if(g.screen==Screen::Script&&g.story==Story::ExitEpilogue){if(n==9)readTail();else skip();}
  verify(g.screen==Screen::Ending&&g.ending==n&&(g.saved.current.profile.endings&(1<<n)),"ending record "+fmt("%d",n));
  verify(g.saved.valid(),"save after ending");scene();
 }
 void rooms();
 void branches();
 void allText();
 void dynamics();
 void restored();
 void rewards();
 int run(){
  if(!g.p.world.load())return 9;
  allText();rooms();branches();dynamics();restored();rewards();
  // Inline controls and the frame cap are independent on page one.
  {
   g.opts=Options{};g.opts.fpsLimit=30;g.setScreen(Screen::Title);g.overlay(Layer::Settings,5);
   press(Ok);verify(g.opts.fpsLimit==30,"frame limit on confirm");
   verify(!g.keyHints,"confirm turns pad help off");
   press(Right);verify(g.opts.fpsLimit==30,"frame limit on right");
   verify(g.keyHints,"right turns pad help on");
   click(696,346);verify(g.opts.fpsLimit==30,"frame limit on touch");
   verify(!g.keyHints,"touch turns pad help off");
   press(Left);verify(g.opts.fpsLimit==30,"frame limit on left");
   verify(g.keyHints,"left turns pad help on");
   g.row=3;press(Ok);verify(g.opts.fpsLimit==60&&g.keyHints,"confirm selects 60");
   press(Left);verify(g.opts.fpsLimit==30,"left selects 30");
   click(696,256);verify(g.opts.fpsLimit==60&&g.row==3,"touch selects 60");
   press(Right);verify(g.opts.fpsLimit==30,"right selects 30");
   g.row=5;press(Ok);g.row=18;press(Ok);verify(g.keyHints&&g.opts.fpsLimit==60,"reset shows hints at 60");
   g.opts=Options{};g.layer=Layer::None;
  }
  {
   using P=Phase;using S=Screen;
   reset();g.setScreen(S::Battle,0);g.keyHints=true;g.opts=Options{};
   g.d=Duel{};g.d.count=2;g.d.cards[0]={Check,1};g.d.cards[1]={Cool,1};g.hand=0;
   for(P stage:{P::Bottle,P::Rules}){
    g.setPhase(stage);g.pt=2;g.bottleFocus=-1;g.sel=1;
    verify(g.palmKey(0)==Square&&g.palmKey(1)==Ok,"change shortcut and selected right palm");
    g.sel=0;
    verify(g.palmKey(0)==Square&&g.palmKey(1)==Right,"right arrow before accepting a new offer");
    g.overlay(Layer::Inspect);
    verify(!g.palmKey(0)&&!g.palmKey(1),"no action behind hand viewer");
    g.layer=Layer::None;
    if(stage==P::Bottle){
     g.bottleFocus=0;verify(!g.palmKey(0)&&!g.palmKey(1),"no price action in bottle details");
     g.bottleFocus=-1;
    }else{
     g.d.ruleChanges=0;g.pt=.1f;verify(!g.palmKey(0)&&!g.palmKey(1),"wait for proposal");
    }
   }
   for(auto phase:{P::Reveal,P::BottlePick,P::RulesPick,P::Judge,P::Shuffle,P::Cheers,P::Cutin}){
    g.setPhase(phase,1);verify(!g.palmKey(0)&&!g.palmKey(1),"unobstructed scenes");
   }
   g.setPhase(P::Hand);g.pt=g.handEnter=2;g.duelReady=false;g.d.player=3;
   verify(g.palmKey(1)==Square,"duel shortcut");g.duelReady=true;
   verify(g.palmKey(1)==Ok,"confirm when duel selected");
   g.setPhase(P::Discard);g.pt=2;g.d.handMax=1;g.discardMask=g.discardCount=0;g.duelReady=false;
   verify(!g.palmKey(1),"no early discard");g.discardMask=g.discardCount=1;
   verify(g.palmKey(1)==Square,"discard available on palm");
   g.setPhase(P::Discard,1.f);verify(!g.palmKey(1),"no active discard during burn");
   g.setScreen(S::Soul,0);g.sel=0;verify(g.palmKey(0)==Ok&&g.palmKey(1)==Right,"soul selection");
   g.sel=1;verify(g.palmKey(0)==Left&&g.palmKey(1)==Ok,"soul purchase");
   for(int swap=0;swap<2;swap++){
    g.device.pad.assign(Ok,swap?Back:Ok);
    verify(g.padIndex(Ok)==swap&&g.padIndex(Back)==1-swap,"mapped confirm and return");
    for(auto button:{Square,Tri,Left,Right,Up,Down})verify(g.padIndex(button)>=2&&g.padIndex(button)<8,"physical pad marks");
   }
   g.keyHints=false;verify(!g.palmKey(1)&&g.padIndex(Ok)<0,"user may turn prompts off");
   g.keyHints=true;g.cleanView=true;verify(!g.palmKey(1)&&g.padIndex(Ok)<0,"clean view has no keys");
   g.cleanView=false;g.opts=Options{};g.d=Duel{};g.layer=Layer::None;
  }
 // Cover the nineteen serialized categories, including the default
 // branch for the untyped entries. Paired offers are order-independent.
 {
  using C=FamCut;
  constexpr C kind[]={C::Movie,C::Rule,C::Rule,C::Bottle,C::Bottle,C::Movie,C::Bottle,C::Card,C::Bottle,C::Card,
                      C::Movie,C::Bottle,C::Card,C::Rule,C::Rule,C::Card,C::Card,C::Rule,C::Movie,C::Rule};
  for(int a=1;a<=Tax;++a){
   verify(famCut(a,0)==kind[a],"single offer category "+fmt("%d",a));
   for(int b=1;b<=Tax;++b){
    const auto pick=famCut(a,b);
    bool movie=kind[a]==C::Movie||kind[b]==C::Movie;
    verify(pick==famCut(b,a)&&(movie?pick==C::Movie:pick>=C::BottleBottle),"paired order and fallback");
   }
  }
  for(const auto& row:offersByTier){
   if(!row.first)continue;
   const C cut=famCut(row.first,row.second);
   for(int tier:{2,3,4}){
    const char* audio=famCutSound(cut,tier);
    if(cut==C::Movie)verify(!audio,"no extra cue on movie branch");
    else if(row.second)verify(audio&&!strcmp(audio,tier==4?"FemmeTrick_Combo2":"FemmeTrick_Combo1"),"combo effect by table");
    else verify(audio&&g.sound.has(audio),"single offer effect exists");
   }
  }
  verify(famCut(0,0)==C::Movie&&famCut(-1,Tax)==C::Movie&&famCut(Blind,Tax+1)==C::Movie,"category guard");
 }
 // The post-battle snapshot precedes the victory or loss dialogue. Save
 // and restore exactly the lit sockets and both rule decals, without
 // using the turn counter as an estimate for a double or skipped drink.
 for(int result:{Victory,Defeat,Draw})for(int count:{0,1,2,3,5}){
  reset();g.run.candles=2;g.beginDuel();g.d.result=result;
  g.d.turn=6;g.d.drinks=count;g.d.rules[0]=count?Twice:NoRule;g.d.rules[1]=count>1?Spirit:NoRule;
  g.d.femme=result==Defeat?1:g.d.fcap;g.d.player=result==Victory?2:g.d.cap;
  g.d.xp=2;g.finishDuel();
  const auto status=g.d;
  const int xp=g.profile.xp,coins=g.profile.coins,candles=g.run.candles;
  verify(g.saved.valid()&&g.saved.current.checkpoint==PostDuel,"valid board checkpoint");
  g.d=Duel{};g.resume(false);
  verify(g.screen==Screen::Result&&g.outcome==result&&g.d.turn==6&&g.visualP==status.player&&g.visualF==status.femme,"settlement numbers");
  verify(g.d.drinks==min(count,3),"settlement restores lit eyes");
  verify(g.d.rules[0]==status.rules[0]&&g.d.rules[1]==status.rules[1],"settlement restores both decals");
  verify(g.profile.xp==xp&&g.profile.coins==coins&&g.run.candles==candles,"settlement never regrants");
  g.beginDuel();
  verify(g.d.drinks==0&&!g.d.rules[0]&&!g.d.rules[1],"new game clears prior sockets and decals");
 }
 // CS_EVENT_010_00 skips the table reaction, even with an overkill.
 // Each timed win branch must leave the already settled money untouched.
 for(int i=0;i<8;i++){
  reset();g.opts.animation=i==5?0:1;g.run.firstWin=i!=0;
  g.run.challenge=i==6||i==7;g.battleRound=i==6?10:9;g.run.tier=i==3?4:1;
  g.outcome=Victory;g.d.over=i!=1&&i!=4;g.keepFragmentPose=i==4;
  g.profile.coins=260;g.d.rewardStart=144;g.d.reward=116;
  float expected[]={0.f,.96f,3.35f,4.75f,0.f,0.f,4.75f,3.35f};
  verify(fabsf(g.payoutDelay()-expected[i])<.0005f,"authored award times by table and reaction");
  if(i==0)verify(string(g.reactionFor(Victory,0))=="pair:event0","first win always uses its event pose");
  if(i==1||i==2||i==3)verify(g.payoutDelay()+.55f<g.resultLead(),"wallet arrives before ready");
  verify(g.profile.coins==260,"display time cannot pay the reward again");
 }
 for(int animation=0;animation<2;animation++)for(int full=0;full<2;full++){
  reset();g.run.firstWin=1;g.opts.animation=animation;g.d.result=g.outcome=Victory;
  g.profile.coins=full?999:260;g.d.rewardStart=full?999:144;g.d.reward=116;
  g.d.femme=20;g.d.deltaF=1;g.d.over=0;g.enterSettlement();
  verify(g.coinQueued==(animation&&!full),"no coin cue at the wallet limit");
  verify(!g.pendingWinLine.empty()==bool(animation),"short mode skips the wait");
  g.t=1.44f+.001f;g.advanceWinSound();
  verify(!g.coinQueued,"wallet sound consumed once");
  g.t=1.6f;g.advanceWinSound();
  verify(g.pendingWinLine.empty(),"normal win follows the money cue");
  g.enterSettlement(true);
  verify(!g.coinQueued&&g.pendingWinLine.empty()&&!g.speakTime,"reload does not replay settlement sounds");
 }
 // CS_EVENT_010_00 gives the wallet its own time base. Its +N
 // remains visible when the first spoken cue takes over.
 {
  reset();g.run.firstWin=0;g.opts.animation=1;g.opts.autoText=0;
  g.outcome=Victory;g.d.over=0;g.d.rewardStart=132;g.d.reward=32;g.profile.coins=164;
  g.setScreen(Screen::Result,0);g.t=.72f;g.updateBattle(Input{});
  verify(g.screen==Screen::Script&&g.story==Story::FirstWin&&!g.current,"first greeting follows the payout");
  verify(fabsf(g.storyTime-.72f)<.001f&&g.cueTime<.01f,"the wallet continues while the greeting starts");
  verify(g.profile.coins==164,"greeting never reapplies coins");
 }
 // WB_MainGame_DialogueText is shared with the comic and exploration views.
 // Each timer tick exposes one complete code point, including punctuation.
 {
  reset();g.opts.animation=1;g.play(Story::FirstWin);
  const float tick[]={.152f,.125f,.10f};
  for(int speed=0;speed<3;++speed){
   g.opts.speed=speed;g.saying="喔…好！a";g.dt=.01f;
   constexpr size_t offset[6]={0,3,6,9,12,13};
   for(int n=0;n<=5;++n){
    float sec=n*tick[speed]+.001f;
    g.speakLength=3;g.speakTime=3-sec;
    verify(g.dialogueEnd(sec)==offset[n]&&g.battleEnd()==offset[n],"matching UTF-8 boundaries in story and battle");
   }
   g.fully=false;g.cueTime=g.textTimer=tick[speed]*4.5f;g.updateScript(Input{});
   verify(!g.fully,"story caption does not finish before fifth glyph");
   g.cueTime=g.textTimer=tick[speed]*5.f;g.updateScript(Input{});
   verify(g.fully,"story caption completes at fifth glyph");
  }
  g.opts.speed=2;g.fully=false;g.cueTime=g.textTimer=.29f;
  Input tap;tap.held=tap.pressed=Ok;g.updateScript(tap);
  verify(g.fully&&g.current==0,"confirm reveals the remaining text without skipping a line");
  g.updateScript(tap);verify(g.current==1&&!g.fully,"next confirm begins the next cue");
  g.opts.speed=3;g.cueTime=g.textTimer=.1f;g.updateScript(Input{});
  verify(g.fully,"instant text mode");
 }
 // The first victory is one uninterrupted conversation. The wallet,
 // animation layers and the idle pose must survive the hand-off from Result.
 for(int animated=0;animated<=1;++animated){
  reset();g.opts.animation=animated;g.opts.speed=3;g.run.firstWin=0;
  g.outcome=Victory;g.d.cap=15;g.d.fcap=6;g.d.player=10;g.d.femme=6;
  g.d.xp=10;g.profile.coins=164;g.d.over=false;g.setScreen(Screen::Result);g.t=1.42f;
  g.afterDuel();
  verify(g.story==Story::FirstWin&&g.layer==Layer::None&&g.run.firstWin,"first win hand-off");
  verify(!g.transition&&g.lines[0].effect.empty(),"no second fade or duplicated victory chime");
  int beats=0,stages=0;
  for(int j=0;j<int(g.lines.size())&&!g.showingLevel();j++){
   const auto& c=g.lines[g.current];
   if(!c.text.empty()){
    verify(c.text==fmt("EVE_010_%03d",beats*10),"continuous first victory lines");
    if(beats>=3)verify(c.view.empty()&&c.actor==4,"last four lines use the live speaking pose");
    ++beats;press(0);press(Ok);
   }else{
    verify(c.duration>0&&c.duration<3,"first victory transitions bounded");
    if(stages==0)verify(beats==3&&fabsf(c.duration-2.5f)<.001f,"fade hold and return after the third line");
    else verify(beats==7&&fabsf(c.duration-2.f)<.001f,"wait after final line before level");
    ++stages;wait(max(.1f,c.duration+.05f));
   }
  }
  verify(g.showingLevel()&&beats==7&&stages==2*animated,"first win dialogue and short mode");
  verify(g.profile.coins==164,"no duplicate reward");
 }
 // Coordinates come from the captured three-column PC notebook. Check
 // the bottom edges too, where the old pointer map missed visible ink.
 for(int stories=0;stories<4;stories++){
  reset();g.tab=1;g.page=0;g.overlay(Layer::Book);
  g.profile.memos=0x7ffff&~((1<<13)|(1<<15));
  if(stories&1)g.profile.memos|=1<<13;
  if(stories&2)g.profile.memos|=1<<15;
  int flags=g.profile.memos;
  constexpr int order[]={0,9,12,2,7,14,4,8,16,5,3,17,1,10,18,6,11};
  for(int j=0;j<17;j++){
   int id=order[j];
   g.unreadNotes=1u<<id;
   click(216+264*(j%3),169+48*(j/3));
   verify(g.layer==Layer::Book&&g.page==id&&g.bookDetail==id,"notebook touch aligns with visible edge");
   if(g.bookDetail>=0)press(Back);
   verify(g.bookDetail==-1&&!g.unreadNotes,"dismiss only the opened note");
  }
  g.page=11;press(Right);
  verify(g.page==(stories?(stories&1?13:15):0),"notebook original order and optional archive");
  if(stories){
   int first=stories&1?13:15;
   click(216,153);verify(g.bookDetail==first,"first unlocked story on its own page");
   if(g.bookDetail>=0)press(Back);
   if(stories==3){
    click(480,153);verify(g.bookDetail==15,"second story reachable");
    if(g.bookDetail>=0)press(Back);
   }
   click(415,451);verify(g.page==0,"notebook previous page");
   click(545,451);verify(g.page==first,"notebook next page");
   g.page=first;press(Left);
   verify(g.page==11,"wrap back from archive without losing the last entry");
  }
  verify(g.profile.memos==flags,"notebook navigation leaves the save intact");
  g.page=16;press(Square);verify(g.gallery==0,"notebook gallery remains available");
  press(Back);verify(g.gallery<0&&g.layer==Layer::Book,"notebook returns from gallery");
  click(811,451);verify(g.layer==Layer::None,"notebook back area");
 }
 reset();g.tab=1;g.page=0;g.overlay(Layer::Book);
 g.profile.memos=1;click(216,200);
 verify(g.page==2&&g.bookDetail<0&&!g.noteSeen(2),"locked note cannot be opened");
 click(415,451);verify(g.page==2,"no page switch without story notes");
 press(Down);verify(g.page==4,"notebook vertical navigation");
 g.page=11;press(Down);verify(g.page==9,"wrap notebook columns within original page");
 // GA_MainGameState_Cheer compares each side's own glass total to 4
 // before applying cards to the score. Both weak drinks use Result_01.
 // Only Femme's side can switch the drinking take and voice group.
 struct PointCase{int rule,pk,fk,factor,second;bool late,strong;};
 int pointCases=0;
 for(auto q:{PointCase{NoRule,1,1,1,0,false,false},{Twice,1,1,1,0,false,false},
    {NoRule,1,1,2,0,false,false},{NoRule,1,5,2,0,false,false},{Triple,1,1,1,0,false,false},
    {NoRule,5,1,1,0,false,false},{NoRule,2,1,1,0,false,true},{Twice,2,1,1,0,false,true},
    {NoRule,1,2,1,0,true,true},{NoRule,1,1,4,0,true,true},{Twice,1,1,2,0,true,true},
    {NoRule,1,1,1,1,false,false},{Twice,1,1,1,1,true,true},{NoRule,1,2,1,3,false,false}}){
  reset();g.run.tier=2;g.run.wins=1;g.run.hard=1;g.opts.animation=1;g.beginDuel();
  auto& d=g.d;d.player=8;d.femme=43;d.cap=21;d.count=0;d.rules[0]=q.rule;d.rules[1]=0;
  d.chosen=1;int m=d.multi(),a=strength[q.pk]*m,b=strength[q.fk]*q.factor*m,c=strength[q.second]*m;
  d.cups[0]={q.pk,a,0,1,1};d.cups[1]={q.fk,b,0,2,q.factor};
  d.cups[2]=q.second?Cup{q.second,c,0,2,1}:Cup{2,5*m,0,0,1};
  g.setPhase(Phase::Reveal,2.75f);g.nextPhase();g.nextPhase();
  verify(g.phase==Phase::Drink&&g.late==q.late&&g.resultStrong()==q.strong,"cup totals before judging");
  verify(!strcmp(g.drinkClip(),g.famMotion(q.late?FamMotion::DrinkStrong:FamMotion::DrinkWeak).clip),
         "drinking take uses Femme's cups alone");
  g.reacted=true;g.nextPhase();
  verify(g.phase==Phase::Judge&&g.resultStrong()==q.strong&&d.femme==43+b+c&&d.player==8+a,"judge preserves the chosen reaction");
  auto clip=g.famMotion(g.resultStrong()?FamMotion::ResultStrong:FamMotion::ResultWeak).clip;
  verify(!strcmp(clip,q.strong?"T_FAM_RESULT_A_TYPEB_02":"pair:judgeB"),"both sides and the double rule determine chin-rest pose");
  if(g.p.art.worker)verify(!strcmp(clip,g.nextResult),"prepared score matches final pose");
  pointCases++;
 }
 log("Reaction matrix %d turns including 1/1, doubles, player 5, threshold 4 and mixed glasses",pointCases);
 // Relative to the toast voice in the two supplied recordings. Check
 // the sound slots as well as the visual phase. The clocks below are
 // measured from entry into Cheers, excluding the previous selection.
 verify(fabsf(g.length("T_FAM_CHEERS_A_TYPEB")-g.length("T_FAM_CHEERS_A_TYPEA")-7.f/24)<.001f&&
        fabsf(g.length("T_FAM_DRINK_B_TYPEA_01")-g.length("T_FAM_DRINK_A_TYPEA_01")+16.f/24)<.001f,
        "B toast and light drink film lengths");
 for(int hz:{23,30,40,60})for(int start:{2,43}){
  reset();g.run.tier=start==2?1:2;g.run.wins=1;g.run.hard=1;g.opts.animation=1;g.beginDuel();
  auto& d=g.d;d.player=8;d.femme=start;d.fcap=63;d.cap=21;d.count=0;d.rules[0]=d.rules[1]=0;
  d.chosen=1;d.cups[0]={1,1,0,1,1};d.cups[1]={1,1,0,2,1};d.cups[2]={2,5,0,0,1};
  g.setPhase(Phase::Reveal,2.75f);g.nextPhase();
  verify(g.phase==Phase::Cheers&&!g.late&&!g.resultStrong(),"light toast begins");
  int slot=g.sound.next,sips=0,ticks=0;float sip=-1,voice=-1,first=-1,second=-1,judge=-1;
  for(int frame=1;frame<hz*9&&ticks<2;++frame){
   Input hold;hold.held=R;g.step(hold,1.f/hz);float now=frame/float(hz);
   if(g.phase==Phase::Drink&&g.reacted&&voice<0)voice=now;
   if(g.phase==Phase::Judge&&judge<0)judge=now;
   for(;slot!=g.sound.next;slot=slot==Sound::Voices-1?5:slot+1){
    u32 id=g.sound.track[slot].id;
    if(id==tag("Drinking")){sip=now;++sips;}
    if(id==tag("JudgeBottleSlotin")){(ticks?second:first)=now;++ticks;}
   }
  }
  bool b=start==43;
  log("Toast timing %s %d Hz sip=%.4f voice=%.4f judge=%.4f first=%.4f second=%.4f",b?"B":"A",hz,sip,voice,judge,first,second);
  verify(sips==1&&ticks==2&&fabsf(first-judge)<.001f&&fabsf(second-first-.75f)<1.01f/hz,
         "two score sounds, synchronized with the board");
  verify(fabsf(sip-(b?2.560f:2.283f))<.11f&&fabsf(voice-(b?4.928f:3.861f))<.11f,
         "recorded time from toast to sip and reaction");
  verify(fabsf(first-(b?6.123f:6.528f))<.12f&&d.femme==start+1&&d.player==9&&d.drinks==1,
         "recorded delay from toast to first point");
 }
 // CS_FamAnim_Drink_* waits are tied to the selected take, even when
 // multiple takes point to the same movie. No voice can fire on both sides.
 struct CueSample {int tier,points;bool strong,final;float at;};
 for(auto q:{CueSample{1,1,false,false,1.8f},{1,1,true,false,2.2f},
             {2,27,false,false,2.6f},{3,27,true,false,2.6f},
             {4,9,false,false,3.2f},{4,9,true,false,3.4f},{4,90,false,true,4.1f}}){
  reset();g.opts.animation=1;g.run.tier=q.tier;g.run.finale=q.final;g.run.wins=q.final?2:0;
  g.beginDuel();g.d.femme=q.points;g.d.fcap=100;g.late=q.strong;g.reacted=false;
  g.setPhase(Phase::Drink,4.53f);g.speak("",0);g.history.clear();
  g.pt=q.at-.065f;press(0,.04f);
  verify(!g.reacted&&g.history.empty(),fmt("drink voice waits for %.1f in stage %d",q.at,q.tier));
  press(0,.045f);
  string prefix=q.final?"BATTLE_D-HIGH_PHASE000_000":q.strong?"BATTLE_D-HIGH_":"BATTLE_D-LOW_";
  verify(g.reacted&&g.history.size()==1&&g.history.front().find(prefix)==0,
   fmt("drink script at %.1f in stage %d",q.at,q.tier));
  u32 state=g.decor.value;press(0);
  verify(state==g.decor.value&&g.history.size()==1,"drink reaction fires only once");
 }
  // Marking only selects cards. The confirmation gesture and the burn
  // can be interrupted, but each group must be settled exactly once.
  for(int mode=0;mode<7;mode++){
   reset();g.beginDuel();g.opts.animation=mode!=0;g.opts.effects=mode==4?0:1;
   g.d.count=0;g.d.handMax=2;g.profile.coins=991;g.hand=2;
   for(int id:{Check,DoubleDrink,Cool})g.d.add(id);
   g.setPhase(Phase::Discard);press(Down);
   verify(g.d.count==3&&!g.duelReady&&!g.discardMask,"discard cannot confirm empty");
   press(Ok);verify(g.discardMask==4&&g.d.count==3,"last marked");
   press(Down);verify(g.duelReady&&g.d.count==3,"discard hand focus");
   if(mode==3){press(Up);verify(!g.duelReady,"dismiss hand focus");}
   press(mode==3?Square:Ok);
   if(mode>0){
    verify(g.phase==Phase::Discard&&g.phaseLen>1.3f&&g.d.count==3&&g.profile.coins==991,"pending until burn");
    if(mode==1){
     wait(.35f);press(Start);float mark=g.pt;wait(.34f);
     verify(g.layer==Layer::Pause&&g.pt==mark,"pause freezes snap");press(Back);
     wait(.47f);verify(g.phase==Phase::Discard&&g.d.count==3,"burn uncommitted");
     wait(1.05f);
    }else if(mode==2){wait(.23f);press(R);}
    else if(mode==3){wait(.22f);click(840,415);}
    else if(mode==4){wait(.18f);press(Back);}
    else{
     // Relative onsets from seven recordings: .277 to .299 for the
     // snap, .811 to .832 for the ignition after the hand click.
     auto effects=[&](){int next=g.sound.next;return next==Sound::Voices-1?5:next+1;};
     auto played=[&](int ch,const char* key){
      // Coverage uses the offline mixer, so the slot cannot advance.
      return !g.sound.active.load()&&g.sound.track[ch].id==tag(key);
     };
     wait(.26f);int snap=g.sound.next;int after=effects();
     wait(.05f);verify(g.sound.next==after&&played(snap,"ClickRightHand2"),"snap window");
     wait(.49f);verify(g.sound.next==after,"ignition not early");
     int fire=g.sound.next;after=effects();wait(.045f);
     verify(g.sound.next==after&&played(fire,"TrickCard_Lost"),"ignition onset");
     if(mode==5){wait(.14f);verify(g.sound.next==after,"single ignition");}
     press(Back,.02f);
     verify(played(after,"GainCoins"),"skip never adds a second ignition");
    }
   }
   verify(g.phase!=Phase::Discard&&g.d.count==2&&g.d.cards[0].id==Check&&g.d.cards[1].id==DoubleDrink&&
     g.profile.coins==999&&g.d.coins==20&&g.d.turn==2,"discard animation, skip and wallet cap");
   int turn=g.d.turn;wait(.5f);
   verify(g.d.turn==turn&&g.d.coins==20,"discard pays once");
  }
  reset();g.overlay(Layer::Book);g.tab=0;g.page=2;
  click(162,91);verify(g.page==0&&g.bookDetail==0,"top edge of first trick");
  if(g.bookDetail>=0)press(Back);
  g.run.soul[Pride]=1;g.page=0;click(162+4*106,266);
  verify(g.page==7,"bottom row of original trick page");
  if(g.bookDetail>=0)press(Back);
  click(480,452);verify(g.layer==Layer::None,"dismiss trick grid by tapping OK");
  verify(g.words.misses==0,"missing strings");verify(g.sound.misses==0,"missing audio");verify(g.p.art.missing==0,"missing sprites");
  reset();
  g.d.rules[0]=Fog;g.d.cap=4;
  verify(g.bookRequirement(Kiss,1)==11,"exploration uses permanent cap");
  verify(g.bookRequirement(Check,1)==1,"fog clears after returning to bar");
  g.run.soul[Blessed]=1;g.run.soul[Charity]=1;
  verify(g.bookRequirement(Kiss,1)==13,"collection includes active soul bonuses");
  g.screen=Screen::Battle;
  verify(g.bookRequirement(Kiss,1)==17,"in battle use current cap and fog");
  // Relative to the player's hand click, checked against three PC
  // accepts and thirteen more from the playthrough. Record the effects
  // as they are queued. The offline mixer never advances these slots.
  for(int hz:{20,30,60})for(int turn:{1,2,5})for(int mode=0;mode<8;mode++){
   reset();g.opts=Options{};g.opts.animation=mode!=4;g.beginDuel();
   g.d.turn=turn;g.d.roll(g.profile,g.run,g.rng);g.d.count=1;g.d.cards[0]={Check,1};
   g.profile.coins=mode==5?999:100;g.d.bonus=mode==6?0:12;
   g.setPhase(Phase::Bottle);g.pt=2;g.sel=1;
   press(Ok,1.f/hz);
   int start=g.profile.coins,slot=g.sound.next,snaps=0,coins=0,extra=0;
   float snap=-1,coin=-1;vector<float> hits;
   verify(g.phase==Phase::BottlePick&&g.sel==1,"accept rack");
   for(int f=1;f*10<=hz*33;f++){
    bool skip=(mode==1&&f==hz/5)||(mode==2&&f==hz-1)||(mode==3&&f==hz*2);
    press(skip?Ok:mode==7?R:0,1.f/hz);
    for(;slot!=g.sound.next;slot=slot==Sound::Voices-1?5:slot+1){
     u32 id=g.sound.track[slot].id;
     if(id==tag("ClickRightHand2")){snap=f/float(hz);snaps++;}
     if(id==tag("GainCoins")){
      coin=f/float(hz);coins++;
      verify(g.sound.track[slot].target==(turn==1?116:232)*290,"rack chime level by turn");
     }
     if(id==tag("ChallengeBonus"))extra++;
     if(id==tag("PutGlass"))hits.push_back(f/float(hz));
    }
   }
   verify(!extra,"no unrelated bonus over coins");
   verify(coins==(mode==5||mode==6?0:1)&&g.profile.coins==start,"wallet and chime applied once, only on gain");
   if(!mode){
    verify(snaps==1&&fabsf(snap-.278f)<.04f,"rack snap timing");
    verify(fabsf(coin-.811f)<.04f,"wallet chime timing");
    verify(hits.size()==4&&fabsf(hits[0]-1.216f)<.05f&&fabsf(hits[1]-2.539f)<.05f&&
           fabsf(hits[2]-2.603f)<.05f&&fabsf(hits[3]-3.008f)<.055f,"tray and three landings");
   }
   if(mode==3||mode==7)verify(hits.size()<=1,"skipping stops pending glass sounds");
   if(mode==4)verify(hits.size()==2&&hits.back()-hits.front()>.3f,"short animation does not stack three glass effects");
  }
  log("Coverage %d checks, %d failed",total,fails);return fails?5:0;
 }
};
inline void Coverage::rewards(){
 int prices=0,underfunded=0,cards=0,status=0,keys=0;
 reset();g.opts.animation=1;
 for(int id=0;id<SoulCount;++id){
  int ranks=id<=Gluttony?5:id==Dareka||id==Ice?3:1;
  for(int rank=1;rank<=ranks;++rank){
   reset();g.run.candles=2;
   g.run.soul[id]=rank-1;if(id==Ice)g.run.ice=rank-1;
   if(id==Gold){g.run.tier=2;g.run.soul[Silver]=1;g.run.keys=1;}
   int cost=id==Ice?10:id>=Silver?0:50;
   string key=g.run.soulKey(id);
   int expectedSkill=id==Dareka?Check:(id<=Gluttony&&rank>=2&&rank<=4)?sinCard[id]:0;
   int slot=id<Ice?1:-1;
   if(slot>=0)g.visit.offers[slot]=id;
   if(id>=Silver)g.visit.key=id;
   verify(g.run.cost(id)==cost&&g.run.nextRank(id)==rank,"offer price and rank");
   int before[4],after[4];g.readSoulStats(before);
   auto seed=g.rng.value;
   if(cost){
    g.profile.coins=cost-1;
    g.collect(id,slot);++underfunded;
    verify(g.screen==Screen::Explore&&g.profile.coins==cost-1&&!g.visit.used&&
     g.run.nextRank(id)==rank&&g.run.soul[id]==rank-1,"reject unaffordable offer");
   }
   g.profile.coins=cost;g.collect(id,slot);++prices;
   verify(g.screen==Screen::Script&&g.acquiredRank==rank&&g.topic==key&&
    g.profile.coins==0&&g.saved.current.profile.coins==0&&g.saved.valid(),"debit saved once");
   verify(g.visit.used==(slot>=0?(1<<slot):id==Ice?64:0),"remove accepted offer only");
   g.readSoulStats(after);
   constexpr int ice[]={0,5,8,12};
   int cap=id==Ice?ice[rank]:id==Drunkard?6:id>=Charity&&id<=Order?5:0;
   for(int i=0;i<4;i++){
    int delta=i==0?cap:i==2&&id==Blessed?1:i==3&&id>=Silver?1:0;
    verify(g.beforeSoul[i]==before[i]&&after[i]==before[i]+delta,"reward delta");
   }
   verify(g.rng.value==seed,"no RNG consumed by purchase");
   verify(g.run.soul[id]==min(4,rank)&&g.saved.current.run.soul[id]==min(4,rank),"rank saved");
   if(rank==5)verify(g.run.boost==(1<<id),"one round bonus");
   if(id>=Silver){
    ++keys;
    string hand=id==Silver?"key-hand0":"key-hand1",popup=id==Silver?"item0":"item1";
    verify(g.run.keys==(id==Silver?1:3)&&g.visit.key<0,"key owned before reveal");
    g.opts.autoText=1;
    for(int k=0;k<350&&g.screen==Screen::Script&&g.lines[g.current].view!=hand;k++)press(0);
    verify(g.screen==Screen::Script&&g.lines[g.current].view==hand,"continuous key scene");
    wait(3.2f);press(R);scene();
    verify(g.lines[g.current].view==hand,"key stays on hand under auto");
    if(id==Silver)press(Ok);else click(550,250);
    wait(2.2f);scene();verify(g.lines[g.current].view==popup,"key information after wait");
    click(480,467);verify(g.lines[g.current].view.empty()&&g.lines[g.current].text==(id==Silver?"EVE_030_000":"EVE_050_000"),"story follows item get");
    skip();verify(g.lines[g.current].answers.size()==2,"first decision after keys");continue;
   }
   verify(g.story==Story::AcquireSoul&&g.lines.size()==4&&g.lines[1].text==key+"_020",
    "prayer, dialogue, drink and result");
   g.cue(2);wait(1.79f);wait(.21f);
   verify(g.current==3&&g.lines[g.current].view==(expectedSkill?"soul-rank":"soul-result"),
    "right type of result");
   scene();
   int ids[SoulCount],n=g.rewardChoices(ids);
   if(expectedSkill){
    ++cards;verify(ids[0]==expectedSkill&&n==(id==Dareka?3:1),"card list");
    for(int j=0;j<n;++j){
     verify(ids[j]==expectedSkill+j&&g.run.maxLv(ids[j])==(id==Dareka?rank+1:rank),"new card rank");
     if(j){press(Right);verify(g.sel==j,"browse upgraded cards");scene();}
    }
    if(id==Dareka){click(166,180);verify(g.sel==0&&g.bookDetail==0,"touch first upgraded card");scene();press(Back);}
   }else{
    ++status;verify(ids[0]==id&&n==1,"stat result selection");
   }
   g.opts.autoText=1;wait(2.4f);
   verify(g.current==3&&g.screen==Screen::Script,"no auto-dismiss");
   if(rank%2)click(480,479);else press(Ok);
   verify(g.screen==Screen::Explore&&g.saved.current.profile.coins==0&&g.run.soul[id]==min(rank,4)&&g.rng.value==seed,"resume, debit once");
  }
 }
 verify(prices==54&&underfunded==52&&cards==24&&status==28&&keys==2,"all soul rows");
 reset();g.opts.animation=1;
 for(int i=0;i<SoulCount;++i)if(i!=Order)g.run.soul[i]=1;
 g.collect(Order,2);g.cue(3);wait(.3f);
 int ids[SoulCount],n=g.rewardChoices(ids);
 verify(n==SoulCount,"complete icon grid");
 for(int i=0;i<n;++i){verify(g.sel==i,"all icon navigation");scene();press(Right);}
 press(Down);verify(g.sel==11,"lower grid");click(195,230);verify(g.sel==0,"touch grid");
 skip();verify(g.screen==Screen::Explore&&g.profile.coins==2450&&g.run.soul[Order]==1,"skip result once");
 reset();g.opts.animation=0;g.collect(Ice,-1);
 verify(g.screen==Screen::Explore&&g.profile.coins==2490&&g.run.ice==1,"swift mode");
 reset();g.opts.animation=1;g.run.tier=3;g.run.keys=3;g.run.wins=12;g.run.promise=1;
 g.beginDuel();g.d.result=Victory;g.d.over=g.d.kiss=1;g.d.xp=19;g.finishDuel();
 verify(g.soloFragment&&g.lines[0].view=="pair:event0"&&g.lines[1].text=="EVE_110_010","fragment opens on the reaction");
 wait(.67f);verify(g.current==1,"fragment intro interval");scene();
 int pick=-1;for(int k=0;k<int(g.lines.size());++k)if(g.lines[k].view=="fragment-pick")pick=k;
 verify(pick>=0,"fragment wait");
 if(pick>=0){
  int xp=g.profile.xp,lv=g.profile.level,coins=g.profile.coins;
  skip();verify(g.current==pick&&g.run.keys==3,"skip stops at the actual pickup");
  g.resume(false);verify(g.story==Story::Fragment&&g.run.keys==3&&g.profile.xp==xp,"resume before picking up");
  g.cue(pick);g.opts.autoText=1;wait(3.3f);click(24,245);press(R);press(Back);
  verify(g.current==pick,"fragment cannot accidentally advance");scene();
  click(478,350);wait(.55f);verify(g.lines[g.current].view=="item2"&&g.run.keys==7&&g.profile.trophy(31),"fragment info");scene();
  skip();verify(g.lines[g.current].view=="item2","fragment info waits for explicit close");
  wait(.15f);press(Ok);verify(g.lines[g.current].view=="fragment-away","fragment removed");
  wait(.53f);verify(g.screen==Screen::Result&&g.keepFragmentPose&&g.run.keys==7,"bonus follows fragment");
  g.resume(false);
  verify(g.screen==Screen::Result&&g.keepFragmentPose&&g.run.keys==7&&g.profile.xp==xp&&g.profile.level==lv&&
         g.profile.coins==coins&&g.run.wins==13,"post-pickup resumption does not duplicate rewards");
  wait(g.resultLead()+.2f);press(Ok);
  verify(g.story==Story::Win&&g.lines.front().text=="EVE_080_000"&&g.lines.back().view=="level","separate retreat after fragment");
 }
 log("Reward audit: %d soul rows, %d rejected payments, %d card results, %d stat results, %d hand reveals, 22 icon selectors",prices,underfunded,cards,status,keys);
}
inline void Coverage::allText(){
 reset();
 int cues=0;
 for(int i=int(Story::Intro);i<=int(Story::End10);i++){
  if(i==int(Story::Fragment))g.run.keys=7;
  g.play(Story(i));
  for(int k=0;k<int(g.lines.size());k++){
   g.cue(k);g.fully=true;g.t=.6f;g.transition=0;g.viewTime=.2f;
   const Cue&c=g.lines[k];
   if(c.text.size())verify(!g.get(c.text).empty(),c.text);
   if(c.view.find("T_")==0)verify(g.p.movies.find(tag(c.view))||g.p.art.bank.find(tag(c.view)),c.view);
   for(auto&a:c.answers)verify(!g.get(a).empty(),a);
   scene();cues++;
  }
 }
 log("%d story cues inspected",cues);
 g.play(Story::Meet);g.cue(1);
 for(int style:{2,1,0,1}){
  g.opts.effects=style;
  for(int stage=1;stage<=3;stage++){
   g.run.look=stage;scene();
   verify(g.p.actor.grade==(style==2&&stage<3?stage:0)&&g.p.art.grade==g.p.actor.grade,"stage filter opt-in, level four keeps original character colour");
    verify(g.p.world.shelf[stage]&&g.p.world.shelfPatch[stage],"dialogue shelf in every look");
    verify(g.p.world.softShelf[stage]&&g.p.world.softPatch[stage],"shallow focus shelf and painting");
    g.p.world.warmLook(stage);
   verify(g.p.world.counterLook[stage]&&g.p.world.revealLook[stage],"original colour lookup counter");
   verify(g.saved.valid(),"filter setting persisted");
  }
 }
 g.opts.effects=1;g.run.look=0;
 reset();
 for(int i=1;i<=12;++i)for(int j=1;j<=4;j++){
  verify(!g.cardText(i,j).empty()&&!g.cardText(i,j,1).empty(),fmt("card%d_%d",i,j));
  verify(g.p.art.bank.find(tag(fmt("card%d_%d",i,j))),"card picture");
  int rows=g.p.paragraph(g.cardText(i,j,1),0,0,12,451,8,0);
  verify(rows>=1&&rows<=4,fmt("card%d_%d full text fits",i,j));
 }
 for(int id=0;id<SoulCount;id++){
  while(g.run.nextRank(id)){
   string key=g.run.soulKey(id);
   for(auto s:{"_NAME","_TEXT","_010","_020"})verify(!g.get(key+s).empty(),key+s);
   g.profile.coins=4000;
   if(!g.run.gainSoul(id,g.profile)){verify(false,"soul gain");break;}
  }
 }
 g.profile.endings=2047;g.profile.memos=(1<<19)-1;g.profile.trophies[0]=g.profile.trophies[1]=0xffffffffu;
 g.overlay(Layer::Book);
 constexpr int n[]={12,19,22,35,11};
 for(g.tab=0;g.tab<5;g.tab++)for(g.page=0;g.page<n[g.tab];g.page++)scene();
 g.tab=4;
 for(g.page=0;g.page<11;g.page++){
  press(Square);verify(g.gallery==0,"open unlocked ending art");
  int visits=0;
  do{scene();press(Right);visits++;}while(g.gallery>0&&visits<20);
  verify(visits<20&&g.gallery==0,"art pages loop");
  press(Back);verify(g.gallery<0&&g.layer==Layer::Book,"back from gallery");
 }
 g.profile.endings=0;g.page=0;press(Square);verify(g.gallery<0,"hidden art stays locked");
 g.profile.endings=2047;
 for(int i=0;i<10;i++){g.instructions(i);scene();}
}
inline void Coverage::rooms(){
 for(int room=0;room<3;room++)for(int rabbit=1;rabbit<=8;rabbit++){
  reset();g.run.paintings=2;g.visit.rest=1;g.visit.key=Silver;g.visit.room=room;g.visit.rabbit=rabbit;
  for(int j=0;j<6;j++)g.visit.offers[j]=j;
  g.openBar();
  for(int j=0;j<int(g.points.size());j++){
   g.moveTo(j);g.locate();const auto&a=g.points[j];
   verify(g.allowed(g.visit.x,g.visit.y),a.name+" position");
   verify(g.near==j,fmt("room%d item %d / %d %s at %.0f %.0f -> selected %d",room,j,(int)g.points.size(),a.name.c_str(),g.visit.x,g.visit.y,g.near));
   if(rabbit==1)scene();
  }
  for(int i=0;i<1200;i++){
   Input in;in.lx=(g.rng.pick(3)-1)*1.f;in.ly=-1.f;in.rx=sinf(i*.27f);
   in.ry=cosf(i*.12f);
   g.step(in,.07f);
   verify(g.allowed(g.visit.x,g.visit.y),"movement cannot leave navigation");
  }
 }
}
inline void Coverage::branches(){
 using S=Story;
 for(int id=0;id<11;id++){
  reset();
  auto&r=g.run;
  switch(id){
  case 0:case 4:case 5:
   if(id==4)r.candles=1;
   g.beginDuel();
   if(id==5){g.d.result=IceDeath;g.finishDuel();}
   else{g.d.result=Defeat;g.d.player=g.d.cap+(id==4?10:0);g.finishDuel();press(Ok);wait(.5f);press(Ok);verify(g.screen==Screen::Result,"skip only the result animation");press(Ok);}
   if(id==4){verify(g.story==S::Loss,"loss with candle");skip();verify(g.visit.room==1,"lost in bathroom");press(Back);}
   break;
  case 1:r.visits=2;r.visit.rest=1;g.enterRoom();skip();break;
  case 2:case 3:r.keys=3;r.ice=id==3?3:2;g.play(S::OpeningDoor);skip();break;
  case 6:g.play(S::Picture1);skip();verify(r.paintings==1,"first image");g.play(S::Picture2);skip();verify(r.paintings==2,"second image");g.play(S::Picture3);skip();break;
  case 7:r.tier=3;r.keys=3;g.play(S::Escape);skip();answer(2);skip();break;
  case 8:case 9:
   r.tier=3;r.keys=7;g.play(S::Escape);skip();answer(2);skip();skip();answer(0);skip();answer(1);skip();
   verify(r.tier==4&&r.finale==1&&g.screen==Screen::Battle,"final rounds available");
   r.wins=2;g.d.result=Victory;g.finishDuel();wait(g.resultLead()+.2f);press(Ok);skip();answer(id==8?0:1);skip();answer(0);break;
  case 10:r.challenge=1;r.round=99;g.beginDuel();g.d.result=Victory;g.finishDuel();wait(g.resultLead()+.2f);press(Ok);break;
  }
  ending(id);
 }
 reset();g.run.wins=3;g.run.prepareVisit(g.rng,g.profile,false,false);g.openBar();verify(g.visit.key==Silver,"first special soul");
 g.interact(1);press(Ok);verify(g.run.keys==1&&g.run.wins==0&&g.run.tier==2,"silver");
 skip();answer(1);skip();
 g.run.wins=3;g.run.prepareVisit(g.rng,g.profile,false,false);g.openBar();g.interact(1);press(Ok);
 verify(g.run.keys==3&&g.run.wins==0&&g.run.tier==3,"gold");
 skip();answer(0);skip();answer(1);skip();
 g.beginDuel();g.d.result=Victory;g.d.kiss=1;g.d.over=1;g.finishDuel();
 verify(g.run.keys==3&&g.story==Story::Fragment&&g.soloFragment,"fragment precedes reward");
 skip();wait(.32f);press(Ok);verify(g.run.keys==7&&g.story==Story::Fragment,"fragment");
 reset();g.visit.rest=1;g.openBar();g.interact(0);
 verify(g.screen==Screen::Explore&&g.tip==g.get("SYS_BAR_FAMROOM_STOOL"),"stool points toward bedroom");
 auto atDoor=[&](){for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::Room){g.interact(i);break;}
  verify(g.story==S::AtDoor,"room conversation");skip();};
 atDoor();answer(1);skip();verify(g.visit.rest&&g.screen==Screen::Explore,"not yet, continue exploring");
 atDoor();answer(0);skip();verify(!g.visit.rest&&!g.visit.room&&g.visit.yaw==-90,"ready to face bar");
 g.visit.rest=1;g.openBar();atDoor();answer(2);skip();
 verify(g.visit.x==-320&&g.visit.y==-355&&g.visit.pitch==-15,"original morning start");
 verify(g.screen==Screen::Memo&&g.visit.room==2&&g.profile.unlockedLust,"morning memo and unlock");
 press(Ok);press(Back);answer(1);verify(g.screen==Screen::Explore&&g.visit.room==2,"stay inside");
 press(Back);answer(0);skip();verify(!g.visit.room&&!g.visit.rest&&g.profile.unlockedLust,"return from room");
 reset();g.run.tier=3;g.run.keys=3;g.run.wins=2;
 verify(!g.run.hasKey(0)&&!g.run.hasKey(1),"swallowed keys unavailable");
 for(int i=0;i<int(g.points.size());++i)if(g.points[i].kind==Place::Toilet)g.interact(i);
 verify(g.screen==Screen::Explore&&g.visit.room==0,"toilet door locked on win");
 g.beginDuel();g.d.result=Victory;g.finishDuel();wait(g.resultLead()+.2f);press(Ok);skip();
 verify(g.story==S::ReturnKeys&&g.lines[g.current].view=="pair","keys returned");
 wait(.31f);answer(0);answer(0);skip();verify(g.run.recovered()&&g.run.hasKey(0)&&g.run.hasKey(1),"both keys collected");
 reset();g.run.tier=3;g.run.keys=3;g.run.wins=2;
 g.beginDuel();g.d.result=Victory;g.d.kiss=g.d.over=1;g.finishDuel();skip();
 verify(!g.soloFragment&&g.story==S::Fragment&&g.lines[g.current].view=="pair"&&!g.run.recovered(),"joint event starts with both keys");
 wait(.31f);click(596,382);verify(g.which==2&&!g.run.recovered(),"right key selected by touch");
 click(601,380);verify(g.which==2,"no repeated pickup");
 click(434,357);verify(g.run.recovered()&&g.run.keys==3,"left key before fragment");wait(1.05f);
 verify(g.lines[g.current].view=="fragment-pick","joint event drops fragment after both keys");
 wait(.26f);press(Ok);wait(.20f);press(Ok);wait(.55f);
 verify(g.lines[g.current].text=="EVE_110_020"&&g.run.keys==7,"joint event continues original key dialogue");
 skip();verify(g.screen==Screen::Explore,"joint reward exploration");
 for(int n=0;n<3;n++){
  int j=0;while(j<int(g.points.size())&&(g.points[j].kind!=Place::KeyItem||g.points[j].id!=n))++j;
  verify(j<int(g.points.size()),"visible collected key");
  if(j==int(g.points.size()))continue;
  press(Select);verify(g.layer==Layer::Jump&&89+g.jumpSpacing()*(g.points.size()-1)<506,"key destinations fit in jump list");
  click(747,int(89+j*g.jumpSpacing()));wait(.30f);
  verify(g.layer==Layer::None&&g.near==j,"jump to displayed key");
  click(480,272);verify(g.layer==Layer::ItemRead&&g.row==n,"read key by touching it");
  click(480,462);verify(g.layer==Layer::None&&g.run.keys==7,"close item by touch");
 }
 for(int life=1;life<=3;life++){
  reset();g.lifeBefore=life;g.run.candles=life-1;g.run.prepareVisit(g.rng,g.profile,true,false);
  g.play(S::Loss);verify(g.lines.front().text==fmt("EVE_%03d_000",20+life),"loss voice before bathroom");skip();
  verify(g.visit.room==1&&g.saved.valid(),"defeat saved in bathroom");g.resume();
  press(Back);verify(g.story==S::ToBar&&g.lines[2].text==fmt("EVE_%03d_%03d",20+life,life==3?30:20),"return voice after resume");
  skip();verify(g.screen==Screen::Battle,"return automatically starts next round");
 }
 reset();g.run.challenge=1;g.run.round=6;g.profile.coins=800;g.startNext(10);
 verify(g.run.round==15&&g.profile.coins==0,"challenge skip ten");
}
inline void Coverage::restored(){
 using S=Story;using P=Phase;
 reset();
 for(int i=0;i<5;i++){
  string key=i<3?fmt("EPILOGUE_000_%03d",i*10):fmt("EPILOGUE_010_%03d",(i-3)*10);
  verify(!g.get(key).empty()&&g.sound.has(key),"epilogue speech "+key);
 }
 verify(g.words.keys.size()==1442,"System locale and Event locale merged");
 reset();g.run.tier=4;g.run.wins=2;g.run.finale=1;g.opts.animation=1;g.beginDuel();
 g.d.femme=g.d.fcap-1;g.setPhase(P::Reveal,1.f);g.nextPhase();
 verify(g.phase==P::Cheers&&g.phaseLen>=3.4f,"full final toast");
 g.nextPhase();verify(g.phase==P::Drink&&g.phaseLen>=4.3f,"full final drink");
 reset();g.opts.animation=1;g.run.tier=4;g.play(Story::DrinkTogether);answer(0);
 wait(.45f);verify(g.history.back().find("BATTLE_CHEERS_PHASE040_")==0,"last bar toast voice");
 wait(5.3f);verify(g.history.back().find("BATTLE_D-HIGH_PHASE040_")==0,"last bar drink voice");
 reset();g.startBar();verify(g.barFace==9,"bar greeting script pose");
 reset();
 for(int screen=0;screen<2;screen++)for(int target:{0,1})for(int legacy:{0,1}){
  int cx=screen?354:367,cy=screen?463:427,w=screen?224:206,gap=screen?252:226;
  Input in;in.tx=legacy?cx+target*gap:target?859:100;in.ty=legacy?cy:446;
  g.sel=1-target;
  verify(g.handInput(in,cx,cy,w,gap)&&g.sel==target,"reward/retry palm and legacy targets");
 }
 Input middle;middle.tx=480;middle.ty=330;
 verify(!g.handInput(middle,367,427,206,226),"reward caption cannot trigger purchase");
 for(int n=0;n<10;n++)verify(g.p.art.bank.find(tag(fmt("focusDigit%d",n)))!=nullptr,"focus digit");
 g.opts.animation=1;g.setScreen(Screen::Notice,0);wait(.77f);scene();
 verify(g.p.actor.clip==tag("T_FAM_STANDBY_A_TYPEC_07"),"WB_Boot loops the original keyed mascot");
 wait(4.80f);scene();
 verify(g.screen==Screen::Logo&&g.p.overlay.clip==tag("T_PRERENDER_OP_SC")&&g.sound.song==tag("T_PRERENDER_OP_SC"),"localized OP runs at boot");
 wait(.85f);press(Ok);verify(g.screen==Screen::Title&&g.sound.song==tag("bgm010"),"skip OP enters title and changes music");
 g.newGame(false,false);wait(.32f);scene();
 verify(g.openingLead>5&&g.saying==g.get("SYS_NEWGAME_000"),"new game welcome over title door");
 verify(g.p.actor.clip==tag("T_PRERENDER_DOOR_OPEN")&&g.p.actor.index>=0,"title door animation plays");
 wait(5.5f);scene();verify(g.screen==Screen::Script&&g.story==S::Intro&&g.current==0,"door leads directly to intro without another 40 s movie");
 g.newGame(false,false);wait(.4f);press(Start);
 verify(g.layer==Layer::Confirm&&g.option==1,"default skip does not drop exploration");
 click(480,350);verify(g.screen==Screen::Opening&&g.layer==Layer::None,"lower button resumes door");
 press(Start);click(480,300);verify(g.screen==Screen::Battle&&g.layer==Layer::None,"upper button goes to first duel");
 g.newGame(false,false);wait(.4f);press(Start);click(480,401);
 verify(g.screen==Screen::Explore&&g.introBattle,"touch alternate route to entrance");
 g.newGame(false,false);wait(.2f);press(Ok);verify(g.story==S::Intro&&g.screen==Screen::Script,"advance to intro");
 reset();g.beginDuel();g.newTurn();wait(.7f);
 auto rng=g.rng.value;
 int balance=g.profile.coins,requested=g.sel;
 int drinks[]={g.d.bottles[0],g.d.bottles[1],g.d.bottles[2]};
 press(Down);wait(.33f);scene();
 verify(g.bottleFocus==1&&g.boardFlip==1.f,"look at middle bottle");
 press(Right);verify(g.boardIndex==2,"turn to last bottle");
 press(Left);press(L);verify(g.boardIndex==0,"turn to first bottle");
 press(Back);wait(.33f);verify(g.bottleFocus<0&&g.boardFlip==0,"return without choosing");
 click(538,230);wait(.25f);scene();verify(g.bottleFocus==2,"touch bottle label");
 click(422,277);verify(g.bottleFocus==0,"touch adjacent bottle");
 click(423,246);verify(g.bottleFocus<0,"touch bottle to return");
 click(878,264);verify(g.layer==Layer::Inspect&&g.bottleFocus<0,"hand button");press(Ok);wait(.32f);
 for(int i:{0,1,3}){
  click(i==0?908:i==1?698:198,i==0?116:i==1?369:205);
  verify(g.layer==Layer::Guide&&g.page==i&&g.sub==99,"PC help hotspot");scene();
  click(473,362);verify(g.layer==Layer::None,"dismiss battle help");
 }
 verify(g.phase==P::Bottle&&g.bottleFocus<0&&g.sel==requested&&g.rng.value==rng&&g.profile.coins==balance&&std::equal(drinks,drinks+3,g.d.bottles),"inspect preserves offer");
 reset();g.beginDuel();
 for(auto mode:{P::Bottle,P::Rules}){
  g.setPhase(mode);g.d.count=0;g.sel=1;g.d.choices[0]=Twice;
  for(int id:{1,4,8,7,9})g.d.add(id);
  g.hand=2;
  u32 state=g.rng.value;
  int coins=g.profile.coins;
  press(Up);verify(g.layer==Layer::Inspect&&g.row==2,"inspect from choice");
  float frozen=g.pt;press(Right);press(R);press(Left);
  verify(g.row==3&&g.pt==frozen,"independent inspection cursor and clock");
  wait(.52f);verify(!g.inspectBack&&g.inspectFrame==1&&g.inspectRaise==1,"decorative frame and inspection focus");
  press(Down);wait(.33f);scene();
  verify(g.inspectBack&&g.row==3&&g.inspectRaise==0&&g.pt==frozen,"focus return, lower the card");
  press(Up);wait(.32f);verify(g.layer==Layer::Inspect&&!g.inspectBack&&g.row==3&&g.pt==frozen,"restore same card");
  scene();press(Back);
  verify(g.layer==Layer::None&&g.phase==mode&&g.hand==2&&g.sel==1&&g.d.count==5&&g.profile.coins==coins&&g.rng.value==state,"close inspection without side effects");
  g.d.rules[0]=Blind;click(874,264);scene();
  verify(g.layer==Layer::Inspect&&g.inspectingHidden(g.row),"concealed inspection");
  click(160,194);verify(g.row==1,"touch arrow");
  click(698,443);verify(g.layer==Layer::Guide&&g.previous==Layer::Inspect,"card information");scene();
  press(Ok);verify(g.layer==Layer::Inspect&&g.row==1,"card guide returns to inspected hand");
  click(805,453);verify(g.layer==Layer::None,"touch close");
  g.d.rules[0]=0;g.d.count=0;press(Up);press(R);scene();press(Ok);
  verify(g.layer==Layer::None&&g.d.count==0,"empty hand inspection");
  press(Tri);verify(g.layer==Layer::Status,"status control");press(Back);
  click(53,29);verify(g.layer==Layer::Pause,"pause control");press(Back);
 }
 reset();g.beginDuel();g.d.drinks=3;g.newTurn();
 verify(g.phase==P::Rules&&g.ruleIntro(),"third drink opens rule proposal before animation");
 int offerBalance=g.profile.coins;
 press(Square);verify(g.phase==P::Rules&&g.profile.coins==offerBalance,"fast-forward proposal without spending");
 click(698,363);verify(g.layer==Layer::Guide&&g.page==4,"rule help by touch");press(Back);
 int quoted=g.d.ruleCost(g.run);press(Square);
 verify(g.phase==P::RulesPick&&g.sel==0&&g.profile.coins==offerBalance-quoted,"reroll price applied once");
 wait(.92f);verify(g.phase==P::Rules&&g.d.drinks==3,"reroll returns to proposal");
 int selected=g.d.choices[0],pair=g.d.choices[1];
 press(Ok);wait(.89f);scene();
 verify(g.phase==P::RulesPick&&g.sel==1&&g.d.choices[0]==selected,"accept poses before cut-in");
 wait(.88f);scene();verify(g.phase==P::Cutin&&g.d.drinks==3,"cut-in before rule takes effect");
 wait(1.86f);verify(g.phase==P::Bottle&&g.d.drinks==0&&!g.d.choices[0]&&g.d.rules[0]==selected&&g.d.rules[1]==pair,"apply accepted rule once");
 reset();g.run.paintings=2;g.profile.memos=0;
 verify(g.noteSeen(16)&&g.noteSeen(17)&&!g.noteSeen(18),"old in-progress painting save");
 g.play(S::Picture3);verify(g.lines.back().text=="SYS_DIALOGUE_FEMMEART_03_TEXT","first painting secret");
 skip();ending(6);g.resume(true);g.play(S::Picture3);
 verify(g.lines.back().text=="PAST_020_060","no repeat ending tutorial");
 skip();verify(g.screen==Screen::Explore&&g.run.paintings==3,"revisiting the painting no longer forces an ending");
 g.play(S::Secret);skip();verify(g.screen==Screen::Explore&&g.visit.read==1,"documents do not replay the painting ending");
 g.overlay(Layer::Book);g.tab=1;g.page=16;scene();press(Square);scene();
 verify(g.gallery==0,"painting gallery from memo");
 press(Left);scene();verify(g.page==18,"painting gallery wraps");
 press(Right);press(Back);verify(g.page==16&&g.gallery<0,"return from painting gallery");
 reset();g.profile.memos=1<<17;g.overlay(Layer::Book);g.tab=1;g.page=16;
 press(Square);verify(g.gallery<0,"unseen painting hidden");
 g.page=17;press(Square);press(Left);scene();verify(g.gallery==0&&g.page==17,"single unlocked page only");
 reset();g.run.challenge=1;g.play(S::Picture3);skip();
 verify(g.screen==Screen::Explore&&g.profile.memos==0&&!g.noteSeen(18),"challenge painting does not mark tips");
 for(int animated=0;animated<=1;++animated){
  reset();g.opts.animation=animated;g.profile.coins=100;g.profile.memos=(1<<13)-1;int coins=g.profile.coins;
  for(int n=0;n<2;++n){
   g.visit.rabbit=1;g.openBar();
   for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::Rabbit){g.interact(i);break;}
   wait(1.f);scene();verify(g.profile.coins==coins+50*(n+1)&&g.visit.rabbit==0,"PC rabbit coin amount");
   if(n==0){verify(g.screen==Screen::Memo&&g.readId==14,"rabbit skips room diary");press(Back);}
   else verify(g.screen==Screen::Explore&&g.readId<0&&!g.noteSeen(13)&&!g.noteSeen(15),"empty rabbit pool returns control");
   verify(g.saved.valid(),"rabbit progress persists");
  }
 }
 reset();g.opts.animation=1;g.confirm(Prompt::Documents);scene();press(Ok);
 verify(g.layer==Layer::None&&g.screen==Screen::Explore,"documents cancel is default");
 g.confirm(Prompt::Documents);press(Left);press(Ok);verify(g.story==S::Secret,"documents read");
 reset();g.run.visits=0;g.profile.memos=0;
 auto has=[&](const string&v){return std::any_of(g.lines.begin(),g.lines.end(),[&](const Cue&c){return c.view==v;});};
 g.play(S::Room);verify(has("lust-soul")&&has("lust-tip"),"first room scene");
 g.profile.memos|=1<<15;g.play(S::Room);verify(!has("lust-tip")&&!has("lust-soul"),"tip only once");
 g.run.visits=2;g.profile.memos=0;g.play(S::Room);verify(!has("lust-soul"),"third visit branches before tip");
 reset();g.play(S::End3);
 verify(has("frozen-corridor"),"frozen corridor");g.cue(4);wait(2.1f);scene();
 verify(g.current==5&&g.viewTime>=1.9f&&g.lines[5].duration==0,"ghost appears over hand");
 press(Ok);scene();verify(g.backdrop=="frozen-corridor"&&g.p.overlay.index==0,"paused corridor");
 // A border with a skip button must offer the same confirmation on
 // touch as on START. Closing it must leave the interrupted cue in place.
 auto touchSkip=[&](const char*what){
  wait(.36f);scene();int before=g.current;
  click(809,441);
  verify(g.layer==Layer::Confirm&&g.prompt==Prompt::Skip&&g.current==before,what);
  if(g.layer==Layer::Confirm){press(Back);verify(g.layer==Layer::None&&g.current==before,"resume framed event");}
 };
 reset();g.run.visits=0;g.profile.memos=0;g.opts.animation=1;g.play(S::Room);
 int arrival=int(g.lines.size())-2;
 g.cue(arrival);touchSkip("room soul skip button");
 g.cue(arrival+1);g.opts.autoText=1;wait(2.4f);
 verify(g.screen==Screen::Script&&g.backdrop=="lust-tip","story tip waits for OK");
 if(g.screen==Screen::Script&&g.backdrop=="lust-tip"){
  press(R,.18f);click(81,74);click(810,441);
  verify(g.backdrop=="lust-tip"&&g.layer==Layer::None,"tip consumes background input");
  click(479,347);
  verify(g.screen==Screen::Memo&&g.visit.room==2&&g.readId==13&&g.noteSeen(15)&&g.run.visits==1,"room tip OK returns to diary");
 }
 reset();g.play(S::End3);
 g.cue(4);touchSkip("blood hand movie skip button");
 g.cue(5);touchSkip("frozen hand skip button");
 g.cue(6);touchSkip("frozen corridor skip button");
 reset();g.play(S::End9);verify(!has("T_EVENT_060_040"),"post-credit picture not shown early");
 skip();verify(g.screen==Screen::Credits,"ending credits");press(Back);
 verify(g.story==S::ExitEpilogue&&g.lines.size()==4&&g.lines.front().text=="EPILOGUE_000_000"&&g.lines.back().view=="T_EVENT_060_040","post-credit lines then original art");
 g.cue(3);wait(1);scene();press(Ok);verify(g.screen==Screen::Ending&&g.ending==9,"post-credits continue");
 reset();g.ending=9;g.play(S::ExitEpilogue);readTail();
 reset();g.ending=2;g.play(S::ExitEpilogue);touchSkip("ordinary epilogue keeps skip");skip();
 verify(g.screen==Screen::Ending&&g.ending==2,"ordinary tail still reaches its ending");
 reset();g.run.challenge=1;g.run.wins=99;g.run.round=100;g.startEnding(10);u32 writes=g.saved.writes;
 wait(.8f);press(Ok);verify(g.screen==Screen::Script&&g.story==S::ChallengeEpilogue,"post-challenge tail");
 readTail();verify(g.screen==Screen::Ending&&g.started&&g.saved.writes==writes&&g.ending==10,"no duplicate save");
 press(Back);verify(g.screen==Screen::Title,"post-challenge exit");
 reset();g.opts.animation=1;g.profile.xp=28;g.beginDuel();
 g.d.xp=5;g.d.result=IceDeath;g.finishDuel();ending(5);
 const int initialWins=g.run.wins;const auto initialCheckpoint=g.saved.current.checkpoint;writes=g.saved.writes;
 wait(.8f);press(Ok);wait(.77f);scene();
 verify(g.started&&g.endingReadyAge()<0&&g.pendingGrowth&&g.experience(g.cueTime).level==1,"ending replay starts at the old level");
 verify(g.saved.current.checkpoint==BeforeDuel&&g.saveInd>0,"retry toast retains battle checkpoint");
 press(Ok);wait(.26f);scene();
 verify(g.layer==Layer::None&&g.endAction<0&&g.saved.writes==writes&&g.profile.level==2&&g.profile.xp==3,"skip growth consumes only the skip");
 press(Tri);verify(g.layer==Layer::Guide&&g.sub==99,"growth help before retry");press(Back);
 click(850,420);wait(.23f);scene();
 verify(g.endAction>.2f&&g.sel==1&&g.saved.current.checkpoint==initialCheckpoint,"palm locks retry while the hand moves");
 press(Left);verify(g.sel==1,"no change while committed");press(Ok);
 verify(g.screen==Screen::Battle&&g.profile.level==2&&g.profile.xp==3&&g.run.wins==initialWins,"battle retry keeps one XP payout");
 reset();g.profile.level=8;g.profile.xp=3;g.d.startLv=1;g.d.xp=300;
 g.startEnding(1);wait(.75f);press(Ok);wait(1.1f);
 verify(g.endingReadyAge()>=0&&g.experience(.2f).level==8&&g.experience(.2f).xp==3,"exploration ending does not replay a previous battle");
 click(110,410);wait(.55f);scene();verify(g.endAction>.5f&&g.sel==0,"left title animation");
 wait(.9f);verify(g.screen==Screen::Title&&g.saved.current.checkpoint==InBar,"hand completes to title, search checkpoint retained");
 reset();
}
inline void Coverage::dynamics(){
 // Once the last glass has been accepted, only the authored timers
 // advance the toast, the optional card transfer and the moving score.
 auto timedDrink=[&](Phase phase,int hz,int input){
  if(g.phase!=phase||g.phaseLen<=0){verify(false,"entered timed drink phase");return;}
  const float end=g.phaseLen;
  float elapsed=g.pt;
  int i=0;
  while(g.screen==Screen::Battle&&g.phase==phase&&i<1200){
   Input noise;
   if(input==0)noise.held=noise.pressed=Ok;
   if(input==1)noise.held=noise.pressed=Back;
   if(input==2)noise.held=R;
   if(input==3){noise.tx=(i%2)?809:479;noise.ty=(i%2)?441:317;}
   g.step(noise,1.f/hz);elapsed+=1.f/hz;++i;
  }
  verify(g.layer==Layer::None&&g.phase!=phase&&elapsed+.0001f>=end&&elapsed<end+1.01f/hz,
    fmt("natural drink phase=%d input=%d hz=%d",(int)phase,input,hz));
 };
 for(int enabled:{0,1})for(int hz:{30,60})for(int input=0;input<4;input++){
  reset();g.opts.animation=enabled;g.beginDuel();
  g.d.start(g.profile,g.run,g.rng);g.d.cap=g.d.fcap=99;g.d.count=0;
  g.d.needed=input==1?2:1;
  g.setPhase(Phase::Glass);g.selectGlass(0);
  if(g.d.needed==2){
   verify(g.phase==Phase::Glass&&g.d.chosen==1,"second pick stays interactive");g.selectGlass(1);
  }
  const int p=g.d.player,f=g.d.femme,power=g.d.sidePower(1),foe=g.d.sidePower(2);
  timedDrink(Phase::Reveal,hz,input);timedDrink(Phase::Cheers,hz,input);timedDrink(Phase::Drink,hz,input);
  verify(g.d.player==p+power&&g.d.femme==f+foe&&g.d.drinks==1,"one settlement after drink");
  timedDrink(Phase::Judge,hz,input);
  verify(g.phase==Phase::DrawCards&&g.d.drinks==1&&g.visualF==g.d.femme&&g.visualP==g.d.player,
         "full score before deal");
  wait(.23f);press(Ok);
  verify(g.phase!=Phase::DrawCards,"separate deal remains skippable");
 }
 g.opts.animation=1;
 // PC 1.0.2, 06.6 to 08.8. Both displays encode 252 earned points.
 reset();g.run.hard=0;g.profile.level=7;g.profile.xp=16;g.profile.coins=216;
 g.profile.award(17);g.title();g.menu=0;press(Ok);press(Left);press(Ok);
 verify(g.screen==Screen::Difficulty&&!g.sel,"difficulty from existing story");
 press(Down);scene();
 verify(g.saved.slot(false).profile.level==7&&g.saved.slot(false).profile.xp==16,"difficulty preview leaves save intact");
 press(Back);verify(g.screen==Screen::Title&&g.profile.level==7&&g.profile.xp==16,"cancel difficulty");
 g.menu=0;press(Ok);press(Left);press(Ok);press(Down);press(Ok);
 verify(g.run.hard&&!g.run.challenge&&g.profile.level==6&&g.profile.xp==30&&g.profile.gaugeLimit(true)==64,
        "difficulty converts 7 + 16/54 to 6 + 30/64");
 verify(g.profile.coins==216&&g.profile.trophy(17)&&g.run.candles==2,"difficulty preserves wallet, collections and new lives");
 skip();
 verify(g.d.cap==20&&g.d.fcap==9&&g.d.handMax==4&&g.d.count==1,"recorded 9/20 opening after changing difficulty");
 g.title();g.newGame(false,false);
 verify(g.profile.level==7&&g.profile.xp==16&&g.profile.gaugeLimit(false)==54,"difficulty round trip");
 reset();g.run.hard=1;g.profile.level=9;g.profile.xp=0;g.title();
 g.newGame(false,false);verify(g.profile.level==10&&g.run.candles==3,"recompute candles on a different threshold");
 g.newGame(false,true);verify(g.profile.level==9&&!g.profile.xp&&g.run.candles==2,"round trip below candle unlock");
 reset();g.run.round=4;g.profile.level=6;g.profile.xp=30;g.profile.coins=216;g.profile.award(17);g.title();
 press(R);verify(g.layer==Layer::Confirm&&g.prompt==Prompt::Challenge,"new challenge prompt");
 press(Left);press(Ok);verify(g.story==Story::FirstChallenge&&g.run.challenge,"first challenge intro");
 skip();verify(g.screen==Screen::Battle&&g.d.cap==15&&g.d.fcap==9&&g.profile.coins==300&&g.profile.level==1&&g.profile.trophy(17),"first challenge from menu");
 g.profile.coins=323;g.profile.memos|=2;g.run.round=2;g.checkpoint(BeforeDuel);
 g.title();verify(g.menu==2&&g.saved.slot(false).run.round==4&&g.saved.slot(false).profile.coins==216,"second slot preserves story");
 press(Up);press(Ok);verify(g.screen==Screen::Explore&&!g.run.challenge&&g.run.round==4&&g.profile.coins==216&&g.profile.level==6&&g.profile.xp==30&&(g.profile.memos&2),"story resume after challenge");
 g.title();press(R);verify(g.layer==Layer::Challenge,"secondary challenge menu");
 press(Down);press(Ok);verify(g.layer==Layer::Confirm&&g.prompt==Prompt::Challenge,"challenge overwrite prompt");
 press(Back);verify(!g.run.challenge&&g.saved.slot(true).run.round==2,"cancel overwrite keeps both slots");
 press(R);press(Ok);verify(g.screen==Screen::Battle&&g.run.challenge&&g.run.round==2&&g.profile.coins==323,"challenge resume with distinct stats");
 g.title();click(480,306);verify(g.layer==Layer::Confirm&&g.prompt==Prompt::Overwrite,"story overwrite prompt");
 press(Ok);verify(g.layer==Layer::None&&g.saved.slot(false).profile.coins==216&&g.saved.slot(true).profile.coins==323,"default cancels overwrite");
 reset();g.beginDuel();g.profile.coins=100;g.d.count=0;g.d.handMax=2;g.hand=0;
 for(int id:{Check,DoubleDrink,Cool,Multiply})g.d.add(id);
 g.setPhase(Phase::Discard);press(Ok);press(Right);press(Ok);
 verify(g.discardMask==3&&g.d.count==4&&g.profile.coins==100,"discard pending");
 press(Back);click(840,415);verify(!g.discardMask&&g.d.count==4&&g.profile.coins==100,"discard undo");
 press(Ok);press(Right);press(Right);press(Ok);click(840,415);
 if(g.opts.animation){
  verify(g.d.count==4&&g.discardMask==10&&g.phaseLen>1.f&&g.profile.coins==100,"two-card snap");
  wait(2.f);
 }
 verify(g.d.count==2&&g.d.cards[0].id==Check&&g.d.cards[1].id==Cool&&g.profile.coins==140&&g.d.coins==40&&g.d.turn==2,"discard commit together");
 g.setPhase(Phase::Hand);g.hand=1;click(818,260);verify(g.seeTable(),"view table from hand");
 press(Back);verify(!g.duelReady&&g.hand==1,"button return preserves card focus");click(698,417);verify(g.layer==Layer::Guide&&g.sub==99,"help on selected card");
 press(Ok);verify(g.phase==Phase::Hand&&g.layer==Layer::None&&g.hand==1,"card selection after help");
 reset();
 g.title();g.live.checkpoint=Empty;g.saved.current.checkpoint=Empty;g.menu=0;
 click(480,325);verify(g.screen==Screen::Difficulty,"touch menu");
 click(650,288);verify(g.sel==1&&g.screen==Screen::Difficulty,"touch hard mode");
 click(650,136);click(462,415);verify(g.screen==Screen::Opening,"touch difficulty");
 press(Start);scene();press(Square);
 verify(g.screen==Screen::Explore&&g.introBattle&&g.visit.x>520&&g.points.size()==1,"stop at entrance instead of skipping walking");
 press(Square);press(Ok);verify(g.story==Story::Meet,"walk prompt conversation");
 skip();verify(g.screen==Screen::Battle,"skip intro");
 wait(1.7f);click(113,406);wait(.38f);verify(g.phase==Phase::BottlePick&&g.d.changes==1,"touch starts rack replacement");
 wait(.51f);verify(g.phase==Phase::Bottle&&g.d.changes==1,"touch reroll");
 {
  const int before=g.profile.coins,fee=g.d.changeCost(),spent=g.d.spent;
  const auto prev=g.rng.value;
  verify(g.sel==1&&fee>0,"safe default, next replacement costs coins");
  click(537,215);press(Right,.033f);press(Left,.033f);click(113,406);
  verify(g.phase==Phase::Bottle&&g.bottleFocus<0&&g.sel==1&&g.rng.value==prev&&
         g.profile.coins==before&&g.d.spent==spent,"dismiss preview, do not pay");
  press(Square,.033f);press(Square,.033f);press(Square,.033f);
  verify(g.phase==Phase::BottlePick&&g.d.changes==2&&g.profile.coins==before-fee&&
         g.d.spent==spent+fee,"repeated presses during change charge once");
  wait(.90f);
  const auto newRoll=g.rng.value;
  int remaining=g.profile.coins;g.profile.coins=0;
  press(Square,.033f);
  verify(g.phase==Phase::Bottle&&g.d.changes==2&&g.rng.value==newRoll&&
         g.profile.coins==0&&g.d.spent==spent+fee,"refuse unaffordable swap without reroll");
  g.profile.coins=remaining;
  press(Right);
 }
 click(838,406);wait(2.82f);verify(g.phase==Phase::Glass&&!g.d.count,"no hand at level one");
 click(878,309);verify(g.seeTable(),"status in glass phase");scene();click(804,496);
 click(480,365);verify(g.phase==Phase::Reveal&&g.d.chosen==1,"touch glass");
 reset();g.beginDuel();wait(1.5f);
 for(int id=1;id<=10;id++){
  g.d.start(g.profile,g.run,g.rng);g.d.cap=50;g.d.player=id==Kiss?47:15;g.d.count=0;g.d.add(id);g.d.add(Check);
  g.setPhase(Phase::Hand);g.hand=0;g.selectTrick(0);
  if(g.phase==Phase::Target)press(Ok);
  if(id==Smash||id==Flip)verify(g.phase==Phase::Skill&&g.target==1,"select glass before hand film");
  if(id==Kiss){
   verify(g.phase==Phase::Glass&&g.forced,"kiss goes directly to glass");
   press(Ok);
   timedDrink(Phase::Reveal,60,0);timedDrink(Phase::Cheers,60,1);timedDrink(Phase::Drink,60,2);
   verify(g.phase==Phase::KissAction,"kiss is played after cheers");
   wait(2.f);scene();wait(3.2f);scene();timedDrink(Phase::KissAction,60,3);
   verify(g.phase==Phase::Judge&&g.d.deltaP==0,"kiss transfer after animation");continue;
  }
  verify(g.phase==Phase::Skill,fmt("skill%d",id));wait(.38f);scene();
  int previousCoins=g.profile.coins;auto seed0=g.rng.value;
  verify(g.d.count==2&&!g.d.usedCards,"no early card charge");
  if(id==Check||id==Multiply||id==Cool||id==Smash||id==Flip){
   click(810,441);
   verify(g.phase==(id==Cool?Phase::Hand:Phase::Target)&&g.d.count==2&&g.profile.coins==previousCoins&&g.rng.value==seed0&&!g.d.cups[1].known,"cancel leaves card and rng intact");
   press(Ok);wait(.2f);click(690,442);
  }else press(Ok);
  if(id==Flip){
   verify(g.phase==Phase::FlipCoin&&g.d.coinGlass==1&&g.d.count==1,"coin widget follows hand film");
   wait(.33f);scene();bool devil=g.coinFrame()>=5&&g.coinFrame()<14;
   press(Ok);verify(g.phase==Phase::CoinResult&&g.devilCoin==devil,"stop on the visible coin face");
   wait(.26f);scene();press(Ok);
   verify(g.d.coinGlass<0&&g.d.cups[1].known&&g.d.cups[1].kind==(devil?4:3),"side determines drink");
  }
  if(g.phase==Phase::SkillEffect){wait(.18f);scene();press(Ok);}
  verify(g.d.usedCards==1&&g.profile.coins==previousCoins,"one card charged after film");
  if(id==Smash)verify(g.phase==Phase::Reveal&&g.d.chosen==1&&g.d.cups[1].side==3,"no second pick after breaking glass");
  else verify(g.phase==Phase::Hand||g.phase==Phase::Glass,"skill end");
 }
 // A cancelled film costs nothing. Confirming it commits the card and
 // tax once irrespective of speed, effects, and touch vs. button input.
 for(int fx:{0,1})for(int movie:{0,1})for(int type:{int(Check),int(Smash),int(Multiply),int(Flip)}){
  reset();g.opts.animation=movie;g.opts.effects=fx;g.beginDuel();
  g.profile.coins=250;g.d.tax=100;g.d.cap=50;g.d.player=16;
  g.d.count=0;g.d.add(type);g.d.add(Check);g.setPhase(Phase::Hand);g.hand=0;
  auto before=g.rng.value;
  press(Ok);verify(g.phase==Phase::Target,"target before film");
  click(579,415);verify(g.phase==Phase::Skill&&g.target==2,"right glass selected");
  wait(.15f);press(Back);
  verify(g.phase==Phase::Target&&g.glass==2&&g.profile.coins==250&&!g.d.usedCards&&g.rng.value==before,"no tax or RNG on cancel");
  click(381,427);wait(.2f);press(Ok);
  verify(g.d.usedCards==1&&g.profile.coins==150&&g.d.spent==100&&g.d.count==1,"one tax on commitment");
  if(type==Flip){
   verify(g.phase==Phase::FlipCoin&&g.d.coinGlass==0,"coin on left glass");
   press(Back);verify(g.phase==Phase::FlipCoin,"committed card cannot be cancelled");
   for(int f=0;f<18&&((g.coinFrame()>=5&&g.coinFrame()<14)!=bool(fx));++f)press(0,1.f/30);
   press(Ok);verify(g.phase==Phase::CoinResult&&g.devilCoin==bool(fx),"coin can stop on either visible side");
   wait(.18f);press(Ok);
   verify(g.d.cups[0].kind==(fx?4:3)&&g.d.cups[0].known,"water or spirit");
  }
  verify((g.phase==Phase::SkillEffect)==bool(fx&&movie),"animation and effects independently switchable");
  if(g.phase==Phase::SkillEffect){wait(.14f);press(Ok);}
  if(type==Smash)verify(g.phase==Phase::Reveal&&g.d.breakCup&&g.d.cups[0].side==3,"automatic smash reveal");
  else verify(g.phase==Phase::Hand,"return to second card");
  verify(g.d.spent==100&&g.profile.coins==150&&g.d.usedCards==1,"no duplicate commitment");
 }
 reset();g.beginDuel();
 for(int face=1;face<=15;face++){g.p.begin();g.backdropScene(0,face);g.p.finish();gpu::present();}
 reset();g.beginDuel();g.d.result=Victory;g.d.xp=19;g.d.femme=g.d.fcap;g.profile.earn(100);g.finishDuel();
 verify(g.saved.current.checkpoint==PostDuel,"save result before leaving");
 int earned=g.profile.coins,experience=g.profile.xp;
 g.title();press(Ok);
 verify(g.screen==Screen::Result&&g.outcome==Victory&&g.profile.coins==earned&&g.profile.xp==experience,"restore result");
 wait(g.resultLead()+.1f);press(Ok);skip();verify(g.screen==Screen::Explore&&g.profile.coins==earned&&g.profile.xp==experience&&g.run.wins==1,"result applied only once");
 reset();g.profile.coins=100;g.profile.xp=20;g.beginDuel();g.d.result=Victory;g.d.xp=45;
 g.finishDuel();verify(g.profile.level==3&&g.profile.xp==2&&g.run.candles==1,"multi-level settlement");
 g.title();press(Ok);
 verify(g.screen==Screen::Result&&g.d.startXP==20,"resume XP replay");
 g.afterDuel();verify(g.story==Story::Win,"regular win dialogue");
 g.opts.animation=1;g.cue(int(g.lines.size())-1);wait(.65f);scene();
 verify(g.showingLevel()&&g.experience(g.cueTime).xp==20&&g.saved.current.checkpoint==PostDuel,"XP lead");
 wait(.55f);auto first=g.experience(g.cueTime);
 verify(first.level==2&&first.xp==0&&first.need==33&&g.saved.current.checkpoint==InBar,"XP rolls through first level");
 click(330,370);verify(g.cueTime<1.30f&&g.layer==Layer::None,"tap outside skip ignored");
 wait(1.58f);auto second=g.experience(g.cueTime);
 verify(second.level==3&&second.xp==0&&g.layer==Layer::None,"second crossing, help waits");
 wait(.35f);scene();
 verify(g.showingLevel()&&g.layer==Layer::Guide&&g.page==6,"level tutorial");
 press(Ok);click(646,152);verify(g.layer==Layer::Guide&&g.page==6,"level help icon");press(Back);
 press(Tri);verify(g.layer==Layer::Guide&&g.page==6,"level help key");press(Ok);
 click(480,372);verify(g.screen==Screen::Explore&&g.profile.level==3&&g.profile.xp==2&&g.run.candles==1,"level summary pays once");
 reset();g.run.hard=1;g.profile.seenHelp=15;g.profile.xp=29;g.beginDuel();g.d.result=Victory;g.d.xp=8;
 g.finishDuel();g.afterDuel();g.cue(int(g.lines.size())-1);wait(.8f);
 verify(g.experience(g.cueTime).xp==31&&g.experience(g.cueTime).need==33&&g.profile.xp==4,"Hard threshold");
 click(812,441);verify(g.showingLevel()&&g.experience(g.cueTime).xp==4&&g.layer==Layer::None,"skip finishes only the count");
 wait(.3f);click(812,441);verify(g.showingLevel(),"skip button disappears");
 int coins=g.profile.coins;g.title();press(Ok);verify(g.screen==Screen::Explore&&g.profile.level==2&&g.profile.xp==4&&g.profile.coins==coins,"save during level replay");
 reset();g.profile.level=19;g.profile.xp=119;g.profile.seenHelp=15;g.beginDuel();g.d.result=Victory;g.d.xp=68;
 g.finishDuel();g.afterDuel();g.cue(int(g.lines.size())-1);wait(1.28f);
 auto full=g.experience(g.cueTime);verify(full.level==20&&full.xp==0&&!full.need&&g.experienceEnd()<=1.01f,"max XP clamps replay");
 press(Ok);verify(g.screen==Screen::Explore&&g.profile.level==20,"max level exits");
 reset();g.profile.seenHelp=15;g.beginDuel();g.d.result=Victory;g.d.xp=67;
 g.finishDuel();g.afterDuel();g.cue(int(g.lines.size())-1);wait(.24f);press(Start);
 verify(g.showingLevel()&&g.layer==Layer::None&&g.saved.current.checkpoint==InBar&&g.experience(g.cueTime).level==3,"early skip has no story skip dialog");
 wait(.25f);press(Ok);verify(g.screen==Screen::Explore&&g.profile.level==3&&g.profile.xp==4,"manual level acceptance");
 reset();g.profile.level=3;g.profile.xp=36;g.run.soul[Charity]=1;g.run.soul[Dareka]=1;
 g.beginDuel();g.d.count=0;g.d.player=14;g.d.add(Cool);
 verify(g.d.cap==22&&g.d.useCard(g.profile,g.run,g.rng,0,0)&&g.d.cap==20&&g.d.player==6,"level 2 ice pick takes two");
 g.d.femme=g.d.fcap;g.d.result=Victory;g.d.xp=1;g.finishDuel();
 verify(g.run.coolLoss==2&&g.saved.current.run.coolLoss==2&&g.profile.level==4&&g.d.iceCost==0,"cap loss saved at settlement");
 g.title();press(Ok);verify(g.screen==Screen::Result&&g.d.cap==20&&g.run.coolLoss==2,"reload keeps board and cap loss");
 g.afterDuel();skip();
 verify(g.run.gainSoul(Hope,g.profile)&&g.run.capBonus()==10&&g.run.maxDrunk(g.profile)==26,"permanent souls do not erase cost");
 g.beginDuel();verify(g.d.cap==26&&g.run.coolLoss==2,"next duel starts at reduced cap");
 g.title();press(Ok);verify(g.d.cap==26&&g.run.coolLoss==2,"repeat resume does not double cost");
 g.newGame(true,false);verify(g.run.coolLoss==0&&g.run.maxDrunk(g.profile)==15&&g.saved.slot(false).run.coolLoss==2,"separate campaign cap");
 g.newGame(false,false);verify(!g.run.coolLoss&&g.run.maxDrunk(g.profile)==18,"fresh story clears ice pick cost");
 reset();g.opts.animation=0;g.run.soul[Greed]=4;
 int offers[]={Greed,Blessed,Rejection,Drunkard,Justice,Hope};
 for(int i=0;i<6;i++)g.visit.offers[i]=offers[i];
 for(int i:{4,2,5,0,3,1})g.collect(offers[i],i);
 g.collect(Ice,-1);int drinks[7]{};
 verify(g.run.recentSouls(drinks)==7&&drinks[0]==Justice&&drinks[1]==Rejection&&drinks[3]==Greed&&drinks[6]==Ice,"menu retains collection order");
 auto old=g.visit;old.used=0x65;
 verify(old.acquiredSlots(drinks)==4&&drinks[0]==0&&drinks[1]==2&&drinks[2]==5&&drinks[3]==6,"legacy offer mask fallback");
 int wallet=g.profile.coins,used=g.visit.used;g.title();press(Ok);
 verify(g.run.recentSouls(drinks)==7&&drinks[5]==Blessed&&g.visit.used==used,"restore menu order");
 g.pause();click(162,406);verify(g.layer==Layer::Pause&&g.pauseSoul==0,"touch soul");scene();
 press(Left);verify(g.pauseSoul==6,"wrap left");scene();press(Right);
 for(int i=0;i<7;i++){verify(g.pauseSoul==i,"all soul entries");scene();press(Right);}
 click(308,412);verify(g.pauseSoul==3,"tap across cards");scene();
 press(Back);verify(g.pauseSoul==-1&&g.layer==Layer::Pause,"return from soul to pause");
 press(Start);verify(g.layer==Layer::None&&g.profile.coins==wallet&&used==g.visit.used,"soul review is read only");
 g.run.prepareVisit(g.rng,g.profile,false,false);
 verify(g.run.recentSouls(drinks)==0&&g.run.capBonus()>0,"new visit clears list not upgrades");
 g.opts.animation=1;reset();g.play(Story::Meet);g.cue(1);
 int position=g.current;
 press(Tri);verify(g.layer==Layer::Backlog,"backlog");scene();
 press(Up);press(Ok);wait(.2f);press(Back);
 verify(g.layer==Layer::None&&g.current==position&&g.screen==Screen::Script,"review keeps cue");
 press(Square);verify(g.layer==Layer::Pause,"pause dialogue");press(Back);
 verify(g.layer==Layer::None&&g.current==position,"resume dialogue");
 reset();g.run.prepareVisit(g.rng,g.profile,false,false);g.openBar();
 press(Square);press(Ok);click(593,304);
 verify(g.layer==Layer::Guide&&g.page==5&&g.screen==Screen::Bar,"bar help");scene();press(Back);
 press(Down);press(Down);press(Ok);
 verify(g.story==Story::DrinkTogether&&g.screen==Screen::Script,"drink together");
 verify(g.lines[g.current].view=="first"&&!g.run.barDrinks,"toast glass before bonus");
 scene();answer(0);auto seed=g.rng.value;
 wait(.45f);verify(!g.history.empty()&&g.history.back().find("BATTLE_CHEERS_PHASE000_")==0,"bar cheers voice");
 wait(2.f);verify(g.lines[g.current].view=="T_FAM_DRINK_A_TYPEA_02","bar drink animation");
 verify(g.lines[g.current].duration>=g.length(g.lines[g.current].view),"no drink tail cut");
 wait(2.4f);verify(g.history.back().find("BATTLE_D-HIGH_PHASE000_")==0,"bar response voice");
 wait(1.95f);verify(g.lines[g.current].view=="toast-board","preview both gauges");scene();
 verify(g.rng.value==seed,"gauge preview leaves bottles random state alone");
 skip();verify(g.visit.drank==1&&g.run.barDrinks==1,"bar bonus");
 press(Square);press(Ok);press(Ok);verify(g.screen==Screen::Battle&&g.d.player==1&&g.d.femme==1,"bar bonus applied");
}
}

