#include "game.hpp"
#include "battle_lines.inc"
#include "item_layout.inc"
#include "drink_cues.inc"
#include "flipbooks.inc"
#include "table_motion.inc"
namespace pg {
using P=Phase;
// Measured from ClickHand, independently of capture latency. The median
// PC coin onset is .811 s. Use the same threshold for skips and playback.
static constexpr float rackCoinSound=.80f;
// The first acceptance in the recorded duel is about 6 dB quieter.
// Use one channel for either level, including the early-exit path.
static int rackGain(int turn){return turn<=1?116:232;}
static const char* skillClips[]={"","T_PLAYER_LIGHTER_A","T_PLAYER_TWOHAND_A","T_PLAYER_ICEPICK_A","T_PLAYER_PRAY_A","T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A","T_PLAYER_COINTOSS_A_01","T_PLAYER_PUKEYKISS_A","T_PLAYER_RESETSHOT_A"};
const char* actionMovie(int id){return skillClips[clamp(id,0,10)];}
void Game::setPhase(P next,float seconds){
 p.cachedScene=nullptr;
 landing=phase==P::Shuffle&&(next==P::Hand||next==P::Glass)&&opts.animation&&phaseLen>0&&pt+.00001f>=phaseLen;
 returningHand=phase==P::SkillEffect&&next==P::Hand;
 if(next!=P::Judge)spareGlass=SpareGlass::None;
 phase=next;pt=focusTime=0;lastVoice=-1;rejectedCard=-1;discardCount=0;discardMask=0;
 bottleFocus=-1;boardIndex=1;boardFlip=0;scoreSound=0;
 if(next==P::Shuffle)for(float& start:cupLitAt)start=time;
 if(next==P::Bottle){
  startRack();
  if(!d.changes)rackFocus[0]=rackFocus[1]=0;
 }
 inspectAfterSwap=false;
 phaseLen=seconds;checkLead=duelLead=pickLead=0;
 handEnter=1.f;firstHand=false;duelReady=false;duelRaise=0;
 if(next==P::Drink){
  // The last toast and the strong C animation share a movie but use
  // separate cues. Keep this choice through an interrupted drink.
  finalDrinkLine=finalToast();
  drinkVoiceAt=finalDrinkLine?drinkCues::finalAt:drinkCues::reaction(drinkClip());
  nextResult="";
  if(p.art.worker){
   // The chooser uses the NEW score. Forecast it on private copies so
   // neither rewards nor any random draw can affect the real turn.
   Duel future=d;Profile temp=profile;Random scratch=rng;
   future.judge(temp,run,scratch);
   auto action=resultStrong()?FamMotion::ResultStrong:FamMotion::ResultWeak;
   nextResult=famPick(action,run.challenge?5:clamp(run.tier,1,4),battleRound,max(0,future.femme)).clip;
   if(sound.readerReady){
    sound.prepare("JudgeBottleSlotin");
    for(int q:{future.player-d.player,future.femme-d.femme})if(q)
     sound.prepare(fmt(q>0?"Baccuhs_NumberUp_%d":"Baccuhs_NumberDown_%d",clamp(abs(q),1,9)));
   }
  }
 }
 if(sound.readerReady){
  Random scratch=decor;
  // The actual reaction still consumes the original random draw after
  // the card lands. Skip/cancel and the card result stay independent.
  if(next==P::Skill&&used>=Check&&used<=Reset&&used!=Kiss)
   sound.prepare(words.randomLine(string("BATTLE_TRICK_")+trickNames[used]+"_",scratch));
  const char* type=next==P::Hand?"D-TRICK":next==P::Glass?"B-CHOICE":
   next==P::BottlePick?(sel?"B-CONFIRM":"B-CANCEL"):next==P::Drink?(late?"D-HIGH":"D-LOW"):
   next==P::Reveal?"CHEERS":next==P::DrawCards||next==P::Start?"BOTTLE":nullptr;
  if(next==P::Drink&&finalDrinkLine)sound.prepare(drinkCues::finalLine);
  else if(type)sound.prepare(battleVoice(type,scratch));
  if(next==P::BottlePick&&sel){sound.prepare("ClickRightHand2");sound.prepare("GainCoins");sound.prepare("PutGlass");}
  if(next==P::Hand||next==P::Glass){sound.prepare("FocusGlass");sound.prepare("SelectGlass");}
  if(next==P::Hand){
   // The next usable skill's original sound can start before the clip
   // gets its first frame. Queue these compressed heads while reading
   // the hand. This is a read-only prediction and consumes no RNG.
   for(int at=0;at<d.count;++at){
    int id=d.cards[at].id;
    if(id>=Check&&id<=Reset&&d.status(profile,run,at)==Usable)
     sound.prepare(skillEffects[id]);
   }
  }
  if(next==P::RulesPick&&sel){
   const auto cut=famCut(d.choices[0],d.choices[1]);
   if(const char* effect=famCutSound(cut,run.stage().rank))sound.prepare(effect);
  }
  if(next==P::Reveal)sound.prepare("CheersReaction");
  if(next==P::Cheers)sound.prepare("Drinking");
  if(next==P::Judge){
   if(d.result==Draw||d.result==Defeat)sound.prepare("me004");
   if(d.result==Draw)sound.prepare(words.randomLine("BATTLE_DRAW_",scratch));
   if(d.result==Victory){
    sound.prepare("me002");
    if(!firstVictory()&&!(d.over&&finalMotion()))sound.prepare(battleVoice("WIN",scratch));
    if(d.over&&finalMotion()&&opts.animation)sound.prepare("LEVEL4_OVERKILL_PUKE_SE");
   }
   if(d.result==Continue){
    sound.prepare("Framein");sound.prepare("TakeTrickCard");sound.prepare("TrickCardServe");
   }
  }
 }
 if(next!=P::SkillEffect)fadeFromSkill=false;
 if(!opts.animation&&seconds>0)phaseLen=min(seconds,next==P::Judge?1.12f:.55f);
}
void Game::beginDuel(){
 pendingGrowth=false;
 keepFragmentPose=false;soloFragment=false;
 introBattle=0;rackRandom.value=rng.value^decor.value^0x9e3779b9u;
 bool fadeTable=opts.effects&&opts.animation&&((profile.seenHelp&1)||run.challenge);
 // A returning player can go straight from the opening to the first
 // table. The confirmed skip and the fully visible board are 47/30 s
 // apart. Keep other rounds and the short-effects option independent.
 const float tableTime=fadeTable&&screen==Screen::Opening?47.f/30.f:1.35f;
 setScreen(Screen::Battle,fadeTable?tableTime:.4f);battleRound=run.round;lifeBefore=run.candles;
 checkpoint(BeforeDuel);
 d.start(profile,run,rng);visualP=float(d.player);visualF=float(d.femme);
 stageTime=camTilt=damageTime=0;hand=0;glass=1;sel=1;actorFace=1;late=false;forced=false;showInfo=false;
 sound.hush();speakTime=0;saying.clear();bgm(true);
 setPhase(P::Start,tableTime);sound.se("RoundStart");
 if(!(profile.seenHelp&1)&&!run.challenge){
  profile.seenHelp|=1;instructions(0);sub=99;
 }
}
string Game::battleVoice(const string& type,Random& pick)const{
 namespace lines=battleLines;
 const int stage=famMotion(FamMotion::Idle).phase;
 lines::Pool group{nullptr,0};
 if(type=="BOTTLE"){
  // Branches are named by the actual game level or by the challenge's
  // FamTableLevel column. The displayed cumulative round is unrelated.
  if(!stage){
   if(run.challenge){
    const int table=run.stage().pressure;
    group=table==3?lines::challenge3:table==2?lines::challenge2:lines::challenge1;
   }else group=run.tier==3?lines::level3:run.tier==2?lines::level2:lines::level1;
  }else if(stage==1)group=lines::bottle1;
  else if(stage==2)group=lines::bottle2;
  else if(stage==3)group=lines::bottle3;
  // The graph uses the default FamAlcoholPercent test here. The
  // supplied level-four run switches pools between 78/168 and 88/168.
  else group=d.fcap>0&&2*d.femme>=d.fcap?lines::bottle4High:lines::bottle4;
 }else if(type=="B-CHOICE")group=d.turn==1?lines::first:lines::later;
 else if(type=="B-CANCEL")group=stage<2?lines::cancel0:stage<4?lines::cancel2:lines::cancel4;
 else if(type=="B-CONFIRM")group=stage<2?lines::confirm0:stage<4?lines::confirm2:lines::confirm4;
 else if(type=="D-TRICK")group=stage<2?lines::hand0:stage<4?lines::hand2:lines::hand4;
 else if(type=="CHEERS")group=finalToast()?lines::last:stage<2?lines::cheers0:stage<4?lines::cheers2:lines::cheers4;
 else if(type=="D-LOW")group=stage==4?lines::low4:lines::low0;
 else if(type=="D-HIGH")group=stage==4?lines::high4:lines::high0;
 else if(type=="WIN"){
  // Weight nodes divide the two long takes from the three normal
  // PHASE010 lines. Never select by text prefix or by this drink's delta.
  const int table=run.challenge?challenges[clamp(battleRound,1,99)-1].pressure:run.stage().pressure;
  if(d.over)group=lines::over;
  else if(table>=4)group=lines::highTable;
  else group=stage<1?lines::win0:stage<4?lines::win1:lines::win4;
 }
 return group.count?group.names[pick.pick(group.count)]:"";
}
void Game::dialogueBattle(const string& type){
 string line=battleVoice(type,decor);
 if(!line.empty())speak(line,0);
}
void Game::newTurn(){
 sel=1;glass=1;hand=0;forced=false;used=0;showInfo=false;target=-1;
 actorFace=1;
 bgm(true);
 if(d.ruleDue()){
  d.rollRules(run,rng);setPhase(P::Rules);
  // GA_MainGameState_SuggestChangeRules opens the proposal before the
  // cut-in. Keep the two choices until the accepted effect has played.
  if(!(profile.seenHelp&4)){
   speak("BATTLE_F-TRICK_FIRST_000");profile.seenHelp|=4;instructions(4);sub=99;
  }
  else speakAny(d.choices[1]?"BATTLE_F-TRICK_COMBO_":string("BATTLE_F-TRICK_")+ruleNames[d.choices[0]]+"_");
 }else{
  d.roll(profile,run,rng);setPhase(P::Bottle);sound.se("RackDown");
  if(d.turn==1&&!run.firstWin&&!run.challenge)speak("BATTLE_BOTTLE_PHASE000_000");
  else dialogueBattle("BOTTLE");
 }
}
void Game::acceptDrink(){
 rackBalance=profile.coins;
 if(sel==0){
  int expense=d.changeCost();
  if(!profile.pay(expense)){sound.se("Error");notify(get("PSV_NO_COINS"),1.3f,blush);return;}
  d.changes++;d.spent+=expense;
  priorBudget=d.budget;memcpy(priorRack,d.bottles,sizeof(priorRack));
  // One accepted request draws once. The replacement can have the same
  // three strengths and order, as in the second turn of the PC take.
  d.roll(profile,run,rng);
  if(expense)sound.se("LoseCoins");
  if(sound.readerReady)sound.prepare("BottleChange");
  setPhase(P::BottlePick,rackChange);
 }else{
  d.shuffle(profile,rng);
  int last=boardIndex;
  setPhase(P::BottlePick,rackKeep);boardIndex=last;
 }
}
void Game::selectTrick(int at){
 if(at<0||at>=d.count)return;
 int can=d.status(profile,run,at);
 if(can!=Usable){
  static const char* reason[]={"","PSV_NOT_DRUNK","PSV_NO_COINS","PSV_BLOCKED","PSV_PASSIVE","PSV_ALL_CHECKED"};
  rejectedCard=at;rejectedAt=pt;
  notify(get(reason[can]),1.45f,blush);sound.se("TrickCardError");return;
 }
 used=d.cards[at].id;usedLv=d.levelFor(run,d.cards[at]);usedAt=at;target=-1;
 if(used==Check||used==Multiply||used==Flip||used==Smash){
  glass=1;
  if(used==Check)for(int j=0;j<3&&d.cups[glass].known;j++)glass=(glass+1)%3;
  // A press is allowed before focus travel has finished.
  cardRelease=opts.animation?choice::cardLift*ease(duelRaise):0.f;
  setPhase(P::Target);sound.se("CheckButton");sound.se("TrickCardVanish");return;
 }
 activate(at);
}
void Game::activate(int at,int k){
 if(d.status(profile,run,at)!=Usable||d.chosen||d.needed!=1||d.stunned||d.kiss||d.breakCup){sound.se("Error");return;}
 usedAt=at;target=k;knownBefore=0;
 for(int i=0;i<3;i++)if(d.cups[i].known)knownBefore|=1u<<i;
 forced=false;
 beforeMultiply=used==Multiply&&k>=0?d.cups[k].power:0;
 if(k<0)sound.se("TrickCardVanish");
 if(used==Kiss){
  if(!d.useCard(profile,run,rng,at,k)){sound.se("Error");return;}
  hand=clamp(hand,0,max(0,d.count-1));forced=true;
  kissVariant=decor.pick(4);
  setPhase(P::Glass);notify(cardText(Kiss,usedLv),1.1f,blush);return;
 }
 // The bordered player film is reversible. No card, tax, knowledge or
 // random roll is consumed until the film finishes or Skip is selected.
 skillDuration=length(actionMovie(used));
 // The targeted check first closes the framed view. The lighter's last
 // five cells lie under the outgoing black fade. Don't accelerate the
 // visible cells to compensate; the flame starts when the shot cuts.
 const bool framed=used==Check&&k>=0&&opts.animation&&opts.effects;
 if(framed){
  constexpr float lead=13.f/30.f;
  setPhase(P::Skill,lead+skillDuration-.20f);checkLead=lead;
 }else{
  sound.cinematic(skillEffects[used]);
  setPhase(P::Skill,skillDuration);
 }
}
float Game::trickEffectDuration()const{
 using namespace flips;
 switch(used){
  case Check:return TRICKEFFECT_FIRE_A.duration();
  case Multiply:return TRICKEFFECT_THUNDER_A.duration();
  case Flip:return TRICKEFFECT_SMOKE_A.duration();
  case Smash:return TRICKEFFECT_HAMMER_A.duration();
  case Bell:return TRICKEFFECT_CONFUSE_A.duration();
  default:return 0;
 }
}
int Game::coinFrame()const{
 using namespace flips;
 constexpr Sheet tracks[]={COINFLIP_A_1212_0,COINFLIP_A_1212_1,COINFLIP_A_1212_2,COINFLIP_A_1212_3};
 const auto& coin=tracks[clamp(usedLv-1,0,3)];
 return int(coinTime*coin.rate)%coin.size;
}
bool Game::awaitingSmashChoice()const{
 return d.breakCup&&phase==P::Reveal&&pt<2.35f&&opts.animation;
}
float Game::opponentPickupTime()const{
 // The two hands are chosen in sequence. A broken glass skips the
 // player's pickup entirely, and keeps the wider shot for the shards.
 return handClock()-(d.breakCup?3.35f:1.f);
}
float Game::pickupBlend()const{
 if(phase!=P::Reveal||!opts.animation||d.breakCup)return 1.f;
 // WB_PlayerAnimation moves the original wait cel up by 200 design
 // units (100 display pixels) with a 0.25 s zero-tangent curve.
 return ease((handClock()-.011f)/tableMotion::liftDuration);
}
float Game::pickupCamera()const{
 // The camera follows the raised hand slightly later than the hand cel.
 if(phase!=P::Reveal||!opts.animation||d.breakCup)return 1.f;
 return ease((handClock()-.064f)/.184f);
}
float Game::skillFocus()const{
 if(phase!=P::Skill||!opts.animation||!opts.effects||closingTarget())return 0;
 if(used!=Check)return 1;
 const auto* key=tableMotion::lensCurve;
 float s=skillClock();
 return ease((s-key[0])/(key[1]-key[0]))*ease((key[3]-s)/(key[3]-key[2]));
}
void Game::startSkillEffect(){
 // Each newly revealed drink starts its own rotating material. A
 // second use of Check must leave an earlier circle at its current angle.
 for(int i=0;i<3;i++)if(d.cups[i].known&&!(knownBefore&(1u<<i)))cupLitAt[i]=time;
 // These sounds belong to the glass action, independently of the card film.
 switch(used){
  case Check:sound.se("Trick_Check_Ignite");break;
  case Multiply:sound.se("Trick_DemonBlessing_Effect");break;
  case Smash:sound.se("Trick_Breakthrough_Shatter");break;
  case Flip:sound.se(devilCoin?"Trick_HeavenHell_Spirytus":"Trick_HeavenHell_Water");break;
 }
 if(opts.animation&&opts.effects&&trickEffectDuration()>0){
  setPhase(P::SkillEffect,trickEffectDuration());return;
 }
 // Resolve the very same effect when visual effects are disabled.
 setPhase(P::SkillEffect);nextPhase();
}
void Game::selectGlass(int index){
 if(!d.choose(index,rng))return;
 sound.se("SelectGlass");
 if(d.chosen<d.needed){glass=(index+1)%3;notify(get("PSV_SECOND"),1,mint);return;}
 // The player's choice uses the same nine Select poses as the rival.
 // Allow one 30 Hz input sample for confirmation before removing the cup.
 float bounce=opts.animation&&!d.breakCup?ceilf(flips::GLASS_A_TYPEA_SELECT.duration()*30)/30.f:0;
 setPhase(P::Reveal,2.35f+bounce);
 glass=index;pickLead=bounce;actorFace=1;
}
const char* Game::drinkClip()const{
 return finalToast()?"T_FAM_DRINK_A_TYPEC_02":famMotion(late?FamMotion::DrinkStrong:FamMotion::DrinkWeak).clip;
}
void Game::drinkResponse(){
 if(finalDrinkLine)speak(drinkCues::finalLine,0);
 else dialogueBattle(late?"D-HIGH":"D-LOW");
 reacted=true;
}
void Game::nextPhase(){
 switch(phase){
 case P::Discard:{
  // Confirmation freezes a complete group. Do not remove any card or
  // award coins until the burn ends (or is deliberately skipped).
  int need=d.count-d.handMax;
  if(need<=0||discardCount!=need)break;
  if(pt<burnSound)sound.se("TrickCard_Lost");
  for(int i=d.count-1;i>=0;--i)if(discardMask&(1u<<i))d.drop(i);
  int coins=d.discardBonus()*need;
  int before=profile.coins;
  profile.earn(coins);d.coins+=coins;sound.se("GainCoins");
  if(profile.coins!=before)notify(fmt("+%d",profile.coins-before),1.25f,gold);
  hand=clamp(hand,0,max(0,d.count-1));
  d.turnStart();newTurn();
  break;
 }
 case P::Start:newTurn();break;
 case P::BottlePick:
  if(sel==0){
   if(rackClock()<rackSwapSound)sound.se("BottleChange");
   sel=1;setPhase(P::Bottle);
  }
  else{
   if(rackClock()<rackCoinSound&&profile.coins>rackBalance)sound.se("GainCoins",rackGain(d.turn));
   setPhase(P::Shuffle,shuffleDuration);
  }
  break;
 case P::Shuffle:{
  setPhase(d.count?P::Hand:P::Glass);hand=0;
  if(d.count){handEnter=landing?-1.f/30:0;firstHand=true;}
  if(d.count){
   for(int i=0;i<d.count;i++)if(d.status(profile,run,i)==Usable){hand=i;break;}
  }
  if(!(profile.seenHelp&2)&&!run.challenge){profile.seenHelp|=2;instructions(2);sub=99;}
  break;
 }
 case P::Skill:
  fadeFromSkill=opts.effects&&opts.animation&&pt+.00001f>=phaseLen;
  sound.stopCinematic();
  if(!d.useCard(profile,run,rng,usedAt,target)){sound.se("Error");setPhase(P::Hand);break;}
  hand=clamp(hand,0,max(0,d.count-1));
  forced=(used==DoubleDrink||used==Bell||used==Smash);
  speakAny(string("BATTLE_TRICK_")+trickNames[used]+"_",0);
  if(d.result==IceDeath){finishDuel();break;}
  if(used==Flip){coinTime=0;devilCoin=false;setPhase(P::FlipCoin);break;}
  startSkillEffect();break;
 case P::CoinResult:
  if(!d.settleCoin(profile,devilCoin)){sound.se("Error");setPhase(P::Hand);break;}
  startSkillEffect();break;
 case P::SkillEffect:
  if(used==Smash){
   actorFace=1;setPhase(P::Reveal,4.35f);break;
  }
  if(used==Bell)sound.se(d.stunned>0?"CheersReaction":"Trick_MadnessBell_Fail");
  setPhase(forced||!d.count?P::Glass:P::Hand);
  // A second playable card triggers another camera descent and hand
  // entrance. Preserve the selected card without jumping to the last frame.
  if(phase==P::Hand){firstHand=true;handEnter=0;}
  if(used==Bell)notify(d.stunned>0?get("PSV_TWO"):get("PSV_BELL"),1.8f,d.stunned>0?mint:blush);
  else if(used==Cool)notify(numberText("PSV_LOWER",d.cap),1.6f,mint);
  else if(used==Multiply)notify(numberText("PSV_STRENGTH",usedLv+1),1.4f,mint);
  else if(used==Doping)notify(get("PSV_LIVER"),1.4f,mint);
  else if(d.extraCheck)notify(get("PSV_EXTRA"),1.2f,mint);
  break;
 case P::Reveal:{
  // GA_MainGameState_Cheer tests the two sides independently. Only
  // Femme's glass affects the drink film. Either side can change the reaction.
  late=d.sidePower(2)>=4;
  dialogueBattle("CHEERS");sound.se("CheersReaction");
  // The B light-drink pair has 31 rather than 24 toast frames and
  // 63 rather than 79 drink frames. Keep the same hold after each film.
  // The other takes and the scripted finale have independent timings.
  float seconds=finalToast()?length("T_FAM_CHEERS_A_TYPEC_02"):2.03f;
  if(!late&&!finalToast()&&!strcmp(famMotion(FamMotion::Cheers).clip,"T_FAM_CHEERS_A_TYPEB"))
   seconds+=7.f/24;
  setPhase(P::Cheers,seconds);break;
 }
 case P::Cheers:{
  reacted=false;if(!opts.animation)sound.se("Drinking");
  const char* film=drinkClip();
  const float seconds=!strcmp(film,"T_FAM_DRINK_B_TYPEA_01")?4.53f-16.f/24:4.53f;
  setPhase(P::Drink,max(seconds,length(film)));break;
 }
 case P::Drink:
  if(d.kiss){
   skillDuration=length(actionMovie(Kiss));
   sound.cinematic(skillEffects[Kiss]);
   sound.voice(fmt("BATTLE_TRICK_PUKEYKISS_%03d",kissVariant*10));
   speakTime=0;
   setPhase(P::KissAction,skillDuration);
   break;
  }
  [[fallthrough]];
 case P::KissAction:
  if(d.kiss){sound.stopCinematic();sound.hush();}
  if(!reacted)drinkResponse();
  beforeF=d.femme;beforeP=d.player;beforeEyes=d.drinks;
  // Judge reveals the values in the model. The glass left on the bar
  // keeps its previous label until the table is cleared.
  spareGlass=d.cups[2].side?SpareGlass::None:d.cups[2].known?SpareGlass::Known:SpareGlass::Unknown;
  d.judge(profile,run,rng);damageTime=0;
  reacted=false;setPhase(P::Judge,scoreDuration());
  updateScore();break;
 case P::Judge:
  visualP=float(d.player);visualF=float(d.femme);
  if(d.result!=Continue){finishDuel();break;}
  d.deal(run,rng);
  if(d.drawn)sound.se("Framein");
  setPhase(P::DrawCards,dealDuration());break;
 case P::DrawCards:
  if(d.count>d.handMax){hand=d.count-1;setPhase(P::Discard);}
  else{
   d.turnStart();
   // After dealing, return to the idle camera before the next offer.
   // Preserve the shorter animation setting and immediate rival proposal.
   if(opts.animation&&!d.ruleDue())setPhase(P::Start,37.f/30);
   else newTurn();
  }
  break;
 case P::RulesPick:
  if(!sel){sel=1;setPhase(P::Rules);break;}
  {
   const auto cut=famCut(d.choices[0],d.choices[1]);
   if(const char* fx=famCutSound(cut,run.stage().rank))sound.se(fx);
   setPhase(P::Cutin,flips::FAM_TRICK_TYPE_RULE.duration());
  }
  break;
 case P::Cutin:
  d.acceptRules(profile,rng);d.roll(profile,run,rng);setPhase(P::Bottle);
  sound.se("RackDown");dialogueBattle("BOTTLE");
  break;
 default:break;
 }
}
void Game::finishDuel(){
 outcome=d.result;visualF=float(d.femme);visualP=float(d.player);speakTime=0;sound.hush();
 d.end(profile,run);pendingGrowth=true;
 if(outcome==IceDeath){play(Story::End5);return;}
 saved.last={outcome,battleRound,lifeBefore,d.turn,d.player,d.femme,d.cap,d.fcap,d.xp,d.coins,d.over,d.startLv,d.deltaF};
 checkpoint(PostDuel);
 enterSettlement();
}
void Game::enterSettlement(bool resume){
 coinQueued=false;pendingWinLine.clear();saying.clear();speakTime=speakLength=0;
 keepFragmentPose=false;soloFragment=false;started=false;
 if(outcome==Victory&&!run.challenge&&run.tier==3){
  // CS_Battle_Win can return the two keys, drop only the fragment, or
  // chain both events. All of these precede the usual victory dialogue.
  const bool pair=run.wins>=3&&!run.promise;
  const bool fragment=run.wonWithKiss&&!(run.keys&4);
  if(pair||fragment){
   if(pair)run.prepareVisit(rng,profile,false,d.over);
   play(fragment?Story::Fragment:Story::ReturnKeys);
   return;
  }
  keepFragmentPose=resume&&run.wonWithKiss&&(run.keys&4);
 }
 // The original goes straight from the judgement camera to the
 // victory reaction. A black fade at that cut hides the first poses.
 setScreen(Screen::Result,!resume&&outcome==Victory?0.f:.22f);
 if(outcome==Victory){
  if(!resume){
   sound.se("me002");
   coinQueued=d.reward>0&&profile.coins>d.rewardStart;
   if(!firstVictory()&&!(d.over&&finalMotion()))pendingWinLine=battleVoice("WIN",decor);
  }
  if(sound.readerReady){
   sound.prepare(pendingWinLine);
   if(run.challenge?battleRound!=99:(run.tier!=4||run.wins<3)){
    // Predict only after the win call has used its random choice. The
    // real dialogue still draws from the untouched stream in play().
    Random future=decor;
    sound.prepare("bgm130");
    if(firstVictory())sound.prepare("EVE_010_000");
    else if(!run.challenge&&d.over&&run.tier>=2)sound.prepare("EVE_080_000");
    else sound.prepare(words.randomLine("BAR_F_START000_PHASE000_",future));
   }
  }
 }
 if(resume)return;
 if(outcome==Victory){
  advanceWinSound();
  if(d.over&&finalMotion()&&opts.animation)sound.se("LEVEL4_OVERKILL_PUKE_SE");
 }
 if(outcome==Defeat){if(lifeBefore>0&&!opts.animation)sound.se("ExtinguishLife");sound.se("me004");}
 if(outcome==Draw){sound.se("me004");speakAny("BATTLE_DRAW_");}
}
void Game::advanceWinSound(){
 if(outcome!=Victory)return;
 // The score transaction already happened before the cut. Only issue
 // the sound on actual positive movement, once per visible payout.
 const float age=t-payoutDelay();
 if(coinQueued&&(!opts.animation||age>=awardTick)){
  coinQueued=false;sound.se("GainCoins");
 }
 // Ordinary victory dialogue follows the wallet. In an overkill the
 // voice starts with the animation and only its caption is delayed.
 if(!pendingWinLine.empty()&&(!opts.animation||d.over||age>=awardTick+.10f)){
  speak(pendingWinLine,0);
  pendingWinLine.clear();
 }
}
void Game::afterDuel(){
 using S=Story;
 if(outcome==Draw){beginDuel();return;}
 if(outcome==Defeat){
  if(lifeBefore==0){play(S::End0);return;}
  run.prepareVisit(rng,profile,true,d.player>=d.cap+10);play(S::Loss);return;
 }
 if(run.challenge&&battleRound==99){play(S::End10);return;}
 if(!run.challenge&&run.tier==4&&run.wins>=3){checkpoint(LastChoice);play(S::Finale);return;}
 run.prepareVisit(rng,profile,false,d.over);
 if(firstVictory()){
  // The dialogue starts over the existing payout UI, so keep its age
  // separate from the elapsed time of the first words.
  float paid=t;
  run.firstWin=1;play(S::FirstWin);storyTime=paid;
 }
 else play(S::Win);
}
int Game::tapCard(const Input&in)const{
 if(in.ty<(phase==P::Discard?302:342)||in.ty>=536||!d.count)return -1;
 if(in.ty<347&&phase!=P::Discard)return -1;
 int best=-1;float dx=60;
 for(int i=0;i<d.count;i++){
  float x=cardX(i),v=fabsf(x-in.tx);if(v<dx){best=i;dx=v;}
 }
 return best;
}
float Game::cardX(int i)const{
 if(phase==P::Discard&&d.count==3){
  constexpr float spread[]={295.5f,409.f,508.f};
  return spread[clamp(i,0,2)];
 }
 if(d.count==2)return 350.f+115.f*i;
 float width=min(112.f,547.f/max(1,d.count-1));
 return 405.f+(i-(d.count-1)*.5f)*width;
}
int Game::tapGlass(const Input&in)const{
 int gap=phase==P::Glass?146:phase==P::Target?99:108;
 int top=phase==P::Glass?216:phase==P::Target?323:139;
 int end=phase==P::Glass?435:phase==P::Target?469:300;
 if(in.ty<top||in.ty>end)return -1;
 for(int i=0;i<3;i++)if(abs(in.tx-480-(i-1)*gap)<=gap/2)return i;
 return -1;
}
void Game::updateBattle(const Input&in){
 if(screen==Screen::Result){
  advanceWinSound();
  if(t>.25f&&(in.hit(Ok|Back|Select)||in.tx>=0)){
   if(t<resultLead())t=resultLead();
   else afterDuel();
  }else{
   float pause=outcome==Victory&&firstVictory()&&opts.animation?itemLayout::firstGreeting:.85f;
   if(t>resultLead()+pause)afterDuel();
  }
  return;
 }
 const float beforePhase=pt;
 stageTime+=dt;pt+=dt;damageTime+=dt;
 if(phase==P::Discard){
  duelRaise=clamp(duelRaise+(duelReady?dt:-dt)/choice::focus,0.f,1.f);
  if(discarding()){
   if(pt>=.29f&&beforePhase<.29f)sound.se("ClickRightHand2");
   if(pt>=burnSound&&beforePhase<burnSound)sound.se("TrickCard_Lost");
   if(pt+.00001f>=phaseLen||(pt>.09f&&(in.hit(Ok|Back|Square)||in.tx>=0))||
      ((in.held&R)&&pt>.2f))nextPhase();
   return;
  }
 }
 if(phase==P::Skill&&checkLead>0&&pt>=.30f&&pt-dt<.30f)sound.cinematic(skillEffects[used]);
 if(phase==P::Hand){
  handEnter+=dt;
  duelRaise=clamp(duelRaise+(duelReady?dt:-dt)/choice::focus,0.f,1.f);
  // Moving the focus early must not cut the camera travel short.
  // A command still completes immediately, including direct touch.
  if(in.hit(Ok|Square|Tri|Up|Back)||in.tx>=0)handEnter=1;
 }
 if(phase==P::Glass&&duelLead>0){
  if(pt>=.29f&&pt-dt<.29f)sound.se("ClickRightHand2");
  // Keep the command live while the hand is moving. A second press skips
  // the remainder of the gesture and applies to the glass on the same tick.
  if(pt<duelLead+.41f&&(in.hit(Ok|Back|Square|Tri|Select|Left|Right|L|R|Down)||in.tx>=0))
   pt=duelLead+.5f;
 }
 if(phase==P::Reveal&&opts.animation){
  float picked=opponentPickupTime();
  if(picked>=0&&picked<dt)sound.se("SelectGlass");
 }
 if(phase==P::Drink&&opts.animation){
  // The glass reaches the mouth before the drinking sound. A second
  // player drink has its own sound, delayed by the authored 0.30 s.
  if(pt>=.30f&&pt-dt<.30f)sound.se("Drinking");
  if(d.needed>1&&pt>=.60f&&pt-dt<.60f)sound.se("Drinking");
 }
 if(phase==P::Drink&&!reacted&&!d.kiss&&pt>=drinkVoiceAt)drinkResponse();
 if(phase==P::DrawCards&&d.drawn){
  float clock=dealClock(),prev=clock-dt*dealDuration()/phaseLen;
  if(clock>=.55f&&prev<.55f)sound.se("TakeTrickCard");
  if(clock>=1.4f&&prev<1.4f)sound.se("TrickCardServe");
 }
 if(phase==P::BottlePick){
  float sec=rackClock(),prev=beforePhase*(sel==0?rackChange:rackKeep)/max(.01f,phaseLen);
  if(sel&&sec>=.28f&&prev<.28f)sound.se("ClickRightHand2");
  if(sel&&sec>=rackCoinSound&&prev<rackCoinSound&&profile.coins>rackBalance)sound.se("GainCoins",rackGain(d.turn));
  // The replacement clinks only when the new bottles drop into view.
  if(!sel&&sec>=rackSwapSound&&prev<rackSwapSound)sound.se("BottleChange");
  float voice=sel?.857f:.065f;
  if(sec>=voice&&prev<voice)dialogueBattle(sel?"B-CONFIRM":"B-CANCEL");
 }
 if(phase==P::Shuffle||(landing&&pt<.4f)){
  // Carry the third landing into play. A skipped shuffle has no tail.
  const float sec=shuffleClock();
  const float prev=landing?shuffleDuration+beforePhase:shuffleDuration*beforePhase/max(.01f,phaseLen);
  auto hit=[&](float at,int volume){
   if(sec+.00001f>=at&&prev+.00001f<at)sound.se("PutGlass",volume);
  };
  // Tray at 1.216 s, then impacts around 2.53, 2.60 and 3.00 s
  // after acceptance. The moving part of the shuffle is authored at 60 Hz.
  // The tray attack is about 9.4 dB above one glass in the recordings.
  // Leave a little headroom for simultaneous speech and full-volume playback.
  hit(7.f/60,268);
  if(opts.animation){
   for(int frame:{39,43,67})hit(shuffleLead+frame/60.f,100);
  }else hit(shuffleDuration-.01f,100);
 }
 bool lowered=(phase==P::Hand||phase==P::Discard);
 float want=lowered?1.f:0.f;
 camTilt=mix(camTilt,want,min(1.f,dt*(opts.effects?9:30)));
 if(fabsf(camTilt-want)<.001f)camTilt=want;
 if(phase==P::Hand)camTilt=seatTilt();
 if(phase==P::DrawCards&&d.drawn){
  float at=dealClock();
  camTilt=ease((at-.06f)/.52f)*(1-dealExit());
 }
 if(phase==P::Judge)updateScore();
 else{
  visualP=mix(visualP,float(d.player),min(1.f,dt*7));
  visualF=mix(visualF,float(d.femme),min(1.f,dt*7));
 }
 bool choosing=phase==P::Bottle||phase==P::Rules;
 bool inset=phase==P::Hand;
 bool playable=choosing||inset||phase==P::Glass;
 if(playable&&in.tap(inset?78:18,inset?72:5,81,47)){pause();return;}
 if((inset&&in.tap(711,235,201,57))||(phase==P::Glass&&in.tap(783,281,177,57))){
  overlay(Layer::Status);sound.se("OpenInfoPanel");return;
 }
 if(phase==P::Bottle&&in.tap(676,349,45,43)){instructions(1);sub=99;return;}
 if(phase==P::Rules&&(d.choices[1]?(in.tap(676,224,45,43)||in.tap(676,346,45,43)):in.tap(676,344,45,43))){
  instructions(4);sub=99;return;
 }
 if(choosing&&in.tap(887,96,43,41)){instructions(0);sub=99;return;}
 if(choosing&&in.tap(178,184,42,42)){instructions(3);sub=99;return;}
 if(inset&&d.count&&in.tap(677,388,45,77)){instructions(2);sub=99;return;}
 if(d.rules[0]&&playable){
  for(int i=0;i<2&&d.rules[i];++i)if(in.tap(choosing?220:275,(choosing?28:82)+i*40,44,40)){
   instructions(4);sub=99;return;
  }
 }
 if(choosing&&(in.hit(Up)||in.tap(778,239,182,50))){
  overlay(Layer::Inspect,clamp(hand,0,max(0,d.count-1)));sound.se("OpenInfoPanel");return;
 }
 if(confirmingBottle()&&bareRack()){
  // A transient hover during the snap must end automatically. Nothing
  // here can hold the state machine, spend again or reshuffle the drinks.
  if(bottleFocus>=0)boardFlip=1.f;
  bottleFocus=-1;
  boardFlip=min(boardFlip,1.f-sat((rackClock()-.860f)/choice::turn));
 }
 if(phase==P::Bottle||(confirmingBottle()&&!bareRack())){
  // BP_Board rotates over 0.25 seconds on PC. Down and front touch
  // substitute for pointing the mouse at a suspended bottle.
  const float step=dt/choice::turn;
  boardFlip=clamp(boardFlip+(bottleFocus>=0?step:-step),0.f,1.f);
  int hit=-1;
  for(int i=0;i<3;i++)if(in.tap(392+59*i,123,59,207))hit=i;
  bool toggle=in.hit(Down)||in.tap(640,160,139,184);
  if(hit>=0||toggle){
   const int old=bottleFocus;
   bottleFocus=hit>=0?(bottleFocus==hit?-1:hit):bottleFocus<0?boardIndex:-1;
   if(bottleFocus>=0){
    boardIndex=bottleFocus;bounceRack(bottleFocus);
    if(old<0){
     if(phase==P::Bottle&&d.changes&&pt+rackChange<rejectRest&&opts.animation)inspectAfterSwap=true;
     // A tap on the newly lowered shelf starts at the front. During
     // the snap the cursor can enter partway through a rendered tick.
     boardFlip=confirmingBottle()?.5f*step:hit>=0&&!d.changes?(pt<.25f?0.f:.42f*step):step;
    }else{
     // Re-entering over a different bottle restarts the same forward
     // rotation. The previous back must not inherit the new name.
     boardFlip=.92f*step;
    }
   }
   if(bottleFocus<0)boardFlip=1.f-.5f*step;
   if(bottleFocus<0&&inspectAfterSwap)inspectAfterSwap=false;
   sound.se(old>=0&&bottleFocus>=0?"FocusButton":"RotateBoard");
   return;
  }
  if(bottleFocus>=0){
   int dir=in.horizontal()+int(in.hit(R))-int(in.hit(L));
   if(dir){
    boardFlip=step;
    bottleFocus=boardIndex=cycle(bottleFocus,dir,3);bounceRack(bottleFocus);sound.se("FocusButton");return;
   }
   if(in.hit(Ok|Back|Square)||in.ty>=300){
    bottleFocus=-1;boardFlip=1;
    if(inspectAfterSwap)inspectAfterSwap=false;
    sound.se("RotateBoard");return;
   }
   if(phase==P::Bottle&&!in.hit(Up|Tri|Select)&&in.tx<0)return;
  }
 }
 if(in.hit(Tri)){overlay(Layer::Status);sound.se("OpenInfoPanel");return;}
 if(in.hit(Select)){tab=0;page=0;overlay(Layer::Book);return;}
 if(phaseLen>0){
  // The committed glass selection through the last score tick is
  // one uninterrupted sequence. Let sound cues, reaction and scoring
  // run above, but never feed a tap or fast-forward into nextPhase.
  if(phase==P::Reveal||phase==P::Cheers||phase==P::Drink||phase==P::KissAction||phase==P::Judge){
   if(pt+.00001f>=phaseLen)nextPhase();
   return;
  }
  if(phase==P::Skill&&(in.hit(Back)||in.tap(750,419,121,47))){
   sound.stopCinematic();sound.se("CancelSelected");hand=usedAt;
   if(target>=0){glass=target;setPhase(P::Target);}else setPhase(P::Hand);
   return;
  }
  bool tap=phase==P::Skill?in.tap(628,419,122,47):in.tx>=0;
  bool skip=(in.hit(Ok|Back)||tap)&&pt>.09f;
  bool fast=(in.held&R)&&pt>.2f;
  // A tap after the face is shown dismisses the hand with the original
  // short frame exit. Never re-deal, jump to a new turn, or consume two
  // commands on the same press. Fast-forward still jumps immediately.
  if(skip&&!fast&&phase==P::DrawCards&&opts.animation&&opts.effects&&d.drawn&&pt>=1.40f&&pt+.00001f<phaseLen){
   pt=max(pt,phaseLen-tableMotion::closeDuration);
   return;
  }
  if(pt+.00001f>=phaseLen||skip||fast)nextPhase();
  return;
 }
 // Selection starts a new dialogue cue. A previous idle line must not
 // keep playing through it. The separate wait in the hand script is .5 s.
 if(lastVoice!=int(phase)){
  if(phase==P::Hand&&pt+.00001f>=battleLines::cardDelay){dialogueBattle("D-TRICK");lastVoice=int(phase);}
  if(phase==P::Glass&&pt+.00001f>=(duelLead>0?.85f:.10f)){dialogueBattle("B-CHOICE");lastVoice=int(phase);}
  if(phase==P::Bottle&&pt>12.f&&speakTime<=0){dialogueBattle("BOTTLE");lastVoice=int(phase);}
 }
 if(phase==P::Bottle||phase==P::Rules){
  // First show the proposal before a press can spend coins or accept it.
  if(ruleIntro()&&(in.hit(Ok|Square|Left|Right|L|R)||in.ty>=294)){pt=.52f;return;}
  bool change=in.hit(Left|Right|L|R);
  if(change){
   sel=in.hit(Left|L)?0:1;sound.se("FocusHand",78);focusTime=0;
  }
  if(in.hit(Square))sel=0;
  bool tapL=in.tap(0,294,239,250),tapR=in.tap(725,294,235,250);
  if(tapL||tapR)sel=tapR?1:0;
  if(in.hit(Ok|Square)||tapL||tapR){
   sound.se("ClickHand");
   if(phase==P::Bottle){acceptDrink();return;}
   if(sel==0){
    int cost=d.ruleCost(run);
    if(!profile.pay(cost)){notify(get("PSV_NO_COINS"),1.45f,blush);sound.se("Error");return;}
    d.spent+=cost;d.ruleChanges++;d.rollRules(run,rng);sound.se("LoseCoins");
    speakAny(d.choices[1]?"BATTLE_F-TRICK_COMBO_":string("BATTLE_F-TRICK_")+ruleNames[d.choices[0]]+"_");
   }
   setPhase(P::RulesPick,sel?1.64f:rackChange);
  }
  if(in.hit(Back))instructions(phase==P::Rules?4:1);
  return;
 }
 if(phase==P::Hand||phase==P::Discard){
  int h=tapCard(in);bool use=in.hit(Ok);
  if(phase==P::Hand&&in.hit(Down)){
   duelReady=!duelReady;focusTime=0;sound.se("FocusHand",78);return;
  }
  if(h>=0){use=h==hand&&!duelReady;hand=h;duelReady=false;focusTime=0;}
  int delta=in.horizontal()+int(in.hit(R))-int(in.hit(L));
  if(delta){duelReady=false;hand=cycle(hand,delta,d.count);sound.se("FocusButton",68);focusTime=0;}
  if(phase==P::Discard){
   int need=d.count-d.handMax;
   bool right=in.tap(732,351,228,175);
   bool ready=need>0&&discardCount==need;
   if(in.hit(Down|Up)){
    if(!ready){sound.se("Error");return;}
    duelReady=in.hit(Down)&&!duelReady;
    sound.se("FocusHand",78);focusTime=0;return;
   }
   bool confirm=right||in.hit(Square)||(use&&in.hit(Ok)&&ready&&(duelReady||(discardMask&(1u<<hand))));
   if(confirm){
    if(!ready){sound.se("Error");return;}
    duelReady=true;pt=0;phaseLen=burnEnd;
    if(!opts.animation)nextPhase();
    else{
     sound.se("ClickHand");
     sound.prepare("ClickRightHand2");sound.prepare("TrickCard_Lost");
    }
   }else if(use||h>=0||in.hit(Back)){
    u32 bit=1u<<hand;
    if(in.hit(Back)){discardCount=0;discardMask=0;duelReady=false;}
    else if(discardMask&bit){discardMask^=bit;--discardCount;}
    else if(discardCount<need){discardMask|=bit;++discardCount;}
    else{sound.se("Error");return;}
    sound.se("CheckButton");
   }
   return;
  }
  int g=tapGlass(in);
  if(g>=0||(duelReady&&use)||in.hit(Square|Up|Back)||in.tap(766,318,194,225)){
   setPhase(P::Glass);
   if(g>=0)glass=g;
   else if(opts.animation)duelLead=1.f;
   sound.se(duelLead?"ClickHand":"FocusGlass");return;
  }
  if(use)selectTrick(hand);
  return;
 }
 if(phase==P::Target||phase==P::Glass){
  if(in.hit(Back|Square|Down)||(phase==P::Target&&in.tap(742,407,142,67))){
   if(phase==P::Target||(!forced&&!d.chosen&&d.count)){
    setPhase(P::Hand);sound.se("CancelSelected");return;
   }
   if(d.chosen>0&&d.needed==2){
    d.chosen=0;for(auto&c:d.cups)c.side=0;sound.se("CancelSelected");return;
   }
  }
  int g=tapGlass(in);
  int delta=in.horizontal()+int(in.hit(R))-int(in.hit(L));
  if(delta){
   for(int i=0;i<3;i++){glass=cycle(glass,delta,3);if(!d.cups[glass].side)break;}
   sound.se("FocusGlass",65);focusTime=0;
  }
  if(g>=0)glass=g;
  if(in.hit(Ok)||g>=0){
   if(phase==P::Glass){selectGlass(glass);return;}
   if(used==Check&&d.cups[glass].known){sound.se("Error");notify(get("PSV_KNOWN"));return;}
   activate(usedAt,glass);
  }
  return;
 }
 if(phase==P::FlipCoin){
  // Commit the face the player actually saw, before advancing to the next tick.
  if(in.hit(Ok)||in.tx>=0){
   const int frame=coinFrame();
   devilCoin=frame>=5&&frame<14;
   sound.se("Cointoss_Decided");setPhase(P::CoinResult,1.92f);
  }else coinTime=fmodf(coinTime+dt,9.f);
 }
}
}

