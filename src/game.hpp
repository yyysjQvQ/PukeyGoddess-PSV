#pragma once
#include "render.hpp"
#include "audio.hpp"
#include "store.hpp"
#include "battle_load.hpp"
#include "reactions.inc"
#include "choice_motion.inc"
namespace pg {
enum class Screen:int{Notice,Logo,Title,Difficulty,Opening,Script,Explore,Bar,Soul,Memo,Battle,Result,Ending,Credits,Disclaimer};
enum class Layer:int{None,Pause,Settings,Book,Guide,Confirm,Jump,Status,Backlog,Inspect,Challenge,Link,ItemRead};
enum class Prompt:int{Quit,Overwrite,Challenge,ReturnTitle,Skip,Reset,Door,Rest,Documents,Finish,Restart,Unsaved};
float bottleHeight(int id);
enum class Phase:int{Start,Bottle,BottlePick,Shuffle,Hand,Target,FlipCoin,Skill,Glass,Reveal,Cheers,Drink,Judge,DrawCards,Discard,Cutin,Rules,RulesPick,KissAction,SkillEffect,CoinResult};
enum class Story:int{
 Intro,Meet,Accept,Refuse,FirstWin,Win,Loss,SilverSoul,GoldSoul,KeyYes,KeyNo,GoldYes,GoldNo,Break,Room,UnlockLust,Secret,Fragment,Escape,Seal,Memory,Resolve,Reckon,Finale,FinalClose,FinalStay,
 Picture1,Picture2,Picture3,DrinkTogether,FirstChallenge,ToBar,WelcomeBack,ToToilet,Confront,OpeningDoor,ContinueBattle,AcquireSoul,ReturnKeys,LeaveRoom,ExitEpilogue,AtDoor,RestReady,RestLater,ChallengeEpilogue,
 End0,End1,End2,End3,End4,End5,End6,End7,End8,End9,End10
};
enum class Place:int{None,Femme,Door,Toilet,Bar,Room,Return,Picture,Glass,Note,Rabbit,Gramophone,Diary,Lover,Mirror,FirstSoul,Notebook,KeyItem};
struct Point{
 Place kind=Place::None;
 Vec world{};float x=0,y=0,yaw=0,dist=0,sx=0,sy=0,zoom=0,rank=0;
 int id=-1,slot=-1,owner=0;
 string name;
};
struct Cue{
 string text,view,effect,music;
 int actor=0;
 float duration=0;
 vector<string> answers;
};
struct Game{
 Paint p;
 BattleLoad battleLoad;
 string battleClip; // Render scratch. Reuse storage between idle frames.
 bool monitorSelection()const{
  return screen==Screen::Battle&&layer==Layer::None&&transition<=0&&!loadPending&&
    opts.fpsLimit==60&&opts.effects&&device.quality==Quality::Fast&&
    (phase==Phase::Bottle||phase==Phase::Hand||phase==Phase::Glass||
     phase==Phase::Target||phase==Phase::Discard||phase==Phase::Skill||
     phase==Phase::SkillEffect||phase==Phase::FlipCoin||phase==Phase::CoinResult||
     (phase==Phase::Reveal&&!d.breakCup));
 }
 float battleDose()const{return float(d.player)/max(1,d.cap);}
 // Once an interactive camera settles, it can reuse the lit room,
 // liquid, lamps and idle prop layers together. Keep the 30 Hz path,
 // pause screens, dialogue, transitions and disabled effects independent.
 bool syncAtmosphere()const{return monitorSelection();}
 // The candle sheet holds each unique picture for two 24 Hz cels.
 // Once the rack arrives, sample each distinct candle picture behind
 // it as we already do behind a settled fan. Keep the simple rack's
 // entrance, camera tilt and films at full cadence under normal load.
 // The camera path, input, portrait, lips, cards, score levels and focus
 // changes always use their own clocks.
 float lampRate()const{
  if(!syncAtmosphere())return 24.f;
  const bool fan=phase==Phase::Hand&&seatTilt()==1.f;
  const bool rack=phase==Phase::Bottle&&(pt>=choice::travel||run.look!=0||battleDose()>.5f);
  // The hand starts before the lens. Require both endpoints to
  // coincide. Never step the animated camera or the actual cup.
  const bool cups=(phase==Phase::Glass&&intoGlass()==1.f)||
     (phase==Phase::Reveal&&((pickupCamera()==0.f&&pickupBlend()==0.f)||
                              (pickupCamera()==1.f&&pickupBlend()==1.f)));
  return (battleLoad.reduced&&phase!=Phase::Reveal)||fan||rack||cups?12.f:24.f;
 }
 float lampClock()const{
  const float rate=lampRate();
  return floorf(time*rate)*(1.f/rate);
 }
 float atmosphereClock()const{return syncAtmosphere()?lampClock():time;}
 // Only valid clips from the currently loaded bank. A held story
 // illustration can ask for its ending time every display frame.
 std::unordered_map<u32,float> clipTimes;
 Sound sound;
 Texts words;
 Storage disk;
 DevicePrefs device;
 enum class SettingsPanel {Main,Bindings,LanguageList};
 SettingsPanel panel=SettingsPanel::Main;
 int cursor=0;
 float bindingTime=0;
 bool waitForRelease=false,deviceDirty=false;
 void mapInput(Input&,Repeat&,float);
 void updateSettings(const Input&);
 void settingsPage(const Input&);
 void drawSettingsPage();
 bool changeLanguage(Language);
 void saveDevice();
 void padReset();
 string keyName(u32 action)const;
 string numberText(const char* key,int number);
 string controlsText(const char* key);
 // Presentation state is not part of the on-disk Record. Every ID
 // can enter the queue only once between a load and a confirmed reset.
 struct AwardFeed{
  u32 seen[2]{};
  u8 queue[AchievementCount]{};
  int next=0,end=0;
  float elapsed=0;
  int active()const{return next<end?queue[next]:0;}
  static constexpr float seconds=2.65f;
 } awards;
 void restoreAchievements();
 void updateAchievements();
 bool canShowAward()const;
 void drawAward();
 void medal(bool unlocked,float x,float y,float size,float opacity=1);
 void drawAchievements();
 void selectAchievement(const Input&);
 void advanceFrame(const Input&,float);
 Save saved;
 Record live;
 Record& record=live;
 Profile& profile=live.profile;
 Run& run=live.run;
 Visit& visit=live.run.visit;
 Random& rng=live.rng;
 Options& opts=saved.settings;
 int loadedCap=60;
 Duel d;
 Random decor;
 Camera camera;
 bool keyHints=true,priorHints=true;
 bool running=true,testing=false,initialized=false,loadPending=false;
 float time=0,t=0,lt=0,pt=0,dt=0,transition=0,saveInd=0,fps=0;
 int frame=0,menu=0,row=0,sub=0,tab=0,page=0,sel=0,option=0,which=0;
 int soulId=-1,field=-1,choice=0,readId=0,talkId=0,ending=-1,endingRetry=0;
 // Transient UI only. Progress and payment are committed before any cue.
 int acquiredRank=1,beforeSoul[4]{},pauseSoul=-1;
 int introBattle=0,battleRound=1,outcome=0;
 float speakTime=0,speakLength=0,lipElapsed=0,tipTime=0,focusTime=0;
 string saying,sayingKey,tip,topic,backdrop;
 float revealRate=1;
 void timeText();
 int barFace=3;
 bool lateBarTalk()const{return run.challenge?run.stage().rank>=4:run.tier==4;}
 u32 tipColor=paper;
 Screen screen=Screen::Notice;
 Layer layer=Layer::None,previous=Layer::None;
 Prompt prompt=Prompt::Quit;
 Phase phase=Phase::Start;
 Story story=Story::Intro;
 vector<Cue> lines;
 vector<string> history;
 vector<string> credits;
 Bytes nav;
 vector<Point> points;
 int gallery=-1,galleryShown=-1,bookDetail=-1;
 unsigned unreadNotes=0,newTricks=0;
 void unlockMemo(int id);
 bool cleanView=false,difficultyFocus=false,suggestSkip=false,challengeEpilogue=false,leaving=false;
 float openingLead=0,opLength=0,exitDelay=0,menuVoiceTime=0;
 string menuVoice;
 void menuSpeak(const char* type,int count);
 Vec rabbitOrigin{};
 bool rabbitEffect=false;
 int current=0,response=0,near=-1,hover=-1,lookAt=-1,heading=0;
 float titleTime=0,viewTime=0,cueTime=0,voiceLen=0,textTimer=0,scroll=0;
 float walked=0,stride=0,foot=0,lookPitch=0,lookYaw=0,storyTime=0;
 bool fully=false,frozen=false,started=false,touchChoice=false,endingCredit=false;
 // A return to the bar has already displayed the last battle's payout.
 // The final battle instead replays its counter on WB_GameOver.
 bool pendingGrowth=false,endingSaved=false,saveTip=false;
 float endAction=-1.f,endFocus[2]{},saveSpan=1.35f;
 int hand=0,glass=1,used=0,usedLv=1,usedAt=0,target=-1,actorFace=1,lastVoice=-1;
 float phaseLen=0,skillDuration=0,coinTime=0,camTilt=0,stageTime=0,damageTime=0,visualP=0,visualF=0;
 // Keep the hand film on its original 24 Hz clock. Only the transition
 // into and out of the film consumes part of the target selection.
 float checkLead=0,duelLead=0,handEnter=0,duelRaise=0;
 bool firstHand=false,duelReady=false,returningHand=false,landing=false;
 float seatTilt(float ahead=0.f)const{return phase==Phase::Hand&&opts.animation&&opts.effects?ease((handEnter+(returningHand?-.052f:.015f)+ahead)/.495f):1.f;}
 float handIn()const{return phase==Phase::Hand&&opts.animation&&opts.effects?ease((handEnter+.03f)/.50f):1.f;}
 bool fadeFromSkill=false;
 float skillClock()const{return opts.animation?pt-checkLead:pt*skillDuration/max(.05f,phaseLen);}
 bool closingTarget()const{return phase==Phase::Skill&&pt<checkLead;}
 bool snapping()const{return phase==Phase::Glass&&duelLead>0&&pt<duelLead;}
 float intoGlass()const{
  if(phase!=Phase::Glass||!opts.animation)return 1;
  if(!opts.effects)return snapping()?0.f:1.f;
  return duelLead>0?ease((pt-duelLead+.12f)/.425f):ease((pt-.04f)/.46f);
 }
 int kissVariant=0;
 int discardCount=0,inspectReturn=-1;
 // Relative to ClickHand, the ignition sound starts two 30 Hz
 // frames before the first visible flame. One threshold covers skipping.
 static constexpr float burnSound=25.f/30.f,burnStart=.90f,burnSpan=.65f,burnEnd=burnStart+burnSpan+.20f;
 bool discarding()const{return phase==Phase::Discard&&phaseLen>0;}
 bool inspectBack=false;
 float inspectAge=0,inspectFrame=0,inspectRaise=0;
 void drawInspectFrame();
 void drawRackLight(float rise);
 u32 discardMask=0;
 bool devilCoin=false,late=false,showInfo=false,forced=false,reacted=false;
 unsigned knownBefore=0;
 float cupLitAt[3]{};
 int beforeMultiply=0;
 // A target action first clears the hand, then cuts to the glasses.
 static constexpr float cardExit=.15f,targetCut=.60f;
 int rejectedCard=-1;
 float rejectedAt=0;
 float rejectionOffset(int i)const{
  if(!opts.animation||i!=rejectedCard||phase!=Phase::Hand)return 0;
  float t=pt-rejectedAt;
  if(t<0||t>=choice::errorDuration)return 0;
  return choice::errorDepth*(t<choice::errorPeak?ease(t/choice::errorPeak):
      1.f-ease((t-choice::errorPeak)/(choice::errorDuration-choice::errorPeak)));
 }
 float cardRelease=0;
 bool leavingHand()const{return phase==Phase::Target&&target<0&&opts.animation&&opts.effects&&pt<targetCut;}
 int lifeBefore=0,prevEndings=0,endingFrom=0;
 u32 flash=0,held=0;
 bool init(bool output,bool test=false);
 void close();
 void step(const Input& input,float seconds);
 void render();
 void setScreen(Screen s,float fade=.22f);
 void overlay(Layer v,int index=0);
 void confirm(Prompt q);
 void acceptPrompt();
 void notify(const string& s,float sec=1.8f,u32 c=paper);
 void sounds();
 void title();
 void newGame(bool challenge,bool hard);
 void resume(bool retry=false);
 void checkpoint(int id,bool write=true);
 bool save();
 void journalNotice();
 void reportSaveFailure();
 void dismissSaveFailure();
 void mergeProgress();
 void updateMenu(const Input&);
 void drawMenu();
 Font noticeFont;
 void enterDisclaimer();
 void releaseDisclaimer();
 void drawDisclaimer();
 void drawTitle(float clock,bool departing=false);
 bool shortPrompt()const;
 void drawShortPrompt();
 bool challengeVisible()const{return profile.endings!=0||saved.hasRun(true);}
 void showStats(const Profile&,bool hard,bool difficulty,float x,float y);
 void drawPause();
 void menuHeading(const string& label);
 void menuPanel(float y,float height);
 bool pauseSoulInput(const Input&);
 void drawPauseSouls();
 void updateLayer(const Input&);
 void drawLayer();
 void pause();
 void instructions(int n=0);
 void drawGuide();
 void drawStatus();
 void drawInspection();
 bool inspectingHidden(int at)const{return at>=0&&at<d.count&&d.has(Blind)&&d.cards[at].id<Liver;}
 int bookRequirement(int card,int level)const;
 void drawCollection();
 void trickPlate(int card,int rank,float top,bool marked=false,bool known=true);
 bool trickUnlocked(int id)const;
 void drawTrickGrid(int at,bool received);
 void drawNotes();
 void memoBox(int id);
 bool useCatalog(const Input&);
 bool receivedCard()const;
 void drawTrickInfo(int card);
 void drawBacklog();
 void updateBacklog(const Input&);
 void drawSettings();
 void showCredits(bool creditsForEnd=false);
 void bgm(bool encounter);
 void speak(const string& key,float minimum=2);
 void speakAny(const string& prefix,float minimum=2);
 // The game thread can look up several long label IDs per draw. Only
 // the lookup key reuses scratch storage. Returned text always belongs
 // to the current language dictionary, independent of the next lookup.
 string labelKey;
 const string& get(const char* k){labelKey.assign(k);return words.get(labelKey);}
 const string& get(const string& k){return words.get(k);}
 string drinkName(int id){return get(fmt("SYS_02BOT_%d_00",id*10));}
 string cardText(int id,int level,int detail=0);
 string ruleText(int id,int detail=0){return id?get(fmt("SYS_01RUL_%02d_%02d",id,detail)):"";}
 string memoText(int id,bool body){return get(fmt(id<16?"SYS_MEMO_%03d_%s":"SYS_DIALOGUE_FEMMEART_%02d_%s",id<16?id*10:id-15,body?"TEXT":"TITLE"));}
 bool noteSeen(int id)const{
  // Also recognise completed paintings in saves made before the three
  // separate DA_Tips flags were recorded.
  return (profile.memos&(1<<id))||(id>=16&&((profile.endings&(1<<6))||(!run.challenge&&run.paintings>=id-15)));
 }
 bool paintingHint()const{return !run.challenge&&!(profile.endings&(1<<6));}
 string endName(int n){return get(fmt("END_%03d",n*10));}
 string btn(bool yes=true)const{return keyName(yes?Ok:Back);}
 bool menuInput(const Input&,int&index,int n,float x,float y,float w,float gap,bool horizontal=false);
 void label(const string&,float x,float y,float sz,u32 c=white,int align=1,float width=0,bool serif=false);
 void button(const string&,float cx,float cy,float w,float h,bool selected,bool on=true,float sz=20);
 void buttons(const vector<string>&,int index,float cx,float y,float w,float gap,int disabled=-1);
 void titleStrip(const string&,float cx,float y,float w,u32 color=pink,int sz=22);
 void box(float x,float y,float w,float h,bool large=false);
 int padIndex(u32 action)const;
 u32 palmKey(int side)const;
 void padMark(u32 action,float cx,float cy,float size=27,float opacity=1);
 void setupMarks();
 Tex padAtlas;
 void guide(const string& s,bool top=false);
 enum class NumberArt{Single,Array,Widget,Glass};
 void numbers(int n,float cx,float cy,float h,u32 tint=white,bool focus=false,NumberArt art=NumberArt::Single,float angle=0);
 void cash(int number,float x=17,float y=112);
 void menuIcon(bool inset=false,float opacity=1);
 void backdropScene(float tilt=0,int face=1,const string& clip="",float playAt=0,bool loop=true,float distance=1);
 void femme(const string& clip,float sec,float x,float y,float w,float h,bool loop,u32 tint=white);
 void aura(bool drunk=false,int sleeve=0);
 void barPortrait(int face,const string& clip="",float seconds=0);
 void storyTable(const string& view,int face);
 void subtitle(const string&,float y,bool ready=false,float size=18,float width=776,float centerX=480);
 void caption(const string& text,const string& speaker="",bool waiting=false,float y=401);
 void choices(const vector<string>&,int focus,float y=0);
 void hint();
 float length(const string& movie);
 void play(Story);
 void cue(int index);
 void nextCue();
 void endScript();
 void updateScript(const Input&);
 bool comicCue()const;
 bool noSkipComic()const;
 bool comicSkip()const;
 void drawScript();
 void startEnding(int id);
 void finishEnding();
 void updateEnding(const Input&);
 void drawEnding();
 void beginDuel();
 void setPhase(Phase,float sec=0);
 string battleVoice(const string& type,Random& pick)const;
 void dialogueBattle(const string& type);
 void newTurn();
 void acceptDrink();
 void selectTrick(int at);
 void activate(int at,int target=-1);
 void selectGlass(int index);
 const char* drinkClip()const;
 float drinkVoiceAt=1.8f;
 bool finalDrinkLine=false;
 void drinkResponse();
 bool resultStrong()const{return late||d.sidePower(1)>=4;}
 const char* nextResult="";
 bool seeTable()const;
 bool sipActive()const;
 float pickLead=0;
 float handClock()const{return pt-pickLead;}
 bool picking()const{return phase==Phase::Reveal&&pickLead>0&&handClock()<-.00001f;}
 float pickupBlend()const;
 float pickupCamera()const;
 float skillFocus()const;
 bool keepResult()const{return phase==Phase::DrawCards&&opts.animation&&d.drawn&&dealClock()<.055f;}
 float opponentPickupTime()const;
 void drawWicks();
 void drawTableGlow();
 void nextPhase();
 static constexpr float awardTick=.48f;
 bool coinQueued=false;
 string pendingWinLine;
 void advanceWinSound();
 // Transient post-duel presentation. The journal already holds the
 // settled win, the return of both keys and the fragment inventory bit.
 bool soloFragment=false,keepFragmentPose=false;
 void enterSettlement(bool resume=false);
 void finishDuel();
 void afterDuel();
 void updateBattle(const Input&);
 void drawBattle();
 void drawResult();
 const char* reactionFor(int result,float age)const;
 void prepareReaction(int result,float age=0);
 const FamChoice& famMotion(FamMotion type)const{
  return famPick(type,run.challenge?5:clamp(run.tier,1,4),battleRound,max(0,d.femme));
 }
 bool finalMotion()const{return run.tier==4||(run.challenge&&battleRound%10==0);}
 bool finalToast()const{return (run.finale&&run.wins==2&&d.femme*5>=d.fcap*4)||(run.challenge&&battleRound==99&&d.femme*5>=d.fcap*4);}
 static bool layeredWin(const char* clip){
  return !strcmp(clip,"pair:event0")||!strcmp(clip,"pair:fall")||!strcmp(clip,"pair:recover");
 }
 int roomLighting()const{return opts.effects==2&&run.look>0&&run.look<3?run.look:0;}
 // In the default room, the regular close-up is brighter on later
 // rounds of the PC take. Keep its first toast, other rooms and special
 // performances at their own exposure. Both decoders use the same key.
 int toastLighting(int base)const{
  if(base!=4||!opts.effects||run.look||d.turn<=1||finalToast())return base;
  return !strcmp(famMotion(FamMotion::Cheers).clip,"T_FAM_CHEERS_A_TYPEA")?6:base;
 }
 int scoreLighting(int base,const char* clip)const{
  if(opts.effects==2&&run.look==1&&base==1&&!strcmp(clip,"pair:judgeB"))return Art::secondSleeveLight;
  if(!opts.effects||run.look||base!=4)return base;
  if(!strcmp(clip,"pair:judgeB"))return Art::sleeveLight;
  return !strcmp(clip,"T_FAM_RESULT_A_TYPEA_02")?6:base;
 }
 int victoryLighting(int base)const{
  if(opts.effects&&run.look==1)return Art::secondTableLight;
  return base==4?Art::victoryLight:base;
 }
 bool firstVictory()const{return !run.firstWin&&!run.challenge;}
 float payoutDelay()const;
 float resultLead()const;
 bool afterMatchScene()const;
 void resultBoard(float clock);
 struct Experience {int level,xp,need;float crossed;};
 static constexpr float expStart=.70f;
 float experienceEnd()const;
 Experience experience(float age)const;
 bool tickExperience(const Input&,bool retry);
 void updateExperience(const Input&);
 float endingReadyAge()const{return opts.animation?cueTime-experienceEnd()-.16f:2.f;}
 void drawExperience(bool retry=false);
 bool showingLevel()const{return screen==Screen::Script&&current<int(lines.size())&&lines[current].view=="level";}
 enum class BoardPart {All,Panel,Liquid};
 void drawBoard(float x=730,float y=248,float scale=1,float preview=-1.f,const Camera* mesh=nullptr,float angle=0,BoardPart part=BoardPart::All);
 static constexpr float rackChange=.745f,rackKeep=1.1f,rackSwapSound=.60f;
 // The last glass of LS_GlassShuffle is still moving when play resumes.
 static constexpr float shuffleLead=47.f/60,shuffleDuration=47.f/30;
 float shuffleClock()const{
  if(phase==Phase::Shuffle)return shuffleDuration*pt/max(.01f,phaseLen);
  return landing?shuffleDuration+pt:shuffleLead+70.f/60;
 }
 // The old drinks are detached before the board moves. The new price
 // belongs to the NEXT reroll, never to the payment that just finished.
 float rackClock()const{return phase==Phase::BottlePick?(sel?rackKeep:rackChange)*pt/max(.01f,phaseLen):0.f;}
 bool rackOld()const{return phase==Phase::BottlePick&&!sel&&rackClock()<.050f;}
 bool bareRack()const{return phase==Phase::BottlePick&&(sel?rackClock()>=.847f:(!rackOld()&&rackClock()<.55f));}
 int rackPrice()const{if(!rackOld())return d.changeCost();Duel old=d;old.changes=max(0,d.changes-1);return old.changeCost();}
 bool confirmingBottle()const{return phase==Phase::BottlePick&&sel==1;}
 bool ruleIntro()const{return phase==Phase::Rules&&opts.animation&&!d.ruleChanges&&pt<.52f;}
 int bottleFocus=-1,boardIndex=1;
 Random rackRandom;
 float rackEpoch=0,rackStart[3]{},rackRate[3]{},poppedAt[3]{-1,-1,-1};
 void startRack();
 void bounceRack(int i);
 float rackLift(int i)const;
 // Previewing on the touch screen may leave the rejection hand in
 // motion. Keep the actual Cross default on the no-cost action.
 bool inspectAfterSwap=false,touchBattle=false;
 float rackFocus[2]{};
 int rackSelection()const{
  if(phase==Phase::BottlePick)return sel;
  if(inspectAfterSwap||(d.changes&&pt==0&&opts.animation))return 0;
  if(touchBattle||bottleFocus>=0||layer==Layer::Guide)return -1;
  return sel;
 }
 void advanceRackHands(float delta){
  const int selected=rackSelection();
  for(int i=0;i<2;++i)rackFocus[i]=clamp(rackFocus[i]+(selected==i?delta:-delta)/choice::focus,0.f,1.f);
 }
 static constexpr float noStart=.05f,noLead=.072f,yesStart=.05f,yesLead=.097f;
 static constexpr float rejectRest=1.40f;
 int priorRack[3]{},priorBudget=0,rackBalance=0;
 float boardFlip=0;
 int beforeF=0,beforeP=0,beforeEyes=0;
 enum class SpareGlass{None,Unknown,Known};
 SpareGlass spareGlass=SpareGlass::None;
 SpareGlass scoreGlass()const;
 void drawScoreGlass();
 int scoreSound=0;
 float playerScoreAt()const;
 float scoreDuration()const;
 float scoreClock()const;
 void updateScore();
 struct CoinDisplay {int amount;float scale,dy;};
 static CoinDisplay coinDisplay(int before,int after,float age);
 void drawWallet(int before,int after,float age,float dx,float opacity,bool help);
 void boardNumber(int value,float cx,float cy,float height,float width,bool glow=true,u32 tint=white,float sx=1.f,float angle=0.f);
 void drawBottleBack(BoardPart part=BoardPart::All);
 void drawDrinkResult(float at=-1);
 void drawHud(BoardPart part=BoardPart::All);
 bool settleScore(bool shareLiquid);
 void drawHand(bool discard=false);
 void drawDuelHand();
 size_t dialogueEnd(float elapsed)const;
 size_t battleEnd()const;
 void battleCaption(float y=32.f,float maxWidth=780.f);
 void drawFan(int focus,bool discard,bool inspect);
 // Text keyed by fields that can change between offers.
 struct RackHeading{
  Language lang=Language::Count;
  int level=0,round=0,turn=0,rules[2]{};
  bool challenge=false;
  string tier,number,ruleLabel,ruleName[2];
 } rackHeading;
 void drawRackHeading();
 struct RackPlate{
  int base=0,same=0,special=0,bonus=0;
  Language lang=Language::Count;
  string rows[3],plus="+",total;
 } rackPlate;
 // Localised typesetting only. No gameplay or GPU state is retained.
 struct CardPanel{
  Language lang=Language::Count;
  u32 atlas=0;
  int id=-1,level=0,need=-1,count=0;
  bool hidden=false;
  float size=0;
  string name,body[4],cost,heading;
 };
 CardPanel handText[5];
 void showCardInfo(int at,bool discard,float opacity=1);
 void drawHandExit();
 float dealExit()const{return d.drawn?1.f-ease((dealDuration()-dealClock())/.31f):1.f;}
 float dealDuration()const{return d.drawn?2.63f:.20f;}
 float dealClock()const{return pt*dealDuration()/max(.01f,phaseLen);}
 void drawDeal();
 void drawBottles(bool baseReady=false);
 void drawRackBase(float center,float y,float movement);
 void drawRack(float center,float y,float movement,bool selected,bool baseReady=false);
 void drawGlasses(bool includeFire);
 void drawRules(bool choose);
 bool handInput(const Input&in,float x,float y,float width,float gap);
 void drawBothHands(const string&left,const string&right,int index,int cost=-1,float move=0,bool payRight=false);
 void drawCard(int at,float x,float y,float height,float angle,bool selected,bool concealed,float opacity=1);
 void drawSkillBase();
 void drawSkill(gpu::Quad& action);
 void startSkillEffect();
 int coinFrame()const;
 static float coinOffsetAt(float age);
 bool awaitingSmashChoice()const;
 float trickEffectDuration()const;
 void drawSkillEffect();
 void actionButton(const string&,float x,float cy=441,u32 action=Ok);
 void drawBurn();
 void drawDiscardFire(int index,float x,float y,float angle,float progress);
 void discardHand();
 string roundTitle();
 void turnText(const string&,float cy,float opacity=1);
 float cardX(int i)const;
 int tapCard(const Input&)const;
 int tapGlass(const Input&)const;
 void openBar(bool reset=false);
 const char* barTrack()const;
 void walk(const Input&);
 void locate();
 void moveTo(int i);
 void interact(int i);
 void startBar();
 void enterRoom();
 void startNext(int step=1);
 void memo(int id);
 void updateExplore(const Input&);
 void drawExplore();
 void drawBar();
 void drawSoul();
 void readSoulStats(int* values)const;
 int rewardChoices(int* ids)const;
 void updateSoulResult(const Input&);
 void drawSoulResult();
 void drawRitual(const string& view);
 void drawItemGet(int n);
 void keyBackdrop();
 void drawCounterKey(int n,bool selected=false);
 void drawFireflies(float age,float tail=1.f,float cx=469.f,float cy=440.f);
 void searchDescription(const string& title,const string& body,bool help);
 void drawMap();
 void drawLife(float seconds=-1);
 void lossScene(float seconds);
 void lossSound(float before,float now);
 void viewExplore();
 void anticipateWave(int cel);
 void drawStanding(bool wave,float seconds);
 float jumpSpacing()const{return min(30.f,413.f/max(1,int(points.size())-1));}
 void refreshPoints();
 void collect(int id,int slot);
 bool allowed(float x,float y)const;
 bool autoRun(int scenario,int ticks);
};
}
