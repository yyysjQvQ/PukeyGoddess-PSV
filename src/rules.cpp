#include "rules.hpp"
#include "item_layout.inc"
namespace pg {
Profile Profile::atDifficulty(bool fromHard,bool toHard)const{
 Profile result=*this;
 if(fromHard!=toHard){
  result.level=1;result.xp=0;
  result.addXP(totalXP(fromHard),toHard);
 }
 return result;
}
int Profile::addXP(int n,bool hard){
 int before=level;
 xp+=clamp(n,0,threshold(20,true));
 while(level<20&&xp>=need(hard)){xp-=need(hard);level++;}
 // Do not discard Hard progress when a switch fills the Normal gauge.
 // The existing remainder field is not displayed at level 20.
 if(level==20)xp=min(xp,threshold(20,true)-threshold(20,hard));
 return stats().lives-levels[before-1].lives;
}
const Stage& Run::stage()const{
 return challenge?challenges[clamp(round,1,99)-1]:stories[clamp(tier,1,4)*3-3+clamp(wins,0,2)];
}
// The PC menu shows this visit's drinks in acquisition order. Bits 0-6
// in the existing journal keep their original availability meaning.
// Once two have been drunk we also store their order (seven 3-bit slots).
// A v3-v5 visit with only the mask naturally falls back to stand order.
int Visit::acquiredSlots(int out[7])const{
 int n=0,mask=used&127;
 for(int k=0;k<7;k++){
  int slot=int((u32(used)>>(7+k*3))&7)-1;
  if(slot<0)break;
  if(mask&(1<<slot)){out[n++]=slot;mask&=~(1<<slot);}
 }
 for(int i=0;i<7;i++)if(mask&(1<<i))out[n++]=i;
 return n;
}
void Visit::remember(int slot){
 if(slot<0||slot>=7||(used&(1<<slot)))return;
 int order[7],n=acquiredSlots(order);
 order[n++]=slot;used=(used&127)|(1<<slot);
 if(n>1)for(int i=0;i<n;i++)used|=(order[i]+1)<<(7+3*i);
}
int Run::recentSouls(int out[7])const{
 int slots[7],n=visit.acquiredSlots(slots),count=0;
 for(int i=0;i<n;i++){
  int id=slots[i]==6?Ice:visit.offers[slots[i]];
  if(id>=0&&id<Silver&&soul[id])out[count++]=id;
 }
 return count;
}
int Run::capBonus()const{
 int n=soul[Drunkard]*6;
 for(int i=Charity;i<=Order;++i)n+=soul[i]*5;
 constexpr int iceCap[]={0,5,13,25};
 return n+iceCap[clamp(ice,0,3)];
}
int Run::maxLv(int type)const{
 if(type>=Check&&type<=Cool)return min(4,soul[Dareka]+1);
 for(int i=Pride;i<=Gluttony;i++)if(type==sinCard[i])return clamp(soul[i],1,4);
 return 1;
}
void Run::spendBonuses(){
 for(int i=Miser;i<=Blessed;i++)soul[i]=0;
 boost=0;barDrinks=0;
}
int Run::nextRank(int id)const{
 if(id<0||id>=SoulCount)return 0;
 int n=soul[id]+1;
 if(id<=Gluttony)return (boost&(1<<id))?0:min(n,5);
 if(id==Dareka||id==Ice)return n<=3?n:0;
 return n==1?1:0;
}
string Run::soulKey(int id,int rank)const{
 if(id<0||id>=SoulCount)return "";
 if(!rank)rank=nextRank(id);
 return soulDetail(id,rank).text;
}
int Run::cost(int id)const{
 if(id<0||id>=SoulCount)return 0;
 return soulDetail(id,nextRank(id)).price;
}
bool Run::gainSoul(int id,Profile& p){
 int rank=nextRank(id);
 if(!rank||!p.pay(cost(id)))return false;
 if(rank==5)boost|=1<<id;
 else soul[id]=rank;
 if(id==Ice)ice=rank;
 if(id==Silver||id==Gold){
  keys|=1<<(id-Silver);p.award(id==Silver?29:30);
  tier=id==Silver?2:3;wins=0;visit.key=-1;
 }
 return true;
}
void Run::prepareVisit(Random&rng,const Profile&p,bool lost,bool over){
 visit=Visit{};
 visit.x=itemLayout::barX;visit.y=itemLayout::barY;visit.yaw=itemLayout::barYaw;
 lastOver=over;lastLoss=lost;
 visit.rest=(!challenge&&!lost&&over&&tier>=2);
 if(lost){visit.room=1;visit.x=-1417;visit.y=-567;visit.yaw=-111;visit.pitch=-4;}
 if(!challenge&&tier<3&&wins>=3)visit.key=(tier==1?Silver:Gold);
 int pool[22]{},n=0;
 for(int i=Pride;i<=Order;i++){
  if(i==Lust&&!p.unlockedLust&&!challenge)continue;
  if(nextRank(i))pool[n++]=i;
 }
 rng.shuffle(pool,n);
 int total=min(n,challenge?6:lost?2:4+(over?1:0));
 for(int i=0;i<total;i++)visit.offers[i]=pool[i];
 if(!lost&&p.unlockedLust&&tier>=3&&!(keys&4)&&!soul[Lust]&&total&&
   std::find(visit.offers,visit.offers+total,Lust)==visit.offers+total)visit.offers[0]=Lust;
 if(!lost&&!soul[Dareka]&&total>1&&round<=4&&
   std::find(visit.offers,visit.offers+total,Dareka)==visit.offers+total)visit.offers[1]=Dareka;
 constexpr int hiding[]={1,2,3,4,5,8,6,7};
 int pick=rng.pick(6+int(lost||visit.rest));
 visit.rabbit=pick==6&&visit.rest?7:hiding[pick];
}
int Duel::drawNormal(Random&rng)const{
 int i=rng.pick(100);return i<70?Check:i<90?DoubleDrink:Cool;
}
int Duel::drawAny(const Run&r,Random&rng)const{
 int allowed[10]={Check,DoubleDrink,Cool},n=3;
 for(int i=Pride;i<=Gluttony;i++)if(r.soul[i])allowed[n++]=sinCard[i];
 return allowed[rng.pick(n)];
}
int Duel::req(const Run&r,int id,int lv)const{
 if(id<1||id>10)return 0;
 int need=costByLevel[id][clamp(lv,1,4)-1];
 if(need<0)need+=cap;
 return max(0,need+(has(Fog)?fogCost:0)-r.soul[Blessed]*3);
}
int Duel::levelFor(const Run&r,const Card&c)const{
 if(c.id>=Liver)return c.lv;
 int k=r.maxLv(c.id);
 while(k>1&&player<req(r,c.id,k))--k;
 return k;
}
int Duel::status(const Profile&p,const Run&r,int at)const{
 if(at<0||at>=count)return Locked;
 const auto&c=cards[at];if(c.id>=Liver)return Passive;
 if(c.banned||(limit&&c.id!=limit))return Locked;
 if(player<req(r,c.id))return NeedDrunk;
 if(p.coins<tax)return NoMoney;
 if(c.id==Check&&cups[0].known&&cups[1].known&&cups[2].known)return AllChecked;
 return Usable;
}
void Duel::add(int type,int lv){
 if(count>=MaxCards||type<1||type>Hangover)return;
 cards[count++]={type,clamp(lv,1,4),type>=Liver?2:0,0};
}
void Duel::drop(int at){
 if(at<0||at>=count)return;
 --count;for(int i=at;i<count;i++)cards[i]=cards[i+1];cards[count]=Card{};
}
void Duel::start(Profile&p,const Run&r,Random&rng){
 *this=Duel{};
 startLv=p.level;startCoins=p.coins;startXP=p.visibleXP();
 cap=r.maxDrunk(p);fcap=r.famLimit();
 player=femme=r.initialDrink(p);perk=r.soul[Miser]?2:1;
 handMax=r.maxHand(p);
 free=1+r.soul[Rejection]+r.ice;
 rerollPrice=tiers[r.challenge?4:clamp(r.tier-1,0,3)].reroll;
 int n=min(handMax,r.startCards(p));
 if(n>0)add(Check);
 for(int i=1;i<n;i++)add(drawNormal(rng));
 turnStart();
}
void Duel::turnStart(){
 turn++;changes=ruleChanges=0;
 // Cards restricted for a single turn expire before the next deal.
 limit=0;
 for(int& id:rules)if(id==Limit||id==Ban)id=NoRule;
 if(!rules[0])std::swap(rules[0],rules[1]);
 canDouble=stunned=doping=kiss=breakCup=bonusChecks=extraCheck=0;
 coinGlass=-1;needed=1;chosen=drinkP=drinkF=deltaP=deltaF=0;
 usedCards=0;over=drawn=0;result=Continue;
 for(auto &c:cups)c=Cup{};
}
static const ProposalSet& ruleSet(const Run&r){
 return tiers[r.challenge?4:clamp(r.tier-1,0,3)];
}
int Duel::ruleCost(const Run&r)const{
 const auto& group=ruleSet(r);
 int total=0;
 for(int j=0;j<group.count;j++){
  const auto& row=offersByTier[group.start+j];
  if(row.first==choices[0]&&row.second==choices[1])return row.cost;
  if(!row.second&&(row.first==choices[0]||row.first==choices[1]))total+=row.cost;
 }
 // Wildcard pairs use the same seven-tenths rate as the authored pairs.
 return choices[1]?total*7/10:total;
}
void Duel::rollRules(const Run&r,Random&rng){
 const auto& pool=ruleSet(r);
 const auto* rows=offersByTier+pool.start;
 bool special=false;
 for(int i=Pride;i<=Gluttony;++i)if(r.soul[i])special=true;
 auto valid=[&](int id){
  if(id==Seven&&!special)return false;
  if(id==Chaos&&count==0)return false;
  return true;
 };
 auto pick=[&](int start,int end,int omit){
  int total=0;
  int weights[16]{};
  for(int j=start;j<end;++j){
   const auto& row=rows[j];
   if(valid(row.first)&&valid(row.second)&&(!omit||row.first!=omit))
    total+=weights[j-start]=row.weight;
  }
  int number=rng.pick(total);
  for(int j=start;j<end;++j)if((number-=weights[j-start])<0)return j;
  return start;
 };
 const int oldFirst=choices[0],oldSecond=choices[1];
 for(int attempt=0;attempt<12;attempt++){
  bool pair=pool.combo>0&&rng.chance(pool.combo);
  int at=pair?pick(pool.singles,pool.count,0):pick(0,pool.singles,0);
  choices[0]=rows[at].first;choices[1]=rows[at].second;
  if(pair&&!choices[0]){
   choices[0]=rows[pick(0,pool.singles,0)].first;
   choices[1]=rows[pick(0,pool.singles,choices[0])].first;
  }
  if((choices[0]!=oldFirst||choices[1]!=oldSecond)&&
     (choices[0]!=rules[0]||choices[1]!=rules[1]))break;
 }
}
void Duel::acceptRules(Profile&p,Random&rng){
 drinks=0;limit=0;
 rules[0]=choices[0];rules[1]=choices[1];
 choices[0]=choices[1]=0;
 for(int i=0;i<count;i++)cards[i].banned=0;
 if(has(Astar)){femme/=2;budget=femme;}
 if(has(Chaos))for(int i=0;i<count;i++)if(cards[i].id<Liver)cards[i].id=1+rng.pick(10);
 if(has(Headache)&&count){
  // Choose the affected slot first, then severity, in a fixed order on ARM and PC.
  int slot=rng.pick(count);
  int level=1+rng.pick(4);
  cards[slot]={Hangover,level,2,0};p.award(25);
 }
 if(has(Limit)){
  limit=Check;
  if(count){int first=rng.pick(count);for(int i=0;i<count;i++)if(cards[(first+i)%count].id<Liver){limit=cards[(first+i)%count].id;break;}}
 }
 if(has(Ban)&&count)cards[rng.pick(count)].banned=1;
 if(has(Blind))rng.shuffle(cards,count);
 tax=has(Tax)?trickTax*multi():0;
}
void Duel::roll(const Profile&p,const Run&r,Random&rng){
 int pool[6]={1,1,1,2,2,2};
 if(rng.chance(40)){
  bool light=rng.chance(50);
  pool[light?3:2]=light?1:2;
 }
 int available[14]{},n=0;
 for(int i=Pride;i<=Gluttony;i++)if(r.soul[i]){
  available[n++]=5+i;
  if((r.boost>>i)&1)available[n++]=5+i;
 }
 int chance=min(48,9*n)*(has(Seven)?2:1);
 for(int&i:pool){
  if(has(EndTimes))i=rng.pick(2)?3:4;
  else if(has(Water)&&rng.chance(30))i=3;
  else if(has(Spirit)&&(i==1||rng.chance(20)))i=4;
  // GA_FamSkillEffect_Astakila targets DA_Drink_0020, not the light bottle.
  else if(has(Astar)&&i==2&&(!r.hard||rng.chance(astaRate)))i=12;
  else if(n&&rng.chance(chance)){
   int k=available[rng.pick(n)];
   if((i==1&&strength[k]==1)||(i==2&&strength[k]==5)||rng.chance(45))i=k;
  }
  if(has(Sudden)&&strength[i]<5)i=2;
 }
 rng.shuffle(pool,6);
 for(int i=0;i<3;i++)bottles[i]=pool[i];
 tallyBottles();
}
void Duel::tallyBottles(){
 // WB_MainGame_DrinkDeckBonus calls CalcDrinkDeckBonus. Compare the
 // alcohol values (including dynamic effects), not the sprite numbers.
 int value[3]{};
 base=special=0;
 for(int i=0;i<3;++i){
  int id=bottles[i];
  value[i]=id==12?budget:strength[id];
  base+=value[i];
  if(specialDrink[id])special+=5; // Only the flagged DA_Drink rows qualify.
 }
 same=value[0]==value[1]&&value[0]==value[2]?3:
      (value[0]==value[1]||value[0]==value[2]||value[1]==value[2])?2:1;
 base*=multi();
 // Both the on-screen amount and the wallet are integral. The special
 // points join the base BEFORE the matching-strength multiplier.
 bonus=max(0,(base+special)*(same+1)*multi()*perk/2);
}
void Duel::shuffle(Profile&p,Random&rng){
 int order[]={0,1,2};rng.shuffle(order,3);
 for(int i=0;i<3;i++){
  int id=bottles[order[i]];
  cups[i]={id,(id==12?budget:strength[id])*multi(),0,0,1};
  if(cups[i].power>=99)p.award(28);
 }
 p.earn(bonus);coins+=bonus;
}

bool Duel::useCard(Profile&p,const Run&r,Random&rng,int at,int target){
 if(status(p,r,at)!=Usable||chosen||needed!=1||stunned||kiss||breakCup||coinGlass>=0)return false;
 int id=cards[at].id,lv=levelFor(r,cards[at]);
 if((id==Check||id==Multiply||id==Flip||id==Smash)&&(target<0||target>=3||cups[target].side))return false;
 if(id==Check&&cups[target].known)return false;
 if(!p.pay(tax))return false;
 spent+=tax;
 drop(at);usedCards++;p.award(3);extraCheck=0;
 switch(id){
 case Check:{
  cups[target].known=1;
  if(rng.chance(30*(lv-1))){
   int which=1+rng.pick(2);
   for(int i=0;i<2;i++){
    int j=(target+which)%3;if(!cups[j].known){cups[j].known=1;extraCheck=1;break;}
    which=3-which;
   }
  }
  break;
 }
 case DoubleDrink:{
  constexpr int chance[]={0,0,10,25,50};
  needed=2;canDouble=rng.chance(chance[lv]);break;
 }
 case Cool:{
  int cost=max(1,4-lv);
  player=max(0,player-(lv==4?10:8));cap=max(0,cap-cost);iceCost+=cost;
  if(!cap)result=IceDeath;
  break;
 }
 case Multiply:{
  auto&c=cups[target];c.power=clamp(c.power*(lv+1),-99,99);c.factor=min(99,c.factor*(lv+1));
  if(c.power>=99)p.award(28);
  break;
 }
 case Bell:stunned=rng.chance(min(100,30+20*lv))?1:-1;break;
 case Smash:
  // The chosen glass is already determined when the film is confirmed.
  // Reserve the other drink now so skipping the impact cannot reroll it.
  breakCup=1;bonusChecks=lv==4?2:lv==3?1:lv==2&&rng.chance(50)?1:0;
  return choose(target,rng);
 case Doping:doping=lv;break;
 case Flip:coinGlass=target;break;
 case Kiss:kiss=lv;p.award(26);break;
 case Reset: {
  for(int i=0;i<count;i++)if(cards[i].id<Liver)cards[i].id=drawAny(r,rng);
  if(rng.chance(lv==4?100:(lv-1)*25)){add(Check);extraCheck=1;}
  break;
 }
 }
 return true;
}
bool Duel::settleCoin(Profile&p,bool devil){
 if(coinGlass<0||coinGlass>=3)return false;
 auto& c=cups[coinGlass];coinGlass=-1;
 c.kind=devil?4:3;
 c.power=clamp(strength[c.kind]*multi()*c.factor,-99,99);
 if(c.power>=99)p.award(28);
 c.known=1;
 return true;
}
bool Duel::choose(int target,Random&rng){
 if(coinGlass>=0||target<0||target>=3||cups[target].side||chosen>=needed)return false;
 cups[target].side=breakCup?3:1;
 if(++chosen<needed)return true;
 int remaining[2]{},n=0;
 for(int i=0;i<3;i++)if(!cups[i].side)remaining[n++]=i;
 if(!n)return false;
 int j=remaining[rng.pick(n)];
 cups[j].side=2;
 if(stunned>0&&n==2)cups[remaining[0]==j?remaining[1]:remaining[0]].side=2;
 return true;
}
void Duel::judge(Profile&p,const Run&r,Random& rng){
 int mod=0;
 for(int i=0;i<count;i++)if(cards[i].id>=Liver)mod+=cards[i].lv*(cards[i].id==Liver?-1:1);
 drinkP=drinkF=deltaP=deltaF=0;
 for(auto&c:cups){
  c.known=1;
  if(c.side==1){
   drinkP++;deltaP+=clamp(c.power+mod,-99,99);
   p.award(trophyDrink[c.kind]);
  }else if(c.side==2){
   drinkF++;deltaF+=c.power;
  }
 }
 if(canDouble&&deltaP>0)deltaP=(deltaP+1)/2;
 if(has(Decree))deltaF=-deltaF;
 if(kiss){deltaF+=max(0,deltaP);deltaP=min(0,deltaP);}
 xp+=max(0,deltaP);
 player=max(0,player+deltaP);femme=max(0,femme+deltaF);
 if(has(Blessing)&&deltaP<=deltaF)cap=max(0,cap-10);
 drinks+=drinkF*multi();p.drinkCount+=drinkP;
 if(drinkP)p.award(1);
 bool you=player>=cap,her=femme>=fcap;
 if(has(LastCup)&&her&&femme<fcap+10){her=false;femme=max(0,fcap-6);}
 result=you?(her?Draw:Defeat):her?Victory:Continue;
 over=result==Victory&&femme>=fcap+10;
 if(result==Victory)p.award(2);
 if(result!=Continue){
  reward=(her?(femme+player)*(result==Draw?1:2):0)*perk*multi();
  if(over)reward*=2;
  rewardStart=p.coins;p.earn(reward);coins+=reward;
 }
}
void Duel::deal(const Run&r,Random&rng){
 for(int i=count-1;i>=0;i--){
  auto&c=cards[i];c.banned=0;if(c.ttl>0&&--c.ttl==0)drop(i);
 }
 int before=count;
 if(kiss){
  count=0;before=0;
  for(int i=1;i<kiss;i++)add(Check);
 }else{
  for(const auto&c:cups)if(c.side==1){
   add(c.kind>=5&&c.kind<=11?sinCard[c.kind-5]:drawNormal(rng));
   if(doping)add(Liver,doping);
  }
  for(int i=0;i<bonusChecks;i++)add(Check);
 }
 if(has(Blind))rng.shuffle(cards,count);
 drawn=count-before;firstCard=before;
}
void Duel::end(Profile&p,Run&r){
 // Commit once, before the PostDuel snapshot. The table's Blessing rule
 // can also change the on-board cap, but that is a separate effect.
 r.boardEyes=u8(clamp(drinks,0,3));
 for(int i=0;i<2;++i)r.boardRules[i]=u8(rules[i]);
 if(result!=IceDeath)r.coolLoss+=iceCost;
 iceCost=0;
 int before=r.candles;
 if(result==Defeat){
  p.totalLosses++;if(before>0)--r.candles;
 }
 r.candles+=p.addXP(xp,r.hard);
 if(result==Victory){
  r.lastKiss=kiss>0;
  r.wonWithKiss=kiss&&over;
  p.totalWins++;p.highest=max(p.highest,r.round);
  r.wins++;
  if(!r.challenge||r.round<99)r.round++;
 }
 if(result!=Draw)r.spendBonuses();
}
}
