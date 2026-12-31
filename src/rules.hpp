#pragma once
#include "base.hpp"
namespace pg {
struct Level {int xp,hard,cap,start,hand,lives,slot7,slot8;};
struct Stage {int rank,pressure,cap,bonus;};
#include "tables.inc"

struct Random{
 u32 value=2747636419u;
 u32 get(){u32 x=value?value:1;x^=x<<13;x^=x>>17;x^=x<<5;return value=x;}
 int pick(int n){return n>1?int((u64(get())*u32(n))>>32):0;}
 bool chance(int percent){return pick(100)<percent;}
 template<class T> void shuffle(T*data,int n){for(int i=n-1;i>0;--i)std::swap(data[i],data[pick(i+1)]);}
};
enum Soul:int {Pride,Sloth,Lust,Wrath,Greed,Envy,Gluttony,Dareka,Miser,Rejection,Drunkard,Blessed,Charity,Hope,Faith,Prudence,Justice,Courage,Order,Ice,Silver,Gold,SoulCount};
#include "souls.inc"
enum Trick:int{NoTrick,Check,DoubleDrink,Cool,Multiply,Bell,Smash,Doping,Flip,Kiss,Reset,Liver,Hangover};
enum Rule:int{NoRule,Twice,Triple,Water,Spirit,Seven,Astar,Chaos,Sudden,Fog,Unused,EndTimes,Limit,Decree,LastCup,Headache,Blind,Blessing,Ban,Tax};
enum Result:int{Continue,Victory,Defeat,Draw,IceDeath};
enum CardStatus:int{Usable,NeedDrunk,NoMoney,Locked,Passive,AllChecked};
constexpr int sinCard[]={Flip,Bell,Kiss,Smash,Multiply,Reset,Doping};
constexpr int strength[]={0,1,5,-3,9,1,1,1,5,5,5,5,0};
#include "offers.inc"
// DA_FamSkillItem stores the category used by CS_Battle_FamRule_CutIn.
// Category zero takes the separate full-screen movie branch. The first
// three named values match the serialized category, not the rule's price.
enum class FamCut:u8{Movie,Bottle,Rule,Card,BottleBottle,BottleRule,BottleCard,RuleRule,RuleCard,CardCard};
static_assert(sizeof(famSkillType)/sizeof(*famSkillType)==Tax+1,"One category per rule");
constexpr FamCut famCut(int a,int b){
 using C=FamCut;
 if(a<1||a>Tax||b<0||b>Tax)return C::Movie;
 int one=famSkillType[a],two=famSkillType[b];
 if(!one||(b&&!two))return C::Movie;
 if(!b)return C(one);
 constexpr C pairs[3][3]={
  {C::BottleBottle,C::BottleRule,C::BottleCard},
  {C::BottleRule,C::RuleRule,C::RuleCard},
  {C::BottleCard,C::RuleCard,C::CardCard}
 };
 return pairs[one-1][two-1];
}
constexpr const char* famCutSound(FamCut cut,int level){
 switch(cut){
  case FamCut::Movie:return nullptr;
  case FamCut::Bottle:return "FemmeTrick_Bottle";
  case FamCut::Rule:return "FemmeTrick_Rule";
  case FamCut::Card:return "FemmeTrick_Card";
  default:return level>=4?"FemmeTrick_Combo2":"FemmeTrick_Combo1";
 }
}
constexpr int trophyDrink[]={0,0,0,4,22,15,21,17,20,16,18,19,23};
// Ten story endings have medals. Challenge entry is separate from
// both its epilogue and the event in which a glass reaches 99.
constexpr int trophyEnd[]={5,6,7,8,9,10,11,12,13,14,0};
constexpr const char* trickNames[]={"","CHECK","TWOHAND","COOLDOWN","DEMONBLESSING","MADNESSBELL","BREAKTHROUGH","DOPING","HEAVENHELL","PUKEYKISS","RESETSHOT"};
constexpr const char* ruleNames[]={"","DOUBLE","TRIPLE","CHASER","SPIRYTUS","SEVEN","ASTARQUIL","CHAOS","SUDDENDEATH","FOG","","ARMAGEDDON","LIMIT","DECREE","LAST","HANGOVER","BLIND","BLESS","NG","TAX"};
constexpr const char* soulNames[]={"PRIDE","SLOTH","LUST","WRATH","GREED","ENVY","GLUTTONY","DAREKA","MISER","REJECTION","DRUNKARD","BLESSED","CHARITY","HOPE","FAITH","PRUDENCE","JUSTICE","COURAGE","ORDER","ICE","SILVER","GOLD"};
constexpr int MaxCards=24,AchievementCount=35;
struct Profile{
 int level=1,xp=0,coins=100,totalWins=0,totalLosses=0,drinkCount=0,highest=0;
 int endings=0,unlockedLust=0,memos=0,hasIntro=0,seenHelp=0;
 u32 trophies[2]{},talks[4]{};
 bool trophy(int i)const{return i>0&&i<=AchievementCount&&((trophies[(i-1)/32]>>((i-1)%32))&1u);}
 int trophyCount()const{
  int n=0;for(int i=1;i<=AchievementCount;++i)n+=trophy(i);
  return n;
 }
 void award(int i){if(i>0&&i<=AchievementCount)trophies[(i-1)/32]|=1u<<((i-1)%32);}
 void earn(int amount){
  // The PC wallet stops at 999. Never truncate a balance imported from an older build.
  coins=clamp(coins+amount,0,max(999,coins));
 }
 bool pay(int n){if(n<0||coins<n)return false;coins-=n;if(!coins&&n)award(35);return true;}
 const Level& stats()const{return levels[clamp(level,1,20)-1];}
 int need(bool hard)const{return level>=20?0:hard?levels[level].hard:levels[level].xp;}
 int gaugeLimit(bool hard)const{return level<20?need(hard):hard?levels[19].hard:levels[19].xp;}
 int gaugeXP(bool hard)const{return level<20?xp:gaugeLimit(hard);}
 // A fresh run keeps the total experience earned. The two difficulty
 // tables spend different amounts to reach a given level.
 static constexpr int threshold(int at,bool hard){
  int total=0;
  for(int i=1;i<at&&i<20;++i)total+=hard?levels[i].hard:levels[i].xp;
  return total;
 }
 int totalXP(bool hard)const{return threshold(level,hard)+xp;}
 int visibleXP()const{return level==20?0:xp;}
 Profile atDifficulty(bool fromHard,bool toHard)const;
 int addXP(int n,bool hard);
};
struct Visit{
 int room=0,used=0,offers[6]{-1,-1,-1,-1,-1,-1},rabbit=0,key=-1,rest=0;
 int drank=0,read=0,lossVoice=-1;
 float x=0,y=40,yaw=-90,pitch=0;
 int acquiredSlots(int out[7])const;
 void remember(int slot);
};
struct Run{
 int hard=0,challenge=0,round=1,tier=1,wins=0,candles=0;
 int keys=0,paintings=0,visits=0,ice=0,finale=0,look=0;
 int soul[SoulCount]{},boost=0,barDrinks=0,firstWin=0;
 // Same 32-bit slot as the unused, always-zero 'steps' in journals v3-v5.
 // Only the ice pick reduces the cap beyond the present battle.
 int coolLoss=0;
 int lastOver=0,lastLoss=0;
 // The old little-endian lastKiss field stored only 0 or 1. Its three
 // zero high bytes carry the visible board at a post-duel checkpoint.
 u8 lastKiss=0,boardEyes=0,boardRules[2]{};
 int wonWithKiss=0,promise=0;
 Visit visit;
 bool hasKey(int index)const{return (keys&(1<<index))&&(index>1||tier!=3||promise);}
 bool recovered()const{return tier==3&&promise&&(keys&3)==3;}
 const Stage& stage()const;
 // The story restarts its visible counter on entering a level. The
 // journal's cumulative round is still needed for results and progress.
 int displayRound()const{return challenge?round:1+clamp(wins,0,99999);}
 int recentSouls(int out[7])const;
 int capBonus()const;
 int maxDrunk(const Profile& p)const{return max(1,p.stats().cap+capBonus()-coolLoss);}
 int famLimit()const{int n=stage().cap;return hard?n*3/2:n;}
 int initialDrink(const Profile& p)const{return min(barDrinks,min(maxDrunk(p),famLimit())-1);}
 int maxHand(const Profile& p)const{return p.stats().hand+soul[Gold]+soul[Silver];}
 int startCards(const Profile& p)const{return p.stats().start+soul[Blessed];}
 int maxLv(int type)const;
 int byeCost(int amount)const{return amount==5?400:amount==10?800:0;}
 void prepareVisit(Random&,const Profile&,bool lost,bool over);
 int nextRank(int id)const;
 string soulKey(int id,int rank=0)const;
 int cost(int id)const;
 bool gainSoul(int id,Profile&);
 void spendBonuses();
};
struct Card{int id=0,lv=1,ttl=0,banned=0;};
struct Cup{int kind=1,power=1,known=0,side=0,factor=1;};
struct Duel{
 int turn=0,player=0,femme=0,cap=0,fcap=0,budget=0,handMax=0,base=0;
 int rerollPrice=10;
 int drinks=0,rules[2]{},choices[2]{},limit=0,changes=0,ruleChanges=0;
 int xp=0,coins=0,bonus=0,special=0,same=0,reward=0,free=0,tax=0;
 int count=0;Card cards[MaxCards]{};
 int bottles[3]{1,2,2};Cup cups[3]{};
 int canDouble=0,stunned=0,doping=0,kiss=0,breakCup=0,bonusChecks=0,extraCheck=0;
 int chosen=0,needed=1,drinkP=0,drinkF=0,deltaP=0,deltaF=0,over=0;
 int result=Continue,startLv=0,startCoins=0,startXP=0,chosenRule=0,usedCards=0;
 int rewardStart=0,coinGlass=-1,iceCost=0;
 int firstCard=0,drawn=0,lateRules=0,perk=0,collect=0,spent=0;
 bool has(int rule)const{return rules[0]==rule||rules[1]==rule;}
 int multi()const{return has(Triple)?3:has(Twice)?2:1;}
 int changeCost()const{return changes<free?0:rerollPrice*multi();}
 int ruleCost(const Run& r)const;
 int discardBonus()const{return 20*multi()*perk;}
 int sidePower(int side)const{int n=0;for(auto&c:cups)if(c.side==side)n+=c.power;return n;}
 bool ruleDue()const{return drinks>=3;}
 int drawNormal(Random& rng)const;
 int drawAny(const Run&,Random&)const;
 int req(const Run&,int id,int lv=1)const;
 int levelFor(const Run&,const Card&)const;
 int status(const Profile&,const Run&,int at)const;
 void add(int type,int lvl=1);
 void drop(int at);
 void start(Profile&,const Run&,Random&);
 void turnStart();
 void rollRules(const Run&,Random&);
 void acceptRules(Profile&,Random&);
 void roll(const Profile&,const Run&,Random&);
 void tallyBottles();
 void shuffle(Profile&,Random&);
 bool useCard(Profile&,const Run&,Random&,int at,int target);
 bool settleCoin(Profile&,bool devil);
 bool choose(int target,Random&);
 void judge(Profile&,const Run&,Random&);
 void deal(const Run&,Random&);
 void end(Profile&,Run&);
};
}

