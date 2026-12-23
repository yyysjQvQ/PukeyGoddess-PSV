#include "game.hpp"
namespace pg {
bool Game::init(bool output,bool test){
 testing=test;
 FILE* route=fopen((string(content)+"nav.bin").c_str(),"rb");
 if(!route)return false;
 nav.resize(1220*570);
 bool valid=fread(nav.data(),1,nav.size(),route)==nav.size();fclose(route);
 if(!valid)return false;
 disk.enabled=!testing;
 if(!words.load()||!p.init()||!sound.init(output))return false;
 setupMarks();
 p.art.warm(false);const bool restored=disk.read(saved);live=saved.current;keyHints=priorHints=disk.readHints();
 if(!testing)log("Settings: saved=%d cap=%d swap=%d prompts=%d icons=%d",int(restored),opts.fpsLimit,opts.swap,int(keyHints),int(padAtlas.handle!=0));
 sounds();
 decor.value=testing?412765u:u32(micros());initialized=true;
 log("Content ready, %d text entries, %d sounds, %d clips",int(words.keys.size()),int(sound.bank.list.size()),int(p.movies.list.size()));
 setScreen(Screen::Notice,0);
 // Start the material reader before the first timed frame. No GPU upload
 // occurs here. stage() resumes in the menu's normal per-frame budget.
 p.world.stage();
 return true;
}
void Game::close(){
 if(!disk.close())log("Final save verification failed");
 sound.close();p.close();gpu::destroy(padAtlas);initialized=false;
}
void Game::sounds(){
 sound.set(opts.music*opts.master/100,opts.speech*opts.master/100,opts.fx*opts.master/100);
}
void Game::setScreen(Screen s,float fade){
 if(menuVoiceTime>0){sound.stopReplay();menuVoiceTime=0;}
 screen=s;t=0;lt=0;transition=fade;layer=previous=Layer::None;gallery=-1;cleanView=false;
 tipTime=0;touchChoice=false;focusTime=0;
 inspectAge=inspectFrame=inspectRaise=0;inspectBack=false;
}
void Game::overlay(Layer v,int index){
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
 tip=s;tipTime=sec;tipColor=c;
}
bool Game::save(){
 saved.shareUnlocks();
 if(disk.request(saved)){saveInd=saveSpan=1.35f;return true;}
 log("Save failed");notify("存档写入失败，请检查存储空间。",4,blush);return false;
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
 if(!introBattle&&(screen==Screen::Explore||screen==Screen::Bar))checkpoint(InBar);
 else if(screen!=Screen::Title){mergeProgress();if(saved.writes||live.checkpoint!=Empty)save();}
 sound.stopCinematic();sound.hush();saying.clear();speakTime=0;sound.music("bgm010");
 saved.shareUnlocks();live=saved.current;introBattle=0;
 menu=live.checkpoint!=Empty?(run.challenge?2:1):0;titleTime=0;setScreen(Screen::Title,0);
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
  checkpoint(BeforeDuel);play(Story::FirstChallenge);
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
void Game::speak(const string& key,float minimum){
 if(key.empty()){saying.clear();speakTime=speakLength=0;sound.hush();return;}
 saying=get(key);
 float v=sound.has(key)?sound.voice(key):0;
 if(!v)sound.hush();
 speakLength=max(minimum,v);speakTime=speakLength;lipElapsed=0;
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
 auto e=p.movies.find(tag(key));Movie::Header h{};
 if(!e||!p.movies.read(e->off,&h,sizeof(h))||!h.rate)return 0;
 return h.count*1000.f/h.rate;
}
void Game::step(const Input&in,float seconds){
 held=in.held;
 dt=clamp(seconds,.001f,.1f);
 if(screen==Screen::Battle){
  // Complete the elapsed interval before this sample switches input
  // devices. A tap followed by a pad press must not add an extra frame.
  if(layer==Layer::None&&(phase==Phase::Bottle||phase==Phase::BottlePick))advanceRackHands(dt);
  if(in.pressed)touchBattle=false;
  else if(in.tx>=0)touchBattle=true;
 }
 if(!disk.poll(saved)){
  saveInd=0;endingSaved=false;log("Background write failed");notify("存档写入失败，请检查存储空间。",4,blush);
 }
 if(disk.pending())saveInd=max(saveInd,.6f);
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
  if(!p.world.load()){notify("无法加载酒吧数据",10,blush);log("World failed");running=false;return;}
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
 if((in.hit(Start)||(in.tap(749,417,125,49)&&comicSkip()))&&screen!=Screen::Title&&screen!=Screen::Notice&&screen!=Screen::Logo&&screen!=Screen::Difficulty&&screen!=Screen::Credits&&screen!=Screen::Ending){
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
 // The fourth backdrop uses a desaturated LUT. The filmed character and cards retain their paint.
 int grade=opts.effects==2&&run.look>0&&run.look<3?run.look:0;
 if(opts.effects&&!grade&&(screen==Screen::Battle||afterMatchScene()))grade=4;
 p.art.grade=p.actor.grade=grade;
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 begin=micros();
#endif
 auto lens=gpu::Lens::None;
 if(!loadPending&&opts.effects&&screen==Screen::Battle&&layer==Layer::None){
  if(phase==Phase::Skill&&!closingTarget())lens=gpu::Lens::Focus;
  else if(sipActive())lens=gpu::Lens::Sip;
  else if(phase==Phase::Judge&&scoreClock()<.34f)lens=gpu::Lens::Score;
 }
 p.begin(lens);
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 painted=micros();
#endif
 if(loadPending){
  p.rect(0,0,W,H,black);p.pic("logo",480,234,130);
  p.text("正在进入万魔殿……",480,369,19,muted,1);
 }else{
  switch(screen){
  case Screen::Script:drawScript();break;
  case Screen::Explore:case Screen::Bar:case Screen::Soul:case Screen::Memo:drawExplore();break;
  case Screen::Battle:drawBattle();break;
  case Screen::Result:drawResult();break;
  case Screen::Ending:drawEnding();break;
  default:drawMenu();break;
  }
  if(layer!=Layer::None)drawLayer();
  else if(screen==Screen::Battle&&inspectFrame>0&&opts.animation&&opts.effects)drawInspectFrame();
  if(transition>0){
   float opacity=transition/(transition+t+(layer==Layer::None?0.f:lt)+.001f);
   if(screen==Screen::Battle&&phase==Phase::Start&&transition+t>1.3f)
    opacity=1-sqrtf(sat(1.f-transition/1.055f));
   p.rect(0,0,W,H,alpha(black,opacity));
  }
  if(saveInd>0&&!disk.pending()&&layer==Layer::None&&(screen==Screen::Explore||screen==Screen::Bar||
     (showingLevel()&&live.checkpoint==InBar)||(screen==Screen::Ending&&started&&endingSaved))){
   float enter=opts.animation?ease((saveSpan-saveInd)/choice::saveIn):1.f;
   float exit=opts.animation?ease(1.f-saveInd/choice::saveFade):0.f;
   float dx=choice::saveFrom*(1-enter)+choice::saveTo*ease(exit>0?(choice::saveFade-saveInd)/choice::saveOut:0.f);
   float fade=enter*(1-exit);
   p.center("white",76+dx,499,291,25,alpha(white,fade));
   p.text(get("SYS_AUTOSAVE_000"),104+dx,490,17,alpha(black,fade),1,168,true);
  }
  hint();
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
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 if(elapsed(begin)>.05f)log("Render begin %.2f cmds %.2f end %.2f ms",(painted-begin)*.001f,(done-painted)*.001f,elapsed(done)*1000.f);
#endif
}
}

