#pragma once
#include "game.hpp"
#include "resident.hpp"
#include "flipbooks.inc"
#include "search_props.inc"
namespace pg {
static int checkConsecutiveToasts(Game&g){
 using P=Phase;
 int failed=0;
 for(int hz:{60,30}){
  FramePacer pace;
  g.live=Record{};g.opts=Options{};g.opts.fpsLimit=hz;g.rng.value=5831u;g.decor.value=412765u;
  g.layer=Layer::None;g.run=Run{};g.run.firstWin=1;g.run.wins=1;g.run.tier=2;g.run.look=1;
  g.opts.effects=2;g.opts.animation=1;g.profile.seenHelp=15;g.introBattle=0;g.beginDuel();
  auto& d=g.d;d.start(g.profile,g.run,g.rng);
  d.player=8;d.femme=43;d.cap=21;d.fcap=63;g.visualP=8;g.visualF=43;
  d.count=0;d.chosen=0;d.needed=1;d.drinks=0;
  g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;g.glass=0;
  g.setPhase(P::Glass);
  for(int lap=0;lap<2;lap++){
   d.count=0;d.rules[0]=lap?Twice:NoRule;d.rules[1]=NoRule;
   for(auto& c:d.cups)c={1,d.multi(),0,0,1};
   if(g.phase!=P::Glass||d.needed!=1||d.chosen){log("Return to choice failed at %d/%d (%d %d %d)",hz,lap,int(g.phase),d.needed,d.chosen);return 1;}
   g.glass=0;
   int selected=0,firsts=0,n=0,elapsedUs=0,stall=0,mainCalls=-1,readyCalls=0,decodeCalls=0;
   u32 image=0;
   for(int f=0;f<22*hz&&g.phase!=P::DrawCards;f++){
    u64 t=micros();Input pad;
    if(g.phase==P::Glass&&g.pt>.42f){
     log("CHOICE hz=%d lap=%d overlay=%08x index=%d prior=%08x round=%d",hz,lap,g.p.overlay.clip,g.p.overlay.index,g.p.overlay.previous,g.battleRound);
     pad.pressed=pad.held=Ok;selected++;}
    g.step(pad,1.f/hz);
    auto& m=g.p.overlay;
    const int old=m.syncs,hit=m.hits,cached=m.prepared;
    u64 begin=micros();g.render();gpu::present();
    int spent=int(micros()-begin);
    if(g.phase==P::Cheers){
     n++;stall=max(stall,spent);decodeCalls+=m.syncs-old;
     if(!firsts){
      ++firsts;
      if(m.clip!=tag("T_FAM_CHEERS_A_TYPEB")||m.index!=0){log("Unexpected cheers %08x at %d",m.clip,m.index);++failed;}
      mainCalls=m.syncs-old;readyCalls=m.hits-hit+m.prepared-cached;elapsedUs=spent;
      auto px=m.uploadSource();
      log("START hz=%d lap=%d hits=%d cached=%d",hz,lap,m.hits-hit,m.prepared-cached);
      if(!px.p||!px.size())++failed;
      if(px.p){
       image=2166136261u;
       for(size_t i=0;i<px.size();i++)image=(image^px.p[i])*16777619u;
      }
     }
    }
    pace.finish(t,hz);
   }
   log("CHEER_REPEAT hz=%d lap=%d selected=%d frames=%d player=%d femme=%d main=%d ready=%d allSync=%d firstUs=%d maxUs=%d rgb=%08x",
       hz,lap,selected,n,d.player,d.femme,mainCalls,readyCalls,decodeCalls,elapsedUs,stall,image);
   if(firsts!=1||!image||mainCalls!=0||readyCalls!=1||g.phase!=P::DrawCards||
      d.player!=(lap?11:9)||d.femme!=(lap?46:44)||selected!=1||n<hz*2)++failed;
   log("DEALT hz=%d lap=%d overlay=%08x index=%d cards=%d",hz,lap,g.p.overlay.clip,g.p.overlay.index,d.count);
   if(!lap){
    // No menu jump or reset between the two selections. Decline the card.
    for(int f=0;f<hz*18&&g.phase!=P::Glass;f++){
     u64 t=micros();Input pad;
     if(g.phase==P::Bottle&&g.pt>.64f)pad.pressed=pad.held=Ok;
     if(g.phase==P::Hand)pad.pressed=pad.held=Square;
     g.step(pad,1.f/hz);g.render();gpu::present();pace.finish(t,hz);
    }
   }
  }
 }
 log("Consecutive toast checks failed=%d",failed);
 return failed;
}
// Exercise cold textures in actual Vita draws. Only count the named assets,
// so that a cold HUD frame does not masquerade as an animation miss.
static int checkPrefetch(Game& g){
 if(!verifySmallArt())return 47;
 using namespace flips;
 if(!g.p.world.load()||!g.p.art.worker)return 2;
 auto& art=g.p.art;
 log("Prefetch test ready");
 g.layer=Layer::None;g.opts.animation=1;g.opts.effects=1;g.opts.autoText=0;
 g.profile.seenHelp=7;g.run=Run{};
 int failures=0;
 FramePacer throttle;
 // No foreground sound I/O at the change from the welcoming line to
 // the first comic, or when either answer to the last question is chosen.
 // Use the ordinary menu/cue entry points, not calls to prepare() here.
 if(!g.sound.readerReady)return 125;
 auto cueStarts=[&](const char* kind,u32 since,u32 expected){
  unsigned hits=g.sound.hits-since;
  log("Opening audio %s ready=%u/%u",kind,hits,expected);
  if(hits!=expected)++failures;
 };
 u32 beforeTitle=g.sound.hits;
 g.title();cueStarts("title",beforeTitle,1);
 auto settle=[&](int count){
  for(int k=0;k<count;k++){
   u64 now=micros();g.step({},1.f/60);g.render();gpu::present();throttle.finish(now,60);
  }
 };
 settle(45);
 g.setScreen(Screen::Opening,0);g.started=false;g.suggestSkip=false;
 u32 beforeDoor=g.sound.hits;g.step({},1.f/60);
 cueStarts("door",beforeDoor,2);
 u32 beforeComic=g.sound.hits;
 int ticks=0;
 while(g.screen==Screen::Opening&&ticks<390){
  u64 now=micros();g.step({},1.f/60);g.render();gpu::present();throttle.finish(now,60);
  ++ticks;
 }
 cueStarts("comic",beforeComic,1);
 log("Opening audio transition frame=%d story=%d cue=%d",ticks,int(g.story),g.current);
 if(g.screen!=Screen::Script||g.story!=Story::Intro||g.sayingKey!="EVE_000_000"||
    ticks<323||ticks>325||g.current)++failures;
 for(bool accept:{true,false}){
  g.play(Story::Meet);g.cue(int(g.lines.size())-1);
  if(g.lines[g.current].answers.size()!=2)return 126;
  settle(35);
  u32 beforeAnswer=g.sound.hits;
  g.play(accept?Story::Accept:Story::Refuse);
  cueStarts(accept?"accept":"refuse",beforeAnswer,1);
  if(g.sayingKey!=(accept?"EVE_000_120":"EVE_000_130"))++failures;
 }
 if(failures){log("Opening audio errors=%d",failures);return 124;}
 // The greeting runs on overlay. The following six-cel idle uses
 // the global clock and can enter near the end of its second loop.
 // No render-thread read is needed when dialogue advances there.
 for(int hz:{60,30}){
  g.opts.fpsLimit=hz;g.time=hz==60?0.f:.74f;g.play(Story::Meet);
  int ticks=hz==60?108:45;
  for(int i=0;i<ticks;++i){
   const u64 start=micros();
   g.time+=1.f/hz;g.viewTime=g.cueTime=float(i)/hz;++g.frame;
   g.render();gpu::present();throttle.finish(start,hz);
  }
  auto& next=g.p.actor;
  int before=next.syncs,hits=next.hits;
  g.cue(1);g.render();gpu::present();
  int want=int(g.time*24.f)%48;
  log("Greeting hz=%d expected=%d actual=%d prefetched=%d immediate=%d",hz,want,next.index,next.hits-hits,next.syncs-before);
  if(next.clip!=tag("T_FAM_STANDBY_A_TYPEA_03")||next.index!=want||next.syncs!=before)return 127;
 }
 for(int hz:{60,30}){
  // Make both rates start from cold textures. End all draws before
  // releasing any samples, and leave the worker's file handle alone.
  if(hz==30){
   log("Cache cold reset after first run");
   gpu::wait();
   art.releaseImages();art.warm(false);
  }
  log("Cache warmup %d",hz);
  art.warm(true);
  log("Cache baseline %d, %u images",hz,unsigned(art.images.size()));
  g.opts.fpsLimit=hz;g.run=Run{};
  auto play=[&](const char* view,int count){
   int index=0;
   while(index<int(g.lines.size())&&g.lines[index].view!=view)++index;
   if(index==int(g.lines.size())){log("Missing cue %s",view);++failures;return;}
   log("Cache replay %s frames=%d",view,count);
   if(index!=g.current)g.cue(index);
   for(int f=0;f<count;f++){
    u64 t=micros();
    g.viewTime=g.cueTime=float(f)/hz;g.time+=1.f/hz;++g.frame;
    g.render();gpu::present();throttle.finish(t,hz);
   }
  };
  auto check=[&](const char* view,const vector<u32>& ids){
   int reads=0,seen=0;
   for(u32 id:ids){
    if(std::find(art.shown.begin(),art.shown.end(),id)!=art.shown.end())++seen;
    reads+=int(std::count(art.blocking.begin(),art.blocking.end(),id));
   }
   log("Cache %s hz=%d seen=%d/%d synchronous=%d total=%u prepared=%u",view,hz,seen,int(ids.size()),reads,unsigned(art.blocking.size()),art.prepared);
   if(reads||seen!=int(ids.size()))++failures;
   art.shown.clear();art.blocking.clear();
  };
  // Start with a cold counter. Check the real draw path including
  // candle changes and the first scoreboard, before later tests can
  // incidentally warm them. Main-thread storage waits here show up
  // even when a black fade hides the first few draws.
  g.profile.seenHelp=7;g.opts.effects=2;g.run.look=1;
  g.setScreen(Screen::Opening);g.beginDuel();
  art.shown.clear();art.blocking.clear();
  for(int f=0;f<hz;++f){
   const u64 start=micros();
   g.time+=1.f/hz;++g.frame;g.stageTime=g.t=g.pt=float(f+1)/hz;
   g.transition=max(0.f,g.transition-1.f/hz);
   g.render();gpu::present();throttle.finish(start,hz);
  }
  vector<u32> counter={tag("barDivide"),tag("barLine"),tag("ruleicon")};
  for(const char* name:FIRE_A_TYPEA_LOOP_cells)
   if(counter.back()!=tag(name))counter.push_back(tag(name));
  check("first counter",counter);
  g.opts.effects=1;g.run=Run{};
  g.play(Story::Intro);
  play("entry-light",int(entry::lead*hz));play("wave",hz*5/2);
  vector<u32> wave;
  for(int n=0;n<28;n++)wave.push_back(tag(fmt("wave%d",n)));
  check("wave",wave);
  auto residentWave=[&](const char* path){
   int ready=0;
   for(u32 key:wave)
    if(std::find(art.waveWarm.begin(),art.waveWarm.end(),key)!=art.waveWarm.end())++ready;
   log("Entrance from memory %s hz=%d ready=%d/28",path,hz,ready);
   if(ready!=28)++failures;
   art.waveWarm.clear();
  };
  residentWave("direct");
  g.play(Story::FirstWin);
  play("pair:event0",hz);play("pair:event1",hz);play("pair:event2",hz*3/2);
  vector<u32> pair;
  for(const Sheet* part:{&FAM_PUKE_A_02_BACK_Event_010_02,&FAM_PUKE_A_02_FRONT_Event_010_02}){
   for(int i=0;i<part->size;i++){
    u32 id=tag(part->cells[i]);
    if(std::find(pair.begin(),pair.end(),id)==pair.end())pair.push_back(id);
   }
  }
  check("story",pair);
  g.soulId=Dareka;g.acquiredRank=2;g.run.soul[Dareka]=2;
  g.topic=g.run.soulKey(Dareka,2);g.play(Story::AcquireSoul);
  play("soul-drink",hz);play("soul-rank",hz/2);
  check("card",{tag("card1_3"),tag("card2_3"),tag("card3_3"),tag("cardback")});
  // Use the ordinary exploration highlight and interaction, not a direct
  // request to the cache. Reading the first cel synchronously used to
  // duplicate the worker request right when the menu opened.
  g.run=Run{};g.run.firstWin=1;g.introBattle=0;
  g.visit=Visit{};g.visit.offers[0]=Miser;
  g.openBar(true);int slot=-1;
  for(int n=0;n<int(g.points.size());n++)
   if(g.points[n].kind==Place::FirstSoul&&g.points[n].slot==0){slot=n;break;}
  if(slot<0)return 9;
  g.moveTo(slot);
  for(int tick=0;tick<hz*2;++tick){
   u64 now=micros();if(tick==hz/2)g.interact(slot);
   g.t+=1.f/hz;g.time+=1.f/hz;++g.frame;
   g.render();gpu::present();throttle.finish(now,hz);
  }
  vector<u32> ghostKeys;
  const auto& track=flips::ghost[soulDetail(Miser).sprite];
  for(int n=0;n<track.size;n++){
   u32 id=tag(track.cells[n]);
   if(std::find(ghostKeys.begin(),ghostKeys.end(),id)==ghostKeys.end())ghostKeys.push_back(id);
  }
  if(g.screen!=Screen::Soul)++failures;
  check("spirit",ghostKeys);
  // A new level can change a card face between judgement and the
  // next hand. Use the actual glass-to-card reveal for both copies.
  g.layer=Layer::None;g.run=Run{};g.run.firstWin=1;g.introBattle=0;
  g.run.soul[Dareka]=3;g.beginDuel();
  g.d.player=99;g.d.count=2;g.d.firstCard=0;g.d.drawn=2;g.d.rules[0]=g.d.rules[1]=0;
  g.d.cards[0]=Card{1,1};g.d.cards[1]=Card{2,1};
  g.setPhase(Phase::DrawCards,g.dealDuration());
  for(int tick=0;tick<hz;++tick){
   u64 now=micros();g.pt=float(tick)/hz;g.time+=1.f/hz;++g.frame;
   g.render();gpu::present();throttle.finish(now,hz);
  }
  check("deal",{tag("card1_4"),tag("card2_4")});
  // A new room light changes the cache keys of both the toast and
  // the bar standee. Exercise the transition with live music and speech.
  g.run=Run{};g.run.firstWin=1;g.run.tier=1;g.run.wins=1;
  g.run.look=hz==60?1:2;g.opts.effects=2;g.device.quality=Quality::Fast;
  g.introBattle=0;g.beginDuel();g.transition=g.tipTime=g.saveInd=g.speakTime=0;
  g.layer=Layer::None;g.d.player=g.d.femme=0;g.d.chosen=1;g.d.over=false;
  g.d.cups[0]={2,5,0,1,1};g.d.cups[1]={1,1,0,0,1};g.d.cups[2]={2,5,0,2,1};
  auto draw=[&](int count){
   for(int f=0;f<count;f++){
    u64 t=micros();g.pt=g.t=float(f)/hz;g.time+=1.f/hz;++g.frame;
    g.render();gpu::present();throttle.finish(t,hz);
   }
  };
  g.setPhase(Phase::Reveal,2.75f);draw(2*hz);
  art.shown.clear();art.blocking.clear();
  g.setPhase(Phase::Cheers,1.8f);draw(hz);
  vector<u32> toast;
  for(int n:{1,4,7,10,12,14,17})toast.push_back(tag(fmt("T_FAM_CHEERS_A_TYPEA_%04d",n)));
  check("toast",toast);
  g.outcome=Victory;g.enterSettlement();
  auto forecast=g.decor;
  string line=g.words.randomLine("BAR_F_START000_PHASE000_",forecast);
  draw(hz);
  u32 before=g.sound.hits;
  bool nextSong=g.sound.song!=tag("bgm130");
  g.afterDuel();
  unsigned prepared=g.sound.hits-before;
  bool prediction=g.screen==Screen::Script&&g.story==Story::Win&&!line.empty()&&g.sayingKey==line&&g.decor.value==forecast.value;
  log("Victory audio hz=%d ready=%u/%u same line and random state=%d",hz,prepared,1u+nextSong,int(prediction));
  if(!prediction||prepared!=1u+nextSong)++failures;
  play("level",hz);
  // The direct 960x544 renderer always samples stand1. Exercise the
  // actual exploration renderer at three distances, including the first
  // frame after leaving the level screen. No half/far substitutes.
  g.openBar(true);g.transition=0;
  for(int y:{45,178,-82}){
   g.visit.y=float(y);g.locate();
   art.shown.clear();art.blocking.clear();
   draw(1);
   if(art.grade!=g.run.look)++failures;
   for(auto old:{tag("standHalf"),tag("standFar")})
    if(std::find(art.shown.begin(),art.shown.end(),old)!=art.shown.end())++failures;
   check("bar return",{tag("stand1")});
  }
  // Run a first and a later toast in the initial room. Inspect the
  // grades that were actually uploaded, not the predicted setting.
  g.run=Run{};g.run.firstWin=1;g.introBattle=0;g.beginDuel();
  g.transition=g.tipTime=g.saveInd=g.speakTime=0;g.layer=Layer::None;
  for(int turn:{1,2}){
   g.d.turn=turn;g.d.player=5*(turn-1);g.d.femme=g.d.drinks=turn-1;
   g.d.chosen=1;g.d.over=false;g.late=false;
   g.d.cups[0]={2,5,0,1,1};g.d.cups[1]={1,1,0,0,1};g.d.cups[2]={2,1,0,2,1};
   g.setPhase(Phase::Reveal,2.75f);draw(2*hz);
   art.shown.clear();art.blocking.clear();
   g.setPhase(Phase::Cheers,1.8f);draw(hz*3/2);
   check(turn==1?"first toast":"return toast",toast);
   const int cheers=g.p.overlay.loadedGrade;
   g.setPhase(Phase::Drink,4.53f);draw(hz/2);
   const int drink=g.p.actor.loadedGrade,expected=turn==1?4:6;
   log("Toast light hz=%d turn=%d cheers=%d drink=%d expected=%d",hz,turn,cheers,drink,expected);
   if(cheers!=expected||drink!=expected)++failures;
   if(turn==2){
    // Exercise the real two-stream switch. The short score loop plays
    // multiple times after a drink. The secondary worker already owns
    // the opening requests when the first cel becomes visible.
    constexpr u32 score=tag("T_FAM_RESULT_A_TYPEA_02");
    auto& a=g.p.actor;auto& b=g.p.overlay;
    g.late=true;g.d.kiss=false;g.nextResult="T_FAM_RESULT_A_TYPEA_02";
    g.pt=3.1f;g.render();gpu::present();
    if(b.clip!=score||b.index!=-1||!b.decoder)return 135;
    const auto reads=[&](){return a.hits+b.hits+a.syncs+b.syncs+a.prepared+b.prepared;};
    // A previous round can leave some of the score loop resident.
    int resident=0;
    for(const auto& pose:a.poses)
     if(pose.position&&pose.clip==score&&pose.light==6&&pose.image().handle)++resident;
    const int initial=reads(),cold=a.syncs+b.syncs;
    g.setPhase(Phase::Judge,3.8f);draw(2*hz);
    const int n=reads()-initial,immediate=a.syncs+b.syncs-cold;
    log("Score loop hz=%d requests=%d resident=%d immediate=%d grade=%d actor=%d guest=%d",hz,n,resident,immediate,
        a.clip==score?a.loadedGrade:b.loadedGrade,a.clip==score,b.clip==score);
    if(a.clip!=score||a.loadedGrade!=6||b.clip==score||n+resident<6||n>6||immediate)++failures;
    // The first 55 ms of the deal still show the last score cel, in
    // table lighting. The raw pixels may have left the CPU buffer.
    g.beforeP=g.d.player;g.beforeF=g.d.femme;g.d.result=Continue;
    for(int tick=hz/2;tick>0;--tick){
     u64 start=micros();g.pt=g.phaseLen-float(tick)/hz;g.time+=1.f/hz;++g.frame;
     g.render();gpu::present();throttle.finish(start,hz);
    }
    const int held=a.index,ready=a.hits,prior=a.syncs;
    g.d.drawn=1;g.d.firstCard=0;g.setPhase(Phase::DrawCards,2.63f);draw(hz/15);
    log("Score exit hz=%d held=%d shown=%d prepared=%d immediate=%d grade=%d",hz,held,a.index,
        a.hits-ready,a.syncs-prior,a.loadedGrade);
    if(!g.keepResult()||a.clip!=score||held!=a.index||a.loadedGrade!=4||a.hits-ready!=1||a.syncs!=prior)++failures;
    g.d.drawn=0;
   }
   if(turn==2){
    g.setPhase(Phase::Bottle);g.d.femme=0;g.actorFace=1;g.pt=5.8f;
    g.late=false;
    auto& a=g.p.actor;
    const auto fresh=a.syncs,hit=a.hits+a.prepared;
    int seen=0;
    for(int tick=0;float(tick)/hz<.24f;++tick){
     u64 start=micros();g.stageTime=5.75f+float(tick)/hz;g.time+=1.f/hz;++g.frame;
     g.render();gpu::present();throttle.finish(start,hz);
     if(a.clip!=tag("T_FAM_STANDBY_A_TYPEA_MABATAKI")||a.index<42||a.index>47)++failures;
     else seen|=1<<((a.index-42)/2);
    }
    log("Eye movement hz=%d poses=%d ready=%d immediate=%d",hz,seen,a.hits+a.prepared-hit,a.syncs-fresh);
    if(seen!=7||a.hits+a.prepared-hit!=3||a.syncs!=fresh)++failures;
   }
  }
  g.opts.effects=1;
  // A second pass starts before the spotlight. A busy card can stall
  // a complete 8-cel lookahead. Check the real cabinet-door panels, not
  // just the direct jump to entry-light exercised above.
  gpu::wait();art.releaseImages();art.warm(false);art.warm(true);
  art.shown.clear();art.blocking.clear();
  g.play(Story::Intro);
  play("T_EVENT_000_040",hz*18/10);
  play("T_EVENT_000_050",hz/2);
  int ready=0,early=0;
  for(int n=0;n<16;++n){
   auto it=art.images.find(wave[n]);
   if(it!=art.images.end()&&it->second.t.handle)++ready;
   if(std::find(art.shown.begin(),art.shown.end(),wave[n])!=art.shown.end())++early;
  }
  log("Entrance before spotlight hz=%d ready=%d/16 drawn=%d",hz,ready,early);
  if(ready!=16||early)++failures;
  play("entry-light",int(entry::lead*hz));play("wave",hz*5/2);
  check("wave from door",wave);
  residentWave("door");
  // Target and confirm in the same frame. The hand film is the only
  // lead time before the coin and the original reaction line.
  g.layer=Layer::None;g.run=Run{};g.run.firstWin=1;g.introBattle=0;
  g.profile.seenHelp=7;g.profile.coins=250;g.opts.effects=1;g.opts.animation=1;
  g.beginDuel();g.transition=g.tipTime=g.saveInd=g.speakTime=0;
  g.d.count=0;g.d.cap=50;g.d.player=15;g.d.rules[0]=g.d.rules[1]=0;
  g.d.add(Flip);g.d.add(Check);
  art.shown.clear();art.blocking.clear();
  g.setPhase(Phase::Hand);g.selectTrick(0);
  if(g.phase!=Phase::Target)return 130;
  auto initial=g.decor;
  auto predicted=initial;
  auto expected=g.words.randomLine("BATTLE_TRICK_HEAVENHELL_",predicted);
  g.activate(0,1);
  if(g.phase!=Phase::Skill||g.used!=Flip||g.decor.value!=initial.value)return 131;
  draw(int(g.phaseLen*hz));
  if(g.decor.value!=initial.value)return 132;
  const u32 firstHit=g.sound.hits;
  g.pt=g.phaseLen;g.nextPhase();
  const bool sameVoice=g.phase==Phase::FlipCoin&&!expected.empty()&&
    g.sayingKey==expected&&g.decor.value==predicted.value;
  const auto preparedVoice=g.sound.hits-firstHit;
  log("Coin reaction hz=%d ready=%u/1 same line and random state=%d",hz,preparedVoice,int(sameVoice));
  if(!sameVoice||preparedVoice!=1)++failures;
  vector<u32> coinKeys={tag("coinFace"),tag("coinTail")};
  for(auto name:COINFLIP_A_1212_cells){
   const u32 id=tag(name);
   if(std::find(coinKeys.begin(),coinKeys.end(),id)==coinKeys.end())coinKeys.push_back(id);
  }
  g.usedLv=1;
  for(int n=0;n<18;++n){g.coinTime=(float(n)+.05f)/60.f;draw(1);}
  g.setPhase(Phase::CoinResult,1.92f);
  for(bool tail:{false,true}){g.devilCoin=tail;draw(4);}
  check("coin",coinKeys);
 }
 failures+=checkConsecutiveToasts(g);
 // If a draw overtakes the worker after a texture eviction, the
 // foreground fallback must use the exact same compressed source.
 gpu::wait();art.releaseImages();art.grade=0;
 FileReader original;art.bank.file.swap(original);
 unsigned available=0;
 for(unsigned i=0;i<28;++i){
  auto* frame=art.get(tag(fmt("wave%u",i)));
  if(frame&&frame->handle&&frame->w==208&&frame->h==208)++available;
 }
 art.bank.file.swap(original);
 log("Entrance fallback with foreground file detached: %u/28",available);
 if(available!=28)++failures;
 log("PREFETCH errors=%d",failures);
 return failures?26:0;
}
}
