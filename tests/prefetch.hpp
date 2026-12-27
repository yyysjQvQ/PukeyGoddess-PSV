#pragma once
#include "game.hpp"
#include "resident.hpp"
#include "flipbooks.inc"
#include "search_props.inc"
namespace pg {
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
  g.play(Story::Intro);
  play("entry-light",int(entry::lead*hz));play("wave",hz*5/2);
  vector<u32> wave;
  for(int n=0;n<28;n++)wave.push_back(tag(fmt("wave%d",n)));
  check("wave",wave);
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
  int saved=art.grade;art.grade=g.run.look;
  art.shown.clear();art.blocking.clear();
  vector<u32> body;
  for(const char*k:{"standHalf","stand1","standFar"}){
   u32 id=tag(k);body.push_back(id);art.get(id);
  }
  check("bar return",body);art.grade=saved;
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
  }
  g.opts.effects=1;
 }
 log("PREFETCH errors=%d",failures);
 return failures?26:0;
}
}
