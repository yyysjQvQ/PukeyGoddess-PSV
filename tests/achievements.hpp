#pragma once
#include <filesystem>
namespace pg{
static int achievementTest(Game& g){
 namespace fs=std::filesystem;
 const string root=fmt("build/testsave/awards-%llu",(unsigned long long)micros());
 if(!fs::create_directories(root))return 80;
 int failed=0;
 auto check=[&](bool ok,const char*what){
  log("Achievements %s %s",ok?"PASS":"FAIL",what);failed+=!ok;
 };
 auto key=[&](u32 button,int x=-1,int y=-1){
  Input i;i.pressed=i.held=button;i.tx=x;i.ty=y;g.step(i,.05f);
 };
 auto shot=[&](const char* name){
  g.render();gpu::capture(fmt("build/screens/awards-%s.ppm",name).c_str());gpu::present();
 };
 g.disk.enabled=true;g.disk.directory=root+"/";
 g.title();g.t=g.titleTime=2;
 shot("title");key(Select);shot("empty");
 check(g.layer==Layer::Book&&g.tab==3&&g.page==0,"direct entry on title screen");
 if(g.layer==Layer::Book){
  key(Left);check(g.page==34,"previous medal wraps");
  key(Down);check(g.page==6,"next row wraps");
  key(Up);key(Right);check(g.page==0,"both axes reversible");
  key(0,480,264);check(g.page==17,"touch selects centre medal");
  key(R);check(g.tab==4&&g.page==0,"shoulder to ending gallery");
  key(L);key(Back);
 }
 key(0,800,400);
 check(g.layer==Layer::Book&&g.tab==3,"touch entry on title screen");
 if(g.layer==Layer::Book)key(Back);
 g.setScreen(Screen::Title,0);g.profile.coins=12;g.run.round=6;
 g.checkpoint(BeforeDuel);
 check(g.disk.close(),"initial save");
 const auto seq=g.saved.writes;
 const auto random=g.saved.current.rng.value;
 g.profile.pay(12);g.profile.award(3);g.rng.get();g.run.round=8;key(0);
 Save snapshot;Storage another;another.enabled=true;another.directory=g.disk.directory;
 check(g.disk.close()&&another.read(snapshot)&&snapshot.current.profile.trophy(35)&&snapshot.current.profile.trophy(3)&&
       snapshot.other.profile.trophy(35)&&snapshot.other.profile.trophy(3),"two awards reach both campaigns before the next checkpoint");
 check(snapshot.writes==seq+1&&snapshot.current.profile.coins==12&&snapshot.current.run.round==6&&
       snapshot.current.rng.value==random&&snapshot.current.checkpoint==BeforeDuel,
       "one asynchronous write, no wallet, RNG or round change on resume");
 check(g.awards.active()==3&&g.awards.end==2,"ordered notification queue");
 for(int n=0;n<40;++n){g.profile.award(3);key(0);}
 shot("unlock");g.overlay(Layer::Book);g.tab=3;g.page=2;
 shot("partial");
 auto before=g.awards.elapsed;
 for(int n=0;n<62;++n)key(0);
 check(g.awards.active()==3&&before==g.awards.elapsed,"no hidden consumption on a menu");
 key(Back);
 for(int n=0;n<18;++n)key(0);
 check(g.awards.active()==35,"back-to-back notification reaches the next award");
 for(int n=0;n<62;++n)key(0);
 check(!g.awards.active(),"feed drains without blocking gameplay");
 check(!g.disk.pending()&&g.saved.writes==seq+1,"duplicate events do not rewrite flash");
 g.confirm(Prompt::Reset);g.acceptPrompt();key(0);
 check(!g.profile.trophy(35)&&!g.profile.trophy(3)&&!g.saved.hasRun(false),"reset clears local awards");
 check(!g.awards.active()&&!g.awards.end,"reset also clears pending presentation");
 g.disk.close();g.disk.enabled=false;
 {
  // The automatic challenge player normally avoids the Envy bottle.
  // Generate it through the real deck, discover which cup it went to,
  // drink it and observe the post-judgement persistence path.
  g.run.soul[Envy]=1;g.checkpoint(BeforeDuel);
  bool found=false;Random dice;Duel d;
  d.start(g.profile,g.run,dice);
  for(int n=0;n<200&&!found;++n){
   d.roll(g.profile,g.run,dice);d.shuffle(g.profile,dice);
   for(int k=0;k<3;++k)if(d.cups[k].kind==10){
    check(!g.profile.trophy(18)&&d.choose(k,dice),"Envy cup selection does not grant early");
    d.judge(g.profile,g.run,dice);key(0);found=true;break;
   }
  }
  check(found&&g.profile.trophy(18)&&g.saved.current.profile.trophy(18)&&g.saved.other.profile.trophy(18)&&
        g.get("TROPHY_18_NAME")==g.drinkName(10),"Leviathan Aquavit unlocks through real roll, shuffle, selection and judgement");
 }
 // Check the event that actually earns each easily confused award.
 // No disk or clock shortcuts. Use the same rule and story transitions.
 {
  Run r;Random dice;Profile p;Duel d;
  d.start(p,r,dice);d.needed=2;d.cups[0].side=d.cups[1].side=1;d.cups[2].side=2;
  d.player=d.cap-1;d.femme=0;d.fcap=99;d.judge(p,r,dice);
  check(d.result==Defeat&&!p.trophy(2)&&!p.trophy(24),"a player loss and a double drink grant neither victory nor challenge entry");
  p=Profile{};d.start(p,r,dice);d.cups[0].side=1;d.cups[1].side=2;d.femme=d.fcap-1;
  d.judge(p,r,dice);
  check(d.result==Victory&&p.trophy(2),"a victory earns the opponent reaction");
  p=Profile{};r.tier=4;d.start(p,r,dice);d.count=0;d.choices[0]=Headache;
  d.acceptRules(p,dice);
  check(!p.trophy(25),"a rule with no card to change does not count");
  d.add(Check);d.choices[0]=Headache;d.acceptRules(p,dice);
  check(d.cards[0].id==Hangover&&p.trophy(25),"a converted card counts before drinking");
  p=Profile{};r=Run{};d.start(p,r,dice);d.player=49;d.cap=50;d.count=0;
  d.add(Multiply);d.add(Multiply);d.cups[0]={2,25,0,0,1};
  check(d.useCard(p,r,dice,0,0)&&d.cups[0].power==50&&!p.trophy(28),"a glass short of the limit does not count");
  check(d.useCard(p,r,dice,0,0)&&d.cups[0].power==99&&!d.chosen&&p.trophy(28),"a glass reaching 99 counts before picking it");
  p=Profile{};d.start(p,r,dice);d.coinGlass=1;d.cups[1].factor=16;
  check(d.settleCoin(p,true)&&d.cups[1].power==99&&p.trophy(28),"a coin conversion can also reach 99");
  p=Profile{};d.start(p,r,dice);d.bottles[0]=12;d.bottles[1]=d.bottles[2]=1;d.budget=99;
  d.shuffle(p,dice);
  check(p.trophy(28),"the shuffled glass can already be at 99");
 }
 {
  auto fresh=[&](){
   g.saved=Save{};g.restoreAchievements();g.live=g.saved.current;
   g.setScreen(Screen::Title,0);g.layer=Layer::None;
  };
  fresh();g.newGame(true,false);
  check(g.profile.trophy(24)&&g.saved.current.profile.trophy(24)&&g.saved.other.profile.trophy(24)&&
        !g.profile.trophy(28),"entering the challenge grants 24 in both journals on the first checkpoint");
  g.startEnding(10);
  check(g.profile.trophy(24)&&!g.profile.trophy(28),"finishing 99 rounds is distinct from a 99-strength glass");
  fresh();g.startEnding(3);
  check(g.profile.trophy(8)&&!g.profile.trophy(33),"the fourth ending has its own medal");
  fresh();g.run.prepareVisit(g.rng,g.profile,true,false);g.play(Story::Loss);
  check(!g.profile.trophy(33),"a lost round does not grant the washroom medal in advance");
  g.endScript();
  check(g.visit.room==1&&g.profile.trophy(33)&&g.saved.current.profile.trophy(33)&&!g.profile.trophy(8),
        "washroom entry after a loss grants 33 before its checkpoint");
  fresh();g.saved.other.checkpoint=BeforeDuel;g.saved.other.run.challenge=1;
  g.saved.current.profile.totalWins=1;g.saved.current.run.ice=1;g.saved.current.profile.award(35);
  g.restoreAchievements();g.live=g.saved.current;
  check(g.profile.trophy(2)&&g.profile.trophy(24)&&g.profile.trophy(33)&&g.profile.trophy(35)&&
        !g.profile.trophy(28)&&!g.awards.active(),"migrate proven events without re-awarding or clearing medals");
  fresh();g.loadPending=false;
 }
 g.saved=Save{};g.saved.current.profile.endings=1<<2;g.saved.current.run.keys=7;
 g.saved.current.profile.drinkCount=11;g.saved.current.run.visits=1;
 g.saved.other.profile.award(17);g.saved.other.run.wonWithKiss=1;
 g.saved.current.profile.award(-1);g.saved.current.profile.award(36);
 g.restoreAchievements();g.live=g.saved.current;key(0);
 check(!g.profile.trophy(-1)&&!g.profile.trophy(0)&&!g.profile.trophy(36)&&
       g.profile.trophyCount()==9&&!g.awards.active()&&!g.saved.writes,
       "load old records silently, preserve previous awards and ignore invalid IDs");
 for(int id:{1,3,7,17,26,27,29,30,31})check(g.profile.trophy(id)&&g.saved.other.profile.trophy(id),"migration across campaigns");
 g.saved=Save{};g.restoreAchievements();g.live=g.saved.current;
 g.play(Story::Meet);
 int point=-1;
 for(int i=1;i<int(g.lines.size());i++)if(g.lines[i].view=="T_FAM_DRINK_A_TYPEA_01")point=i;
 if(point>0){
  g.cue(point-1);key(0);
  check(!g.profile.trophy(1),"first toast not granted at scene start");
  g.cue(point);key(0);
  check(g.profile.trophy(1)&&g.awards.active()==1&&g.saved.current.profile.trophy(1),"original first toast event");
 }else check(false,"first toast segment is present");
 g.setScreen(Screen::Title,0);g.titleTime=g.t=2;
 for(int i=1;i<=AchievementCount;++i)g.profile.award(i);
 key(0);
 check(g.awards.end==AchievementCount&&g.profile.trophyCount()==AchievementCount,"all awards fit the bounded queue");
 g.overlay(Layer::Book);g.tab=3;g.page=34;
 shot("complete");
 for(int i=1;i<=AchievementCount;++i){
  g.page=i-1;g.render();gpu::present();
 }
 check(!g.p.body.missing&&!g.p.title.missing&&!g.words.misses,"all 35 real names and descriptions");
 g.layer=Layer::None;
 for(int n=0;n<2000;++n)key(0);
 check(!g.awards.active()&&g.awards.next==AchievementCount,"each award only once per profile");
 g.saved.selectRun(true);g.live=g.saved.current;key(0);
 check(g.profile.trophyCount()==AchievementCount&&!g.awards.active(),"switching modes does not repeat the feed");
 for(const auto& item:fs::directory_iterator(root))fs::remove(item.path());
 fs::remove(root);
 return failed;
}
}
