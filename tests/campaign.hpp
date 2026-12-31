#pragma once
#include "game.hpp"
#if defined(PGST_ENDURANCE) || !defined(__vita__)
#include "endurance.hpp"
#endif
namespace pg {
// Drive the normal front end and match state machines. No fixtures, cup peeking,
// arbitrary RNG state changes, or edits to the save, profile or live game.
struct Campaign {
 using S=Screen;
 using P=Phase;
 Game&g;
#if defined(PGST_ENDURANCE) || !defined(__vita__)
 Endurance* endurance=nullptr;
#endif
 int mode=0,steps=0,playing=0,turns=0,wins=0,losses=0,draws=0,continues=0,battles=0;
 int lastKeys=0,goal=-1,smallest=100;
 bool failed=false;
 void trace(const char*line){
  log("Campaign %s mode=%d steps=%d round=%d tier=%d wins=%d xp=Lv%d/%d gold=%d candle=%d cap=%d key=%d lust=%d %s",
    line,mode,steps,g.run.round,g.run.tier,g.run.wins,g.profile.level,g.profile.xp,g.profile.coins,g.run.candles,
    g.run.maxDrunk(g.profile),g.run.keys,g.run.soul[Lust],g.profile.unlockedLust?"unlocked":"");
 }
 void fail(const char*msg){
  if(failed)return;
  failed=true;trace(msg);
  log("screen=%d layer=%d phase=%d story=%d cue=%d t=%.1f pt=%.1f count=%d chosen=%d targets=%d",
      int(g.screen),int(g.layer),int(g.phase),int(g.story),g.current,g.t,g.pt,g.d.count,g.d.chosen,g.d.needed);
 }
 void step(u32 key=0,float delay=.1f){
  if(failed)return;
  // Count every real step and keep rendering at the same cadence.
  // Time spent advancing a committed drink cannot consume the bot's
  // decision budget. A stalled or restarted clock gets no exemption.
  const auto phase=g.phase;
  const float clock=g.pt;
  const bool committed=g.screen==S::Battle&&g.layer==Layer::None&&g.phaseLen>0&&
   (phase==P::Reveal||phase==P::Cheers||phase==P::Drink||phase==P::KissAction||phase==P::Judge);
  Input in;in.held=in.pressed=key;steps++;
#if defined(PGST_ENDURANCE) || !defined(__vita__)
  if(endurance)endurance->frame(g,in);
  else
#endif
  g.step(in,delay);
#if defined(PGST_CAMPAIGN) && !defined(PGST_ENDURANCE)
  if(steps%96==0||g.screen==S::Ending||(g.screen==S::Script&&g.cueTime==0&&g.current==0)){
   g.render();gpu::present();
  }
#endif
  if(!g.running||!g.saved.valid())return fail("save invalid or exit");
  if(g.sound.misses||g.words.misses||g.p.art.missing)return fail("unknown content");
  if(committed&&g.screen==S::Battle&&g.phase==phase&&g.pt>clock&&g.pt<g.phaseLen)++playing;
  if(steps-playing>1500000||steps>6000000||battles>1050||g.d.turn>300)return fail("limit");
  if(g.screen==S::Battle&&g.phase==P::Start&&g.d.turn==1&&g.pt==0&&g.layer==Layer::None){
   ++battles;
   if(g.battleRound<6||battles%12==0||g.battleRound==99||(lastKeys!=g.run.keys)){
    lastKeys=g.run.keys;trace("match");
   }
  }
 }
 void go(int current,int next,u32 less=Left,u32 more=Right){
  while(current!=next&&!failed){step(current<next?more:less);current+=current<next?1:-1;}
  step(Ok);
 }
 void find(int idx){
  if(idx<0||idx>=(int)g.points.size())return fail("destination missing");
  step(Select);
  go(g.row,idx,Up,Down);
  if(g.near!=idx)return fail("navigation");
  step(Ok);
 }
 int point(Place kind){
  for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==kind)return i;
  return -1;
 }
 void explore(){
  auto&r=g.run;
  if(g.introBattle){step(Square);step(Ok);return;}
  if(g.visit.room==2){
   if(goal==6&&r.paintings==0)find(point(Place::Picture));
   else if(g.visit.rest==1&&!g.profile.unlockedLust&&point(Place::Lover)>=0)find(point(Place::Lover));
   else step(Back);
   return;
  }
  if(g.visit.room==1){
   if(goal==6&&r.paintings==1)find(point(Place::Picture));
   else if(int id=point(Place::Mirror);id>=0&&g.profile.coins>=10&&goal!=5&&goal!=4&&(goal!=2||r.ice<2))find(id);
   else step(Back);
   return;
  }
  if(point(Place::Rabbit)>=0){find(point(Place::Rabbit));return;}
  if(g.visit.key>=0){find(point(Place::Mirror));return;}
  if(goal==6&&r.paintings==2){find(point(Place::Picture));return;}
  if(g.visit.rest&&(!g.profile.unlockedLust||goal==1)){find(point(Place::Room));return;}
  if(r.recovered()&&(goal==2||(goal==3&&r.ice>=3))){find(point(Place::Door));return;}

  int best=-1,score=0;
  for(int j=0;j<int(g.points.size());++j){
   auto&a=g.points[j];
   if(a.kind!=Place::FirstSoul||g.profile.coins<r.cost(a.id))continue;
   int w=0;
   if(a.id>=Charity&&a.id<=Order)w=55;
   if(a.id==Miser)w=35;
   if(a.id==Dareka)w=63;
   if(a.id==Drunkard||a.id==Blessed)w=16;
   if(a.id==Lust&&!r.challenge)w=!r.soul[Lust]?92:35;
   if(a.id==Pride||a.id==Greed||a.id==Sloth||a.id==Wrath)w=46;
   if(a.id==Gluttony)w=27;
   if(a.id<7&&r.soul[a.id]>=4)w=0;
   if(g.profile.coins<120&&w<35)w=0;
   if(goal<8&&a.id==Lust)w=0;
   if(goal==4&&(a.id>=Charity||a.id==Drunkard))w=0;
   if(goal==5)w=a.id==Blessed?99:a.id==Pride&&!r.soul[Pride]?70:a.id==Miser?60:a.id==Rejection?45:0;
   // Collect only skills needed for high-level runs. The other special
   // bottles compete with Sloth and Greed for places in the public offer.
   if(goal==9||goal==10){
    if(a.id<7&&a.id!=Greed&&a.id!=Sloth&&a.id!=Lust)w=0;
    if((a.id==Greed||a.id==Sloth)&&r.soul[a.id]<4)w=88;
    if(a.id==Miser)w=75;
    if(a.id==Rejection)w=45;
    if(a.id==Lust)w=goal==9&&!(r.keys&4)?95:0;
   }
   if(w>score){best=j;score=w;}
  }
  if(best>=0){find(best);return;}
  if(g.visit.rest){find(point(Place::Room));return;}
  step(Square);step(Ok);
 }
 void script(){
  if(g.current>=int(g.lines.size()))return fail("cue overflow");
  const auto&c=g.lines[g.current];
  if(c.answers.empty()){step(Ok);return;}
  int index=c.view=="pair"?g.sel:0;
  if(g.story==Story::Meet&&c.answers.size()>1)index=1;
  if(g.story==Story::AtDoor)index=(!g.profile.unlockedLust||goal==1)?2:0;
  if(g.story==Story::Escape)index=goal==7||((goal==8||goal==9)&&(g.run.keys&4))?2:0;
  if(g.story==Story::Confront)index=0;
  if(g.story==Story::Finale&&mode==2)index=1;
  go(g.sel,index);
 }
 // The three bottle faces are public. If a checked glass is known, subtract
 // that face from the bottle multiset when valuing still hidden choices.
 struct View{int want=-1,high=-1,unknown=-1,highValue=-5000,lowValue=50000;};
 View cups(bool aimHigh=false){
  auto&d=g.d;
  int pool[13]{},n=0,sum=0;
  for(int i:d.bottles)pool[i]++;
  for(auto&c:d.cups)if(c.known&&pool[c.kind])pool[c.kind]--;
  for(int i=1;i<=12;++i){
   int power=i==12?d.budget:strength[i];
   n+=pool[i];sum+=pool[i]*power*d.multi();
  }
  View out{};
  for(int i=0;i<3;i++){
   auto&c=d.cups[i];if(c.side)continue;
   int v=c.known?c.power:sum*c.factor/max(1,n);
   if(!c.known)out.unknown=i;
   if(c.known&&v>out.highValue){out.high=i;out.highValue=v;}
   int rank=v*10;
   if(c.known&&c.kind==7&&g.run.tier==3&&!(g.run.keys&4)&&g.run.soul[Lust]&&d.player+v<d.cap&&!aimHigh)rank-=80;
   if(aimHigh)rank=-rank;
   if(lateRun()&&c.known&&!aimHigh&&v<d.cap-d.player&&!d.breakCup&&!d.kiss){
    if(c.kind==9&&c.factor==1&&!owns(Multiply)&&d.player>=5)rank-=68;
    if(c.kind==6&&!owns(Bell)&&d.player>=5)rank-=36;
   }
   if(goal==5&&!aimHigh){
    if(c.known&&c.kind==5&&v+d.player<d.cap)rank-=55;
    if(d.has(Blessing)&&d.cap<=10&&!owns(Cool))rank=d.player+v>=d.cap?9000:v<1?8:abs(v-4)*10;
    if(d.cap<=3&&v+d.player<d.cap&&d.player<2)rank=-v;
   }
   if(pursuing()&&owns(Kiss)&&!aimHigh){
    int room=d.cap-d.player;
    if(v>=room)rank=1800+v;
    else if(room>4+g.run.soul[Blessed]*3)rank=-v*10;
    else rank=abs(v)*10;
   }
   if(rank<out.lowValue){out.want=i;out.lowValue=rank;}
  }
  return out;
 }
 bool lateRun()const{return (goal==9&&g.run.tier==4)||(goal==10&&g.run.round>=15);}
 bool takeRisk(){
  return goal==0||(g.run.candles>0&&(goal==4||(goal==3&&g.run.ice<3)||(goal==6&&g.run.paintings==1)));
 }
 bool pursuing(){
  return (goal==8||goal==9)&&!g.run.challenge&&g.run.tier==3&&!(g.run.keys&4)&&g.run.soul[Lust];
 }
 bool owns(int id){
  if(g.d.has(Blind))return false;
  for(int i=0;i<g.d.count;i++)if(g.d.cards[i].id==id)return true;
  return false;
 }
 int findCard(int id){
  if(g.d.has(Blind))return -1;
  for(int i=0;i<g.d.count;i++)if(g.d.cards[i].id==id&&g.d.status(g.profile,g.run,i)==Usable)return i;
  return -1;
 }
 void hand(){
  auto&d=g.d;auto v=cups();
  int risk=d.cap-d.player;
  int remains=d.fcap-d.femme;
  bool canKiss=findCard(Kiss)>=0;
  bool last=g.run.tier==3&&!(g.run.keys&4);
  bool strong=v.highValue>=5;
  int at=-1;
  // A cool-down bought now also cuts the next round's capacity. Keep it
  // for the ice-pick ending, and try a dodge or a buff on long routes.
  auto use=[&](int id){if(at<0&&(id!=Cool||goal==5))at=findCard(id);};
  if(v.unknown>=0&&(d.bottles[0]!=d.bottles[1]||d.bottles[0]!=d.bottles[2])&&
     (!lateRun()||(!d.has(Decree)&&!d.has(Tax))||v.high<0||risk<=15))use(Check);
  if(takeRisk()){
   if(strong)use(Multiply);
   use(DoubleDrink);
   if(at<0)step(Square);else go(g.hand,at);
   return;
  }
  if(goal==5){
   if(d.cap<smallest){
    smallest=d.cap;log("low cap %d drunk %d at challenge %d turn %d, cool %d",d.cap,d.player,g.run.round,d.turn,findCard(Cool));
   }
   if(d.cap<=3||d.player>=min(7,d.cap-1)||(d.cap<=11&&d.player>=2)||
      (d.cap<=6&&g.run.soul[Blessed])||(d.has(Blessing)&&d.player>=4))use(Cool);
   if(d.player>=2&&d.cap>=5&&v.lowValue>=0)use(Flip);
   if(!owns(Cool))use(Reset);
   if(d.cap>12&&risk>=12&&d.count<=d.handMax-1&&(!d.has(Blessing)||d.cap<23))use(DoubleDrink);
   if(at<0)step(Square);else go(g.hand,at);
   return;
  }
  if(pursuing()&&owns(Kiss)){
   if(canKiss){
    if(!strong)use(Flip);
    if(strong&&v.highValue<remains+10)use(Multiply);
    if(v.highValue>=remains+7||risk<2||d.femme>=d.fcap-1)use(Kiss);
    if(risk<4&&v.highValue<remains)use(Smash);
   }else if(risk>18&&d.count<d.handMax)use(DoubleDrink);
   if(at<0)step(Square);else go(g.hand,at);
   return;
  }
  if(lateRun()){
   if(d.has(Decree)){
    if(risk<15)use(Cool);
    if(d.player>8)use(Smash);
   }else{
    if(v.highValue>=5&&v.highValue<min(99,remains)&&
      !(d.cups[v.high].kind==9&&d.cups[v.high].factor==1&&!owns(Bell)&&v.highValue<8))use(Multiply);
    if(risk<=10)use(Cool);
    if(!d.doping)use(Doping);
    if(canKiss&&(strong||risk<=4))use(Kiss);
    if(strong&&(v.highValue>12||risk<24||d.count>=d.handMax||remains<12))use(Bell);
    if(risk<=10||d.has(Blessing))use(Smash);
    if(risk>18&&d.count<d.handMax-1&&v.lowValue<=13&&d.player<45)use(DoubleDrink);
    if(!strong)use(Flip);
   }
   if(at<0)step(Square);else go(g.hand,at);
   return;
  }
  if(!strong)use(Flip);
  if(strong&&(canKiss||findCard(Bell)>=0||remains>8||last))use(Multiply);
  if(canKiss&&(strong||risk<4||remains<10))use(Kiss);
  if(risk<=10&&d.cap>6)use(Cool);
  if(!d.doping)use(Doping);
  if(strong)use(Bell);
  if(risk<=17||(!strong&&d.player>=8))use(Smash);
  if(strong&&risk>=20&&d.count<d.handMax)use(DoubleDrink);
  if(d.count>=3&&!canKiss)use(Reset);
  if(at<0)step(Square);else go(g.hand,at);
 }
 void battle(){
  auto&d=g.d;
  if(g.phaseLen>0){step(R);return;}
  switch(g.phase){
   case P::Rules:{
    bool bad=false;
    for(int id:d.choices)if(id==Decree||id==Astar||id==Blessing||id==Blind||id==Fog||id==Limit||id==LastCup)bad=true;
    if(takeRisk())bad=false;
    if(lateRun()){
     bool reject=false;
     for(int id:d.choices)
      reject|=id==Decree||id==Blessing||id==Blind||(id==Fog&&d.player<25)||
              (id==Astar&&d.femme>10&&(!owns(Multiply)||!owns(Bell)))||id==Tax;
     step(reject&&d.ruleChanges<5&&g.profile.coins>=d.ruleCost(g.run)+20?Square:Ok);return;
    }
    if(goal==5&&d.cap>10&&g.run.maxDrunk(g.profile)>=25){
     bool good=d.choices[0]==Blessing||d.choices[1]==Blessing;
     step(!good&&d.ruleChanges<6&&g.profile.coins>d.ruleCost(g.run)+70?Square:Ok);return;
    }
    step(bad&&d.ruleChanges<4&&g.profile.coins>d.ruleCost(g.run)+50?Square:Ok);return;
   }
   case P::Bottle:{
    int low=100,high=-100;bool needLust=pursuing()&&!owns(Kiss);
    for(int a:d.bottles){
     int v=a==12?d.budget:strength[a];low=min(low,v);high=max(high,v);
     if(a==7)needLust=false;
    }
    if(goal==5){
     if((low>1||high>5||(d.has(Blessing)&&high>1&&d.cap<=14))&&
        d.changes<d.free+int(d.has(Blessing))*2&&g.profile.coins>=d.changeCost())step(Square);
     else{step(Ok);turns++;}
     return;
    }
    if(takeRisk()){
     if((high<5||low<1)&&d.changes<d.free)step(Square);
     else{step(Ok);turns++;}
     return;
    }
    if(lateRun()){
     bool want=d.has(Decree)?high>1:(low>1&&high<=9)||high<5;
     bool useful=false;
     for(int a:d.bottles)if((a==9&&!owns(Multiply))||(a==6&&!owns(Bell)))useful=true;
     if(d.cap-d.player<=8&&!owns(Cool))useful=false;
     if(!d.has(Decree)&&d.player>=4&&d.cap-d.player>15&&!owns(Multiply)&&!useful&&high<12)want=true;
     if(want&&!useful&&d.changes<d.free)step(Square);else{step(Ok);turns++;}
     return;
    }
    if(((high<5||low>1)&&!needLust&&d.changes<d.free)||(needLust&&d.changes<min(6,d.free+2)&&g.profile.coins>=d.changeCost()+40))step(Square);
    else{step(Ok);turns++;}
    return;
   }
   case P::Hand:hand();return;
   case P::Glass:case P::Target:{
    auto v=cups(d.kiss!=0||takeRisk());
    int target=g.phase==P::Glass?v.want:g.used==Check?v.unknown:g.used==Multiply?v.high:v.want;
    if(target<0)return fail("no glass");
    // Selecting a second cup may auto-skip the cup already selected.
    for(int i=0;g.glass!=target&&i<3;i++)step(Right);
    if(g.glass!=target)return fail("selection skipped");
    step(Ok);return;
   }
   case P::FlipCoin:
    // Stop on the visible red devil. The Cool route aims for white water.
    if((g.coinFrame()>=5&&g.coinFrame()<14)==(goal!=5))step(Ok,.03333f);
    else step(0,.03333f);
    return;
   case P::Discard:{
    if(g.discardCount==d.count-d.handMax){step(Square);return;}
    int drop=-1;
    if(goal==5){
     for(int id:{Hangover,DoubleDrink,Check,Liver})if(drop<0)for(int i=0;i<d.count;i++)
      if(!(g.discardMask&(1u<<i))&&d.cards[i].id==id){drop=i;break;}
    }
    for(int id:{Hangover,DoubleDrink,Reset,Doping,Check,Cool,Liver,Bell,Smash,Multiply,Flip})if(drop<0)for(int i=0;i<d.count;i++)if(!(g.discardMask&(1u<<i))&&d.cards[i].id==id){drop=i;break;}
    for(int i=0;i<d.count&&drop<0;i++)if(!(g.discardMask&(1u<<i)))drop=i;
    go(g.hand,max(0,drop));return;
   }
   default:fail("phase stuck");return;
  }
 }
 int run(int challenge,int target=-1){
  mode=challenge;
  if(target<0)target=mode==1?10:mode==2?9:8;
  goal=target;
  while(!failed){
#if defined(PGST_ENDURANCE) || !defined(__vita__)
   if(endurance){
    if(endurance->frames>=Endurance::limit)return endurance->finish(g);
    if(endurance->waitForInput(g)){step();continue;}
   }
#endif
   if(g.layer!=Layer::None){
    if(g.layer==Layer::Guide||g.layer==Layer::Challenge){step(Ok);continue;}
    if(g.layer==Layer::Confirm){go(g.option,0);continue;}
    fail("unexpected layer");break;
   }
   switch(g.screen){
    case S::Disclaimer:case S::Notice:case S::Logo:case S::Opening:step(Ok);break;
    case S::Difficulty:go(g.sel,mode==2);break;
    case S::Title:
     if(mode==1)step(R);
     else{for(int j=0;j<6&&g.menu!=0;j++)step(Up);step(Ok);}
     break;
    case S::Script:script();break;
    case S::Battle:battle();break;
    case S::Result:
     if(g.t<.01f){wins+=g.outcome==Victory;losses+=g.outcome==Defeat;draws+=g.outcome==Draw;}
     step(Ok);break;
    case S::Explore:explore();break;
    case S::Soul:case S::Memo:step(Ok);break;
    case S::Credits:step(Back);break;
    case S::Bar:
     go(g.sel,g.visit.rest?1:0,Up,Down);
     break;
    case S::Ending:
     if(g.ending==target){
      if(!(g.saved.current.profile.endings&(1<<target)))fail("ending not saved");
      trace("completed");
      log("Campaign input budget: %d decisions, %d timed drink steps, %d total",steps-playing,playing,steps);
      log("SUCCESS ending=%d W/L/D=%d/%d/%d retries=%d turns=%d actions=%d",target,wins,losses,draws,continues,turns,steps);
      return failed?6:0;
     }
     if(g.ending!=0&&g.ending!=4&&g.ending!=5){fail("unexpected ending");break;}
     if(g.started)continues++;
     step(g.started&&g.ending==0?Square:Ok);break;
    default:fail("unexpected screen");break;
   }
  }
  return 6;
 }
};
}

