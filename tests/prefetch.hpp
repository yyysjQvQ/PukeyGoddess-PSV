#pragma once
#include "game.hpp"
#include "flipbooks.inc"
#include "search_props.inc"
namespace pg {
// Exercise cold textures in actual Vita draws. Only count the named assets,
// so that a cold HUD frame does not masquerade as an animation miss.
static int checkPrefetch(Game& g){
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
   for(auto&kv:art.images)gpu::destroy(kv.second.t);
   art.images.clear();art.bytes=0;art.warm(false);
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
 }
 log("PREFETCH errors=%d",failures);
 return failures?26:0;
}
}

