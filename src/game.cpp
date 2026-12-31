#include "game.hpp"
namespace pg {
bool Game::init(bool output,bool test){
 testing=test;
 clipTimes.clear();
 FILE* route=fopen((string(content)+"nav.bin").c_str(),"rb");
 if(!route)return false;
 nav.resize(1220*570);
 bool valid=fread(nav.data(),1,nav.size(),route)==nav.size();fclose(route);
 if(!valid)return false;
 disk.enabled=!testing;
 bool first=!disk.readDevice(device);
 if(first&&!testing)device.language=initialLanguage();
 p.world.quality=Quality::Fast;
 if(!words.load(device.language)||!p.init(device.language)||!sound.init(output))return false;
 setupMarks();
 p.art.warm(false);const bool restored=disk.read(saved);restoreAchievements();live=saved.current;keyHints=priorHints=disk.readHints();
 // The journal still carries the original two-button setting for older versions.
 // On upgrade both the old default and the old alternate map become Circle.
 opts.swap=device.pad.physical(Ok)==Back;
 loadedCap=opts.fpsLimit;
 if(!testing){
  if(first){deviceDirty=true;saveDevice();}
  log("Journal: health=%d slot=%d seq=%u",int(disk.status),disk.lastGood,saved.writes);
  log("Settings: saved=%d cap=%d swap=%d prompts=%d icons=%d confirm=%s quality=%d language=%s",int(restored),opts.fpsLimit,opts.swap,int(keyHints),int(padAtlas.handle!=0),btn().c_str(),device.preset(),languageCode(device.language));
 }
 sounds();
 decor.value=testing?412765u:u32(micros());initialized=true;
 log("Content ready, %d text entries, %d sounds, %d clips",int(words.keys.size()),int(sound.bank.list.size()),int(p.movies.list.size()));
 setScreen(Screen::Disclaimer,0);
 // Start the material reader before the first timed frame. No GPU upload
 // occurs here. stage() resumes in the menu's normal per-frame budget.
 p.world.stage();
 return true;
}
void Game::close(){
 if(!disk.close())log("Final save verification failed");
 releaseDisclaimer();sound.close();p.close();gpu::destroy(padAtlas);initialized=false;
}
void Game::sounds(){
 sound.set(opts.music*opts.master/100,opts.speech*opts.master/100,opts.fx*opts.master/100);
}
void Game::setScreen(Screen s,float fade){
 if(screen==Screen::Disclaimer)releaseDisclaimer();
 if(s==Screen::Disclaimer)enterDisclaimer();
 // Warm the next sound while the previous scene is still visible.
 // Reuse the bounded reader queue. An immediate skip or an unavailable
 // reader still takes the ordinary play() path at the authored time.
 if(sound.readerReady){
  if(s==Screen::Notice)sound.prepare("bgm010");
  if(s==Screen::Title||s==Screen::Difficulty){
   sound.prepare("DoorBell");sound.prepare("SYS_NEWGAME_000");
   sound.prepare("EVE_000_000");
  }
  if(s==Screen::Opening)sound.prepare("EVE_000_000");
 }
 p.cachedScene=nullptr;
 if(menuVoiceTime>0){sound.stopReplay();menuVoiceTime=0;}
 screen=s;t=0;lt=0;transition=fade;layer=previous=Layer::None;gallery=-1;cleanView=false;
 if(!saveTip)tipTime=0;
 touchChoice=false;focusTime=0;
 inspectAge=inspectFrame=inspectRaise=0;inspectBack=false;
}
void Game::overlay(Layer v,int index){
 if(v==Layer::Settings){panel=SettingsPanel::Main;bindingTime=0;cursor=0;}
 if(v==Layer::Book)bookDetail=-1;
 if(v==Layer::Pause)pauseSoul=-1;
 if(v==Layer::Inspect){inspectAge=0;inspectBack=d.count==0;inspectRaise=0;}
 if(v!=Layer::None)previous=layer;
 layer=v;row=index;lt=0;focusTime=0;gallery=-1;cleanView=false;
}
void Game::confirm(Prompt q){
 if(q==Prompt::Skip)suggestSkip=false;
 prompt=q;option=1;
 previous=layer;layer=Layer::Confirm;lt=0;
 sound.se("Opendialog");
}
void Game::notify(const string&s,float sec,u32 c){
 if(saveTip&&tipTime>0)return;
 saveTip=false;tip=s;tipTime=sec;tipColor=c;
}
void Game::dismissSaveFailure(){
 if(saveTip){tipTime=0;saveTip=false;}
}
void Game::reportSaveFailure(){
 saveInd=0;endingSaved=false;
 dismissSaveFailure();
 notify(get(disk.errorKey()),5,blush);saveTip=true;
}
void Game::journalNotice(){
 switch(disk.status){
 case JournalStatus::Protected:notify(get("PSV_SAVE_BLOCKED"),7,blush);break;
 case JournalStatus::Damaged:notify(get("PSV_SAVE_DAMAGED"),7,blush);break;
 case JournalStatus::Recovered:notify(get("PSV_RECOVERY"),5,mint);break;
 default:break;
 }
}
bool Game::save(){
 if(disk.blocked()){saveInd=0;endingSaved=false;journalNotice();return false;}
 saved.shareUnlocks();
 if(disk.request(saved)){
  if(saveTip&&disk.confirmed())dismissSaveFailure();
  saveInd=saveSpan=1.35f;return true;
 }
 reportSaveFailure();return false;
}
void Game::checkpoint(int id,bool write){
 live.checkpoint=id;saved.current=live;if(write)save();
}
void Game::mergeProgress(){
 auto& prev=saved.current.profile;
 prev.endings|=profile.endings;prev.memos|=profile.memos;prev.unlockedLust|=profile.unlockedLust;
 prev.hasIntro|=profile.hasIntro;prev.seenHelp|=profile.seenHelp;
 for(int i=0;i<2;++i)prev.trophies[i]|=profile.trophies[i];
 for(int i=0;i<4;++i)prev.talks[i]|=profile.talks[i];
 prev.highest=max(prev.highest,profile.highest);
}
void Game::title(){
 const bool boot=screen==Screen::Logo||screen==Screen::Notice||screen==Screen::Disclaimer;
 if(!introBattle&&(screen==Screen::Explore||screen==Screen::Bar))checkpoint(InBar);
 else if(screen!=Screen::Title){
  // Finishing or skipping the movie does not advance either campaign.
  // Leave the fallback slot intact unless L/R changed the saved cap.
  if(!boot)mergeProgress();
  if((!boot||opts.fpsLimit!=loadedCap)&&(saved.writes||live.checkpoint!=Empty))save();
 }
 sound.stopCinematic();sound.hush();saying.clear();speakTime=0;sound.music("bgm010");
 saved.shareUnlocks();live=saved.current;introBattle=0;
 menu=live.checkpoint!=Empty?(run.challenge?2:1):0;titleTime=0;setScreen(Screen::Title,0);
 if(boot||disk.blocked())journalNotice();
#ifdef __vita__
 // Fill the existing request queue while the menu fades in.
 if(p.overlay.decoder)p.overlay.prime(p.movies,tag("T_PRERENDER_TITLE"),0,0,false,device.quality==Quality::Fast);
#endif
}
void Game::newGame(bool challenge,bool hard){
 pendingGrowth=false;
 saved.selectRun(challenge);
 live=Record{};profile=saved.current.profile;
 // The challenge opens at Lv.1 with 300 coins and the 9/15 board. Its
 // experience, hand growth, coins and retries belong to this mode alone.
 if(challenge){
  profile.coins=300;profile.level=1;profile.xp=0;
 }else profile=profile.atDifficulty(saved.current.run.hard!=0,hard);
 run.hard=challenge||hard;run.challenge=challenge;run.look=challenge?4:0;
 run.candles=profile.stats().lives;
 rng.value=testing?5831u:u32(micros())^saved.writes*0x85ebca6bu;
 if(!p.world.data)loadPending=true;
 introBattle=0;history.clear();newTricks=0;unreadNotes=0;
 if(challenge){
  profile.award(24);checkpoint(BeforeDuel);play(Story::FirstChallenge);
 }else{
  suggestSkip=screen==Screen::Difficulty&&profile.hasIntro&&opts.animation;
  checkpoint(OpenStory);setScreen(Screen::Opening,0);sound.music("");
  started=false;
 }
}
void Game::resume(bool retry){
 pendingGrowth=false;
 introBattle=0;live=saved.current;
 if(!p.world.data)loadPending=true;
 if(retry)rng.get();
 switch(live.checkpoint){
  case OpenStory:play(Story::Intro);break;
  case InBar:openBar();break;
  case FinalQuestion:play(Story::Memory);break;
  case LastChoice:
   if(saved.last.result!=Victory||saved.last.xp<0||saved.last.xp>100000||saved.last.startLv<1||saved.last.startLv>profile.level){play(Story::Finale);break;}
   [[fallthrough]];
  case PostDuel:{
   // Settle rewards only once, even if the player closes the game on the result screen.
   const auto& s=saved.last;
   outcome=s.result;lifeBefore=s.life;battleRound=s.round;
   d=Duel{};d.result=outcome;d.turn=s.turn;d.player=s.player;d.femme=s.femme;d.cap=s.cap;d.fcap=s.fcap;
   d.coins=s.coins;d.xp=s.xp;d.over=s.over;d.startLv=s.startLv;d.deltaF=s.deltaF;
   d.drinks=run.boardEyes;
   for(int i=0;i<2;++i)d.rules[i]=run.boardRules[i];
   d.startXP=profile.xp-d.xp;
   for(int lv=clamp(d.startLv,1,20);lv<profile.level;++lv)d.startXP+=run.hard?levels[lv].hard:levels[lv].xp;
   d.startXP=max(0,d.startXP);pendingGrowth=true;
   if(live.checkpoint==LastChoice){play(Story::Finale);break;}
   visualF=float(d.femme);visualP=float(d.player);sound.hush();speakTime=0;bgm(true);
   enterSettlement(true);
   break;
  }
  case BeforeDuel:beginDuel();break;
  default:title();break;
 }
}
void Game::timeText(){
 if(device.language==Language::Hans){revealRate=1;return;}
 int length=0;
 for(auto q=saying.c_str();*q;++length)utf(q);
 bool east=device.language==Language::Hant||device.language==Language::Korean||device.language==Language::Japanese;
 revealRate=max(east?1.f:2.1f,length*.1f/max(1.f,speakLength-.20f));
}
void Game::speak(const string& key,float minimum){
 sayingKey=key;
 if(key.empty()){saying.clear();speakTime=speakLength=0;sound.hush();return;}
 saying=get(key);
 float v=sound.has(key)?sound.voice(key):0;
 if(!v)sound.hush();
 speakLength=max(minimum,v);speakTime=speakLength;lipElapsed=0;timeText();
 if(!saying.empty()){
  if(history.size()>=48)history.erase(history.begin());
  if(history.empty()||history.back()!=key)history.push_back(key);
 }
}
void Game::speakAny(const string& prefix,float minimum){
 string line=words.randomLine(prefix,decor);if(!line.empty())speak(line,minimum);
}
void Game::bgm(bool encounter){
 int k=run.challenge?4:clamp(run.tier-1,0,3);
 if(!encounter){int theme=run.challenge?clamp(run.look,0,4):k;sound.music(fmt("bgm%03d",theme==4?140:70+theme*10));return;}
 float ratio=max(float(d.player)/max(1,d.cap),float(d.femme)/max(1,d.fcap));
 int n=ratio>.8f?4:ratio>.52f?2:1;
 sound.music(fmt(k==4?"bgm060_%d":"bgm0%d0-%d",k==4?n:k+2,n),d.turn>1);
}
string Game::cardText(int id,int level,int detail){
 if(id>10){
  int type=id==11?101:201;
  return get(fmt(detail?"SYS_00TRK_%d_%02d":"SYS_00TRK_%d_00_%02d",type,level));
 }
 return get(fmt("SYS_00TRK_%02d_%02d",id,detail?level:0));
}
float Game::length(const string&key){
 const u32 id=tag(key);
 auto it=clipTimes.find(id);
 if(it!=clipTimes.end())return it->second;
 float seconds=Movie::duration(p.movies,id);
 if(seconds>0)clipTimes.emplace(id,seconds);
 return seconds;
}
void Game::restoreAchievements(){
 // Only infer events that existing checkpoint fields actually prove.
 // No writes on boot, no popups for a migrated or recovered journal.
 for(auto* record:{&saved.current,&saved.other}){
  auto& player=record->profile;
  const auto& state=record->run;
  if(player.drinkCount>0)player.award(1);
  if(player.totalWins>0)player.award(2);
  if((record->checkpoint!=Empty&&state.challenge)||(player.endings&(1<<10)))player.award(24);
  if(state.ice>0||(record->checkpoint==InBar&&state.visit.room==1))player.award(33);
  if(record->checkpoint!=Empty&&!state.challenge&&state.tier==4)player.award(34);
  if(state.wonWithKiss){player.award(3);player.award(26);}
  if(state.visits>0)player.award(27);
  for(int n=0;n<3;++n)if(state.keys&(1<<n))player.award(29+n);
  for(int n=0;n<11;++n)if(player.endings&(1<<n))player.award(trophyEnd[n]);
 }
 saved.shareUnlocks();
 awards={};
 for(int j=0;j<2;++j)awards.seen[j]=saved.current.profile.trophies[j];
}
bool Game::canShowAward()const{
 return awards.active()&&screen>=Screen::Title&&screen!=Screen::Opening&&screen!=Screen::Credits&&
   layer==Layer::None&&transition<=0&&!cleanView&&!leaving&&!loadPending&&tipTime<=0;
}
void Game::updateAchievements(){
 if(canShowAward()){
  awards.elapsed+=dt;
  if(awards.elapsed>=AwardFeed::seconds){++awards.next;awards.elapsed=0;}
 }
 const u32 changed[2]={profile.trophies[0]&~awards.seen[0],(profile.trophies[1]&7u)&~awards.seen[1]};
 if(!(changed[0]|changed[1]))return;
 for(int i=0;i<AchievementCount;++i)if(changed[i/32]&(1u<<(i%32)))awards.queue[awards.end++]=u8(i+1);
 bool dirty=false;
 for(int j=0;j<2;++j){
  awards.seen[j]|=changed[j];
  auto& bits=saved.current.profile.trophies[j];
  if(changed[j]&~bits){bits|=changed[j];dirty=true;}
 }
 // A normal checkpoint taken this frame already contains its awards.
 // Otherwise persist just the new bits against the previous checkpoint.
 // A retry must not keep spent coins, moves or XP from an unfinished turn.
 if(dirty)save();
}
void Game::step(const Input&in,float seconds){
 advanceFrame(in,seconds);
 updateAchievements();
}
void Game::advanceFrame(const Input&in,float seconds){
 held=in.held;
 dt=clamp(seconds,.001f,.1f);
 if(screen==Screen::Battle){
  // Complete the elapsed interval before this sample switches input
  // devices. A tap followed by a pad press must not add an extra frame.
  if(layer==Layer::None&&(phase==Phase::Bottle||phase==Phase::BottlePick))advanceRackHands(dt);
  if(in.pressed)touchBattle=false;
  else if(in.tx>=0)touchBattle=true;
 }
 if(!disk.poll(saved))reportSaveFailure();
 if(disk.pending())saveInd=max(saveInd,.6f);
 else if(saveTip&&(tipTime<=0||disk.confirmed()))dismissSaveFailure();
 if(leaving){exitDelay-=seconds;if(exitDelay<=0||in.hit(Ok|Start|Back))running=false;return;}
 menuVoiceTime=max(0.f,menuVoiceTime-seconds);
 time+=dt;frame++;lt+=dt;
 if(sound.active.load(std::memory_order_acquire)&&!sound.readerReady){
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
  u64 before=micros();
#endif
  sound.pump();
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
  if(elapsed(before)>.02f)log("Sound page %.2f ms",elapsed(before)*1000.f);
#endif
 }
 if(!loadPending&&!p.world.data&&screen<=Screen::Difficulty&&layer==Layer::None){
#if defined(PGST_ENDURANCE)
  u64 startLoad=micros();
  p.world.stage();u64 worldReady=micros();p.art.stage();u64 stageReady=micros();
  if(stageReady-startLoad>20000)log("Menu prepare world=%.2f art=%.2f ms",(worldReady-startLoad)*.001f,(stageReady-worldReady)*.001f);
#else
  p.world.stage();p.art.stage();
#endif
 }
 // The title/difficulty screen is still playing on the overlay stream.
 // Use the otherwise idle character stream to decompress the welcome door.
 if(screen==Screen::Difficulty&&opts.animation&&p.actor.clip!=tag("T_PRERENDER_DOOR_OPEN"))
  p.actor.prime(p.movies,tag("T_PRERENDER_DOOR_OPEN"));
 if(loadPending){
  if(!p.world.load()){dismissSaveFailure();notify(get("PSV_LOAD_ERROR"),10,blush);log("World failed");running=false;return;}
  p.art.warm(true);
  loadPending=false;
 }
 if(p.world.lookWorker)p.world.pumpLooks(run.look);
 focusTime+=dt;tipTime=max(0.f,tipTime-dt);saveInd=max(0.f,saveInd-dt);
 transition=max(0.f,transition-dt);
 // The decorative frame keeps moving while the actual battle is
 // paused. Its exit does not hold up the next command.
 if(screen==Screen::Battle){
  if(layer==Layer::Inspect){
   inspectAge+=dt;
   inspectFrame=min(1.f,inspectFrame+dt/choice::frameDuration);
   inspectRaise=clamp(inspectRaise+(inspectBack?-dt:dt)/choice::cardFocus,0.f,1.f);
  }else if(layer==Layer::None)inspectFrame=max(0.f,inspectFrame-dt/choice::frameDuration);
 }
 // A small question window leaves the offer's spoken line audible.
 // Pause, the log and full-screen menus continue to suspend playback.
 bool deckHelp=screen==Screen::Battle&&phase==Phase::Bottle&&layer==Layer::Guide&&sub==99;
 sound.paused.store(layer!=Layer::None&&!deckHelp);
 if(screen==Screen::Battle&&(layer==Layer::None||deckHelp))lipElapsed+=dt;
 if(layer!=Layer::None){
  if(deckHelp){
   advanceRackHands(dt);
   speakTime=max(0.f,speakTime-dt);
   if(!d.changes&&pt<.8f&&opts.animation)pt=min(.8f,pt+dt);
  }
  updateLayer(in);return;
 }
 if(screen==Screen::Title||screen==Screen::Difficulty)titleTime+=dt;
 t+=dt;speakTime=max(0.f,speakTime-dt);
 cleanView=(in.held&L)&&(screen==Screen::Ending||(screen==Screen::Script&&current<int(lines.size())&&lines[current].answers.empty()));
 if(cleanView){
  if(screen==Screen::Script&&current<int(lines.size())){
   // A timed shot must keep its sound and animation in step, even if L
   // is held. Stop at readable dialogue or an interaction as usual.
   if(lines[current].duration>0)updateScript(Input{});
   else viewTime+=dt;
  }
  return;
 }
 bool reward=screen==Screen::Script&&current<int(lines.size())&&
   (lines[current].view=="soul-result"||lines[current].view=="soul-rank");
 // A tutorial sits above the comic controls until dismissed.
 if(screen==Screen::Script&&backdrop=="lust-tip"){updateScript(in);return;}
 if(!reward&&(screen==Screen::Opening||screen==Screen::Script)&&in.hit(Square)){pause();return;}
 if(screen==Screen::Script&&!reward&&!showingLevel()&&(in.hit(Tri)||in.tap(660,0,116,48))&&!history.empty()){
  sound.se("Book_Open");overlay(Layer::Backlog,int(history.size())-1);return;
 }
 if(showingLevel()&&in.hit(Start)){updateScript(in);return;}
 if(in.hit(Start)&&noSkipComic())return;
 if((in.hit(Start)||(in.tap(749,417,125,49)&&comicSkip()))&&screen!=Screen::Title&&screen!=Screen::Disclaimer&&screen!=Screen::Notice&&screen!=Screen::Logo&&screen!=Screen::Difficulty&&screen!=Screen::Credits&&screen!=Screen::Ending){
  if(screen==Screen::Script||screen==Screen::Opening)confirm(Prompt::Skip);else pause();
  return;
 }
 switch(screen){
 case Screen::Script:updateScript(in);break;
 case Screen::Explore:case Screen::Bar:case Screen::Soul:case Screen::Memo:updateExplore(in);break;
 case Screen::Battle:case Screen::Result:updateBattle(in);break;
 case Screen::Ending:updateEnding(in);break;
 default:updateMenu(in);break;
 }
}
void Game::render(){
#ifdef __vita__
 const bool monitor=monitorSelection();
 battleLoad.start(monitor?micros():0,monitor);
#endif
 // The fourth backdrop uses a desaturated LUT. The filmed character and cards retain their paint.
 int grade=roomLighting();
 if(opts.effects&&!grade&&(screen==Screen::Battle||afterMatchScene()))grade=4;
 p.art.grade=p.actor.grade=grade;
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 begin=micros();
#endif
 // Native panel throughout play, including trick selection, use and
 // return. The drink and score transitions still need a colour target.
 auto lens=gpu::Lens::None;
 if(!loadPending&&opts.effects&&screen==Screen::Battle&&layer==Layer::None){
  if(sipActive())lens=gpu::Lens::Sip;
  else if(phase==Phase::Judge&&scoreClock()<.34f)lens=gpu::Lens::Score;
 }
 // On these screens an opaque full-panel black layer used to be
 // the first draw after the clear. Supply the same colour to the
 // clear itself. Fades, overlays and in-scene shading stay separate.
 const bool title=screen==Screen::Title||screen==Screen::Difficulty;
 const bool titleFilm=(screen==Screen::Difficulty||!opts.animation||t>=.2f)&&
                      p.overlay.clip==tag("T_PRERENDER_TITLE")&&p.overlay.index>=0;
 // The long opening dissolve is fully black until the last 1.055 s.
 // Warm the board separately, then clear alone while the actor decoder
 // prepares the pose that will be on screen. Resume full drawing 95 ms
 // before the first visible frame. The short dissolve is never skipped.
 constexpr float reveal=1.055f,lead=reveal+.095f;
 const bool longTable=screen==Screen::Battle&&phase==Phase::Start&&transition+t>1.3f;
 const bool covered=longTable&&transition>lead&&layer==Layer::None&&lens==gpu::Lens::None&&
    p.allowReuse&&p.world.data&&!loadPending;
 const bool warmBoard=covered&&t<.034f;
 if(covered&&p.actor.decoder){
  const char* idle=famMotion(FamMotion::Idle).clip;
  const u32 id=tag(idle);
  if(p.actor.clip!=id&&p.movies.find(id))p.actor.open(p.movies,id);
  if(p.actor.clip==id){
   if(grade==4&&!strncmp(idle,"T_FAM_STANDBY_",14))p.actor.grade=6;
   p.actor.followLoop(stageTime+transition-lead);
   p.actor.grade=grade;
  }
 }
 const bool blackBase=covered||loadPending||screen==Screen::Ending||showingLevel()||
    screen==Screen::Disclaimer||screen==Screen::Notice||screen==Screen::Logo||screen==Screen::Opening||
    screen==Screen::Credits||(title&&!titleFilm);
 // Cache only a full-size, stable table. The final test compares all
 // submitted layers, including the actor's actual pose and lip motion.
 // Moving smoke is normally drawn after the backdrop. A changing camera
 // or a lens effect draws directly, with no cache.
 const bool eligible=!covered&&!loadPending&&screen==Screen::Battle&&layer==Layer::None&&lens==gpu::Lens::None&&
    p.allowReuse&&p.world.data&&(!opts.effects||battleDose()<=.55f||syncAtmosphere());
 // Never hold a frame based on timing. Predict only whether a new
 // render target could pay off before the next candle tick.
 const float interval=opts.fpsLimit==30?max(dt,1.f/30.f):dt;
 // Camera cuts and in-flight moves guarantee a different table on
 // the next tick. A miss can go straight to the display in one pass.
 // Still check any existing entry against the complete recorded image.
 const auto movingCamera=[&]{
  auto between=[](float v){return v>0.f&&v<1.f;};
  // The lens can be stationary when leaving the hand. Its backlight
  // still follows camTilt each step until that reaches an endpoint.
  if(between(camTilt))return true;
  switch(phase){
  case Phase::Glass:return between(intoGlass());
  case Phase::Hand:return between(seatTilt());
  case Phase::Reveal:return between(pickupCamera());
  case Phase::DrawCards:return between(dealExit());
  case Phase::Skill:return between(skillFocus());
  default:return false;
  }
 };
 const float rate=lampRate();
 const bool keep=eligible&&floorf(time*rate)==floorf((time+interval)*rate)&&
                 !(phaseLen>0&&pt+interval>=phaseLen)&&!movingCamera();
 const bool table=keep||(eligible&&p.cachedScene);
 p.begin(table?gpu::Lens::Scene:lens,table,blackBase,keep);
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 painted=micros();
#endif
 if(loadPending){
  p.pic(titleArt(device.language),480,234,130);
  p.text(get("PSV_LOADING"),480,369,19,muted,1);
 }else{
  switch(screen){
  case Screen::Script:drawScript();break;
  case Screen::Explore:case Screen::Bar:case Screen::Soul:case Screen::Memo:drawExplore();break;
  case Screen::Battle:
   if(!covered)drawBattle();
   else if(warmBoard)drawBoard(713,256,.9f);
   break;
  case Screen::Result:drawResult();break;
  case Screen::Ending:drawEnding();break;
  default:drawMenu();break;
  }
  p.finishTable();
  if(layer!=Layer::None)drawLayer();
  else if(screen==Screen::Battle&&inspectFrame>0&&opts.animation&&opts.effects)drawInspectFrame();
  if(transition>0&&(!covered||warmBoard)){
   float opacity=transition/(transition+t+(layer==Layer::None?0.f:lt)+.001f);
   if(longTable)opacity=1-sqrtf(sat(1.f-transition/reveal));
   p.rect(0,0,W,H,alpha(black,opacity));
  }
  if(saveInd>0&&disk.confirmed()&&layer==Layer::None&&(screen==Screen::Explore||screen==Screen::Bar||
     (showingLevel()&&live.checkpoint==InBar)||(screen==Screen::Ending&&started&&endingSaved))){
   float enter=opts.animation?ease((saveSpan-saveInd)/choice::saveIn):1.f;
   float exit=opts.animation?ease(1.f-saveInd/choice::saveFade):0.f;
   float dx=choice::saveFrom*(1-enter)+choice::saveTo*ease(exit>0?(choice::saveFade-saveInd)/choice::saveOut:0.f);
   float fade=enter*(1-exit);
   p.center("white",76+dx,499,291,25,alpha(white,fade));
   p.text(get("SYS_AUTOSAVE_000"),104+dx,490,17,alpha(black,fade),1,168,true);
  }
  hint();
  if(canShowAward())drawAward();
  if(menuVoiceTime>0&&layer!=Layer::Backlog&&!leaving){
   float y=layer==Layer::Settings?87.f:layer==Layer::Pause?103.f:482.f;
   if(layer==Layer::Settings||layer==Layer::Pause){
    if(layer==Layer::Settings)p.center("button",480,y,322,25);
    label(menuVoice,480,y-10,16,paper,1,325);
   }else if(layer==Layer::None&&(screen==Screen::Explore||screen==Screen::Bar)&&tipTime<=0){
    p.center("button",480,y,520,36);label(menuVoice,480,y-12,19,paper,1,456);
   }
  }
  if(leaving){
   p.rect(0,0,W,H,black);
   label(menuVoice,480,253,23,paper,1,806);
  }
  if(opts.showFps){
   p.rect(2,2,70,20,rgb(0,0,0,197));p.text(fmt("%2.0f FPS",fps),7,3,14,mint);
  }
 }
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 done=micros();
#endif
 p.finish();
#ifdef __vita__
 if(monitor)battleLoad.finish(micros());
#endif
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 if(elapsed(begin)>.05f)log("Render begin %.2f cmds %.2f end %.2f ms",(painted-begin)*.001f,(done-painted)*.001f,elapsed(done)*1000.f);
#endif
}
}
