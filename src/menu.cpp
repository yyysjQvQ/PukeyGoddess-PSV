#include "game.hpp"
#include "flipbooks.inc"
#include "entrance.inc"
namespace pg {
#include "links.inc"
namespace {
struct OpeningText{
 const char* heading;const char* line1;const char* line2;
 const u8* font;size_t bytes;
};
#include "notice_text.inc"
static_assert(std::size(portLabels)==size_t(Language::Count),"one disclaimer per language");
constexpr float portReadTime=3.6f,portSkipTime=.5f;
}
void Game::enterDisclaimer(){
 const auto& text=portLabels[int(device.language)];
 if(text.font&&!noticeFont.loadData(text.font,text.bytes))
  log("Opening type unavailable, using English body font");
 if(!testing)log("Port notice: language=%s",languageCode(device.language));
}
void Game::releaseDisclaimer(){
 if(noticeFont.atlas.handle){
  gpu::wait();gpu::destroy(noticeFont.atlas);
 }
 noticeFont=Font{};
}
void Game::drawDisclaimer(){
 const bool ready=noticeFont.atlas.handle!=0;
 const auto& local=portLabels[int(device.language)];
 const auto& text=local.font&&!ready?portLabels[int(Language::English)]:local;
 Font& title=ready?noticeFont:p.title;
 Font& body=ready?noticeFont:p.body;
 const float a=opts.animation?ease(t/.22f)*ease((portReadTime-t)/.22f):1.f;
 const u32 tone=alpha(white,a);
 p.center("soft",480,194,810,470,alpha(rgb(129,31,76),a*.39f));
 p.img("cutin",0,2,W,540,tone);
 p.center("ruleDivider",480,178,518,2,alpha(paper,a*.84f));
 p.pic("coinFace",480,178,88,tone);
 title.draw(text.heading,480,247,36,alpha(rgb(255,87,151),a),1,728);
 body.draw(text.line1,480,313,26,tone,1,766);
 if(*text.line2)body.draw(text.line2,480,353,26,tone,1,766);
 if(t>=portSkipTime&&t<portReadTime-.18f)actionButton(get("SYS_05BTN_EVT_000"),814,434);
}

static constexpr int mainIds[]={0,1,2,3,5},sideIds[]={6,7,8,9,4};
static constexpr int linkLabels[]={63,40,50,60,61};
static float sideY(int j){return 263+38.f*j+(j==4?16:0);}
static float mainY(int j,bool full){return full?306+31.f*j:325+(j>2?j-1:j)*32.f;}
static constexpr const char* titleItems[]={"SYS_05BTN_TTL_000","SYS_05BTN_TTL_010","SYS_05BTN_TTL_005","SYS_05BTN_TTL_020","SYS_05BTN_TTL_061","SYS_05BTN_TTL_030"};

void Game::menuSpeak(const char* type,int count){
 // UI voice is independent of the paused dialogue and its mouth track.
 string key=fmt("SYS_%s_%03d",type,decor.pick(count)*10);
 if(!sound.has(key))return;
 menuVoice=get(key);menuVoiceTime=sound.replay(key);
}
void Game::showCredits(bool end){
 setScreen(Screen::Credits);endingCredit=end;scroll=-420;credits.clear();
 FILE*f=fopen((string(content)+(end?"credits2.bin":"credits.bin")).c_str(),"rb");
 char buf[1024];
 if(f){while(fgets(buf,sizeof(buf),f)){string s=buf;if(!s.empty()&&s.back()=='\n')s.pop_back();credits.push_back(s);}fclose(f);}
 sound.music(end?(ending==2?"bgm010":"bgm210"):"bgm170");
}
void Game::updateMenu(const Input&in){
 if(screen==Screen::Disclaimer){
  if(t>=portReadTime||(t>=portSkipTime&&(in.hit(Ok|Start)||in.tx>=0)))
   setScreen(Screen::Notice,0);
  return;
 }
 if(screen==Screen::Notice){
  if(t>=entrance::noticeTime||in.hit(Ok|Start|Back)||in.tx>=0){
   setScreen(Screen::Logo,0);opLength=length(introMovie(device.language));
   sound.play("T_PRERENDER_OP_SC",0,false);
  }
 }else if(screen==Screen::Logo){
  if(t>=opLength||in.hit(Ok|Back|Start|Select)||in.tx>=0){
   bool finished=t>=opLength;
   title();
   if(finished)menuSpeak("STARTUP",2);
  }
 }else if(screen==Screen::Title){
  if(in.hit(Back)){confirm(Prompt::Quit);return;}
  if(in.hit(Select)||in.tap(654,380,236,48)){
   tab=3;page=0;overlay(Layer::Book);sound.se("SwitchTab");return;
  }
  if(in.hit(Tri)){tab=4;page=0;overlay(Layer::Book);return;}
  if(in.hit(Square)){instructions();return;}
  const bool extra=challengeVisible();
  int hit=-1,old=menu;
  if(in.hit(R))hit=2;
  for(int j=0;j<5;j++){
   int id=mainIds[j];
   if((id!=2||extra)&&in.tap(385,int(mainY(j,extra))-15,190,31))hit=id;
   if(in.tap(68,int(sideY(j))-14,157,32))hit=sideIds[j];
  }
  if(in.tap(717,77,174,44))hit=10;
  bool left=menu==4||(menu>=6&&menu<=9);
  if(in.hit(Left|Right)){
   if(left)menu=0;
   else if(menu==10)menu=0;
   else menu=in.hit(Left)?6:10;
  }
  if(int dir=in.vertical()){
   if(menu==10)menu=0;
   else{
    const int* ids=left?sideIds:mainIds;
    int j=0;while(j<4&&ids[j]!=menu)++j;
    do j=cycle(j,dir,5);while(!left&&ids[j]==2&&!extra);
    menu=ids[j];
   }
  }
  if(menu!=old)sound.se("FocusButton",70);
  if(hit<0&&in.hit(Ok))hit=menu;
  if(hit>=0){
   if(disk.blocked()&&(hit<=2||(hit==10&&disk.status==JournalStatus::Protected))){
    sound.se("Error");journalNotice();return;
   }
   if(hit!=2||extra)menu=hit;
   sound.se("ClickButton");
   switch(hit){
    case 0:
     if(saved.hasRun(false))confirm(Prompt::Overwrite);
     else{sel=0;difficultyFocus=false;setScreen(Screen::Difficulty,0);sound.se("Opendialog");}
     break;
    case 1:
     if(!saved.hasRun(false)){sound.se("Error");notify(get("PSV_EMPTY"));}
     else{saved.selectRun(false);sound.se("me001",65);resume();if(screen==Screen::Explore||screen==Screen::Bar)menuSpeak("CONTINUE",3);}
     break;
    case 2:
     if(saved.hasRun(true))overlay(Layer::Challenge);
     else confirm(Prompt::Challenge);
     break;
    case 3:overlay(Layer::Settings);menuSpeak("SETTINGS",4);break;
    case 4:showCredits();break;
    case 5:confirm(Prompt::Quit);break;
    case 10:if(saved.writes||disk.status==JournalStatus::Damaged)confirm(Prompt::Reset);else sound.se("Error");break;
    default:overlay(Layer::Link,hit-6);break;
   }
  }
 }else if(screen==Screen::Difficulty){
  if(in.hit(Back)||in.tap(653,421,246,52)){title();return;}
  int old=sel;
  if(in.hit(Left|Right|Up|Down)){sel^=1;difficultyFocus=true;}
  if(in.tap(448,90,436,309))sel=in.ty>=244;
  if(sel!=old)sound.se("FocusButton",70);
  if(in.hit(Ok)||in.tap(339,402,245,51)){
   sound.se("ClickButton_Important");newGame(false,sel==1);
  }
 }else if(screen==Screen::Opening){
  if(!started){
   sound.stopReplay();started=true;t=0;openingLead=0;
   if(opts.animation){
    sound.se("DoorBell");speak("SYS_NEWGAME_000",3);openingLead=speakLength+.2f;
   }
  }
  if(suggestSkip&&t>=openingLead){confirm(Prompt::Skip);return;}
  if(t>=openingLead||in.hit(Ok|Back|Select)||in.tap(775,469,185,75)){
   sound.hush();sound.music("");play(Story::Intro);
  }
 }else if(screen==Screen::Credits){
  scroll+=dt*((in.held&(Down|R|Ok))?428.f:(in.held&(Up|L))?-224.f:52.f);
  scroll=max(scroll,-420.f);
  if(in.hit(Back|Start|Select)||in.tap(765,475,195,69)||scroll>float(credits.size()*28)+85){
   if(endingCredit){endingCredit=false;if(ending==2||ending==9)play(Story::ExitEpilogue);else startEnding(ending);}
   else title();
  }
 }
}
void Game::drawTitle(float clock,bool departing){
 namespace u=entrance;
 // WB_Title.FadeInV2 plays backwards while the door is advancing.
 float t0=opts.animation?clock:1.3f;
 if(t0<=0)return;
 const float titleFade=ease(t0/u::fadeIn),frameFade=departing?ease((t0-.93f)/.27f):titleFade;
 const bool extra=challengeVisible();
 auto mainAlpha=[&](int i){return ease((t0-u::mainSlots[i])/u::slideTime);};
 auto sideAlpha=[&](int i){return ease((t0-u::sideSlots[i])/u::slideTime);};
 if(!departing)p.film("T_PRERENDER_TITLE",max(0.f,titleTime-.16f),true,alpha(white,ease(t0/.2f)));
 p.center(titleArt(device.language),480,195,412,device.language==Language::Japanese?176:192,alpha(white,titleFade));
 for(int j=0;j<5;j++){
  int id=mainIds[j];float a=mainAlpha(j);
  if((id==2&&!extra)||a<=0)continue;
  float y=mainY(j,extra)+1+25*(1-a);
  bool focus=menu==id,blocked=id==1&&!saved.hasRun(false),pressed=focus&&(held&Ok)&&!departing&&layer==Layer::None;
  const char* key=pressed?"baseDown":focus?"focusOld":"baseNormal";
  u32 tint=blocked?rgb(84,70,78,185):focus?white:rgb(8,3,10);
  p.center(key,480,y,160,28,alpha(tint,a));
  p.text(get(titleItems[id]),480,y-8,13.3f,alpha(blocked?rgb(147,19,57):focus?white:pink,a),1,145);
  if(!departing&&focus&&!blocked&&layer==Layer::None)padMark(Ok,388,y,24,a);
 }
 for(int j=0;j<5;j++){
  int id=sideIds[j];float a=sideAlpha(j);
  if(a<=0)continue;
  float y=sideY(j)+2,x=116-50*(1-a);
  p.center(menu==id?"focus":"button",x,y,166,28,alpha(white,a));
  if(!departing&&menu==id&&layer==Layer::None)padMark(Ok,x+96,y,22,a);
  float width=j==1?.76f:j==2?.82f:.98f;
  // The cut-in covers x < 69. Keep longer translations inside its edge.
  const auto& text=get(fmt("SYS_05BTN_TTL_%03d",linkLabels[j]));
  bool wide=p.body.width(text,13.3f)*width>107;
  p.body.draw(text,x+(wide?16:10),y-8,13.3f,alpha(white,a),1,wide?118:107,width);
 }
 p.center(menu==10?"focus":"button",805,101,149,29,alpha(menu==10?white:rgb(200,190,195,148),titleFade));
 p.text(get("SYS_05BTN_TTL_070"),805,93,14,alpha(menu==10?white:rgb(193,184,190,155),titleFade),1,141);
 if(!departing&&menu==10&&layer==Layer::None&&(saved.writes||disk.status==JournalStatus::Damaged))padMark(Ok,718,101,24,titleFade);
 if(!departing){
  const int count=profile.trophyCount();
  p.center("button",795,404,187,34,alpha(white,titleFade));
  if(layer==Layer::None)padMark(Select,675,404,28,titleFade);
  medal(true,721,404,23,titleFade);
  p.text(get("PSV_ACHIEVEMENTS"),740,395,15,alpha(paper,titleFade),0,78);
  p.text(fmt("%d / %d",count,AchievementCount),871,395,15,alpha(rgb(255,215,143),titleFade),2,48);
 }
 label(fmt("PSV %s",appVersion),75,76,u::versionSize,alpha(white,titleFade),0);
 label("©Alliance Arts Inc.",880,445,u::versionSize,alpha(white,titleFade),2,219);
 p.img("cutin",0,2,W,540,alpha(white,frameFade));
}
void Game::drawMenu(){
 namespace u=entrance;
 if(screen==Screen::Disclaimer){drawDisclaimer();return;}
 if(screen==Screen::Notice){
  float out=opts.animation?ease((t-u::spinAt)/(u::noticeTime-u::spinAt)):0;
  float a=opts.animation?ease(t/u::fadeIn)*(1-out):1.f;
  p.text(get("SYS_ATTENTION_010"),u::textLeft,123,u::headSize,alpha(rgb(208,25,97),a),0,u::textWidth);
  p.paragraph(get("SYS_ATTENTION_020"),u::textLeft,176.5f,16.3f,u::textWidth,11,alpha(white,a),0,u::lineHeight*1.50f);
  float w=u::famW*(1-out),h=u::famH*(1-out);
  p.actor.play(p.movies,tag("T_FAM_STANDBY_A_TYPEC_07"),t,true,u::famCX-w*.5f,u::famCY-h*.5f,w,h,
               alpha(white,a),out*u::spinDegrees*Deg);
  return;
 }
 if(screen==Screen::Logo){
  p.film(introMovie(device.language),t);
  float cx=u::skipLeft+u::skipW*.5f,cy=u::skipTop+u::skipH*.5f;
  actionButton(get("SYS_05BTN_EVT_000"),cx,cy);
  return;
 }
 if(screen==Screen::Opening){
  if(started){
   // The localized opening belongs to WB_Boot. A new game uses the
   // door track and the welcome line, then goes straight to the comic.
   if(t<openingLead){
    // The movie changes four display frames after the title starts
    // receding. End on black instead of stretching its last JPEG.
    float door=t-.125f;
    if(door<0)p.film("T_PRERENDER_TITLE",max(0.f,titleTime+t-.16f),true);
    else if(door<3.f)p.fam("T_PRERENDER_DOOR_OPEN",door,0,0,W,H,false);
    if(t<.75f)drawTitle(1.2f-1.6f*t,true);
    if(!saying.empty())battleCaption(94,765);
   }
   if(p.art.worker)p.art.prepare(tag("T_EVENT_000_020"));
  }
  return;
 }
 if(screen==Screen::Credits){
  for(int i=max(0,int(scroll/28)-1);i<int(credits.size())&&i*28-scroll<544;i++){
   float y=i*28-scroll;
   const string&s=credits[i];size_t a=s.find('\t'),b=s.rfind('\t');if(a==string::npos||a==b)continue;
   string left=s.substr(0,a),center=s.substr(a+1,b-a-1),right=s.substr(b+1);
   if(!center.empty())p.text(center,480,y,21,blush,1,834);
   if(!left.empty())p.text(left,455,y,18,muted,2,418);
   if(!right.empty())p.text(right,505,y,18,paper,0,414);
  }
  p.img("shade",0,510,960,34,black);label(btn(false)+"  "+get("SYS_05BTN_SET_052"),928,509,15,muted,2);
  return;
 }
 drawTitle(screen==Screen::Title?t:1.3f);
 bool extra=challengeVisible();
 if(screen==Screen::Title){
  if(layer==Layer::None&&t>3.1f){
   string hint=keyName(Square)+"  "+get("PSV_HELP")+"      "+keyName(Tri)+"  "+get("PSV_BOOK");
   if(!extra)hint+="      "+keyName(R)+"  "+get("SYS_05BTN_TTL_005");
   label(hint,480,489,14,muted,1,528);
  }
  return;
 }
 p.rect(0,0,W,H,rgb(0,0,0,211));
 p.img("cutin",0,2,W,540);
 menuHeading(get("SYS_SELECT_DIFFICULTY"));
 const auto& storySlot=saved.slot(false);
 const auto player=storySlot.profile.atDifficulty(storySlot.run.hard!=0,sel!=0);
 if(auto* coin=p.art.get(tag("money")))gpu::quad(*coin,69,104,185,48,white,0,18.f*coin->w/203.f,0,185.f*coin->w/203.f,float(coin->h));
 boardNumber(player.coins,151,126,18.75f,106,false);
 showStats(player,sel!=0,true,90,178);
 for(int i=0;i<2;++i){
  float y=95+157*i;
  box(457,y+1,419,u::diffH);
  p.pic("boxCheck",499,y+33,22);
  if(sel==i)p.pic("cardCheck",506,y+21,30);
  p.center("white",676,y+29,253,18.5f);
  p.text(get(fmt("SYS_SELECT_DIFFICULTY_0%d_TITLE",i+1)),676,y+22,u::diffTitle,black,1,205);
  p.paragraph(get(fmt("SYS_SELECT_DIFFICULTY_0%d_TEXT",i+1)),492,y+61,u::diffDetail,355,4,white,0,1.22f);
  if(sel!=i)p.rect(457,y+1,419,140,rgb(6,2,8,135));
 }
 button(get("SYS_05BTN_SET_051"),461,427,230,41,difficultyFocus,true,18);
 button(get("SYS_05BTN_SET_052"),775,448,224,40,false,true,18);
 if(layer==Layer::None){
  padMark(Ok,415,427,26);padMark(Back,731,448,26);
  padMark(sel?Up:Down,436,sel?121.f:278.f,25);
 }
}
void Game::showStats(const Profile& player,bool hard,bool difficulty,float x,float y){
 const auto& stats=player.stats();
 const int xp=player.gaugeXP(hard),limit=player.gaugeLimit(hard);
 const float w=290;
 if(difficulty){
  // WB_DifficultySelect embeds WB_GameOver_Gauge but narrows the XP bar.
  const float around=player.level>=10?23.5f:14.5f;
  label(get("SYS_05BTN_MNU_015"),223-around,197,20,white,1,69,true);
  p.score.draw(fmt("%d",player.level),244,167,55,mint,1,52);
  p.score.draw("/20",246+around,195,22,white,0,63);
  p.img("barneg",129,222,278,15);
  if(xp)p.img("barpos",129,222,278*sat(float(xp)/limit),15,rgb(255,187,255));
  p.text(fmt("%d / %d",xp,limit),250,222,12,black,1,248);
  p.pic("glass",120.5f,222,45);
  const int values[]={stats.cap,stats.lives,stats.start,stats.hand};
  for(int i=0;i<4;i++){
   float yy=266+30*i;
   p.center("ruleDivider",254,yy+22,315,1.3f,alpha(white,.7f));
   p.text(get(fmt("SYS_05BTN_MNU_%03d",20+i)),104,yy,16,white,0,220);
   constexpr int base[]={levels[0].cap,levels[0].lives,levels[0].start,levels[0].hand};
   int added=values[i]-base[i];
   p.text(added>0?fmt("%d (+%d)",values[i],added):fmt("%d",values[i]),399,yy-3,entrance::diffValue,white,2,105);
  }
  return;
 }
 const float levelX=x+151;
 const float spread=player.level>=10?23.5f:15;
 p.text(get("SYS_05BTN_MNU_015"),levelX-24-spread,y+25,22,white,1,69);
 p.score.draw(fmt("%d",player.level),levelX,y,50,rgb(67,255,174),1,55);
 p.score.draw("/20",levelX+2.f+spread,y+24,22.67f,white,0,65);
 float barX=x+44,barWidth=265;
 p.img("barneg",barX,y+48,barWidth,15);
 if(xp)p.img("barpos",barX,y+48,barWidth*sat(float(xp)/limit),15);
 p.text(fmt("%d/%d",xp,limit),x+177,y+49,10.67f,black,1,w-33);
 p.pic("glass",x+24,y+46,50);
 const int now[]={screen==Screen::Battle?d.cap:run.maxDrunk(player),run.candles,run.startCards(player),run.maxHand(player)};
 const int bonus[]={run.capBonus(),0,run.soul[Blessed],run.soul[Gold]+run.soul[Silver]};
 for(int i=0;i<4;i++){
  int value=now[i];
  float cy=y+79+24*i;
  p.center("ruleDivider",x+164,cy+18,300,1,alpha(white,.5f));
  p.text(get(fmt("SYS_05BTN_MNU_%03d",20+i)),x+14,cy,16,white,0,w-98);
  p.price.draw(fmt("%d",value),x+254,cy,16,white,2,63);
  if(bonus[i])p.price.draw(fmt("(+%d)",bonus[i]),x+264,cy,16,white,0,59);
 }
}
void Game::pause(){sound.se("OpenMenu");overlay(Layer::Pause);if(screen==Screen::Battle)menuSpeak("POSE",5);}
void Game::instructions(int i){sub=0;page=clamp(i,0,9);overlay(Layer::Guide);sound.se("OpenInfoPanel");}
void Game::acceptPrompt(){
 layer=Layer::None;
 switch(prompt){
 case Prompt::Quit:{
  if(!introBattle&&(screen==Screen::Explore||screen==Screen::Bar))checkpoint(InBar,false);
  else mergeProgress();
  // Wait only on an explicit exit. Keep the current menu and music
  // alive if saving failed so the player can cancel or retry.
  if(!save()||!disk.finish(saved)){
   if(!disk.blocked())reportSaveFailure();
   layer=previous;confirm(Prompt::Unsaved);return;
  }
  dismissSaveFailure();
  [[fallthrough]];
 }
 case Prompt::Unsaved:
  sound.music("");sound.hush();sound.se("me007",58);menuSpeak("EXIT",3);
  leaving=true;exitDelay=max(1.25f,menuVoiceTime+.15f);break;
 case Prompt::Overwrite:sel=0;difficultyFocus=false;setScreen(Screen::Difficulty,0);sound.se("Opendialog");break;
 case Prompt::Challenge:newGame(true,false);break;
 case Prompt::ReturnTitle:title();break;
 case Prompt::Skip:
  sound.hush();speakTime=0;
  if(screen==Screen::Opening||story==Story::Intro||story==Story::Meet||story==Story::Accept||story==Story::Refuse){
   profile.hasIntro=1;beginDuel();
  }else if(current<int(lines.size())){
   int begin=current;
   while(current<int(lines.size())&&lines[current].answers.empty()&&
         lines[current].view!="fragment-pick"&&lines[current].view!="item2")current++;
   if(current>=int(lines.size()))endScript();
   else if(current!=begin)cue(current);
  }
  break;
 case Prompt::Reset:{
  const bool ok=disk.eraseProgress(saved);
  restoreAchievements();live=saved.current;title();
  if(ok){dismissSaveFailure();notify(get("PSV_CLEARED"));}
  else if(disk.blocked())journalNotice();
  else reportSaveFailure();
  break;
 }
 case Prompt::Door:play(Story::OpeningDoor);break;
 case Prompt::Rest:play(Story::Room);break;
 case Prompt::Documents:play(Story::Secret);break;
 case Prompt::Finish:play(heading==0?Story::FinalClose:Story::FinalStay);break;
 case Prompt::Restart:resume(true);break;
 }
}
static int bookSize(int tab){constexpr int sizes[]={12,19,22,AchievementCount,11};return sizes[clamp(tab,0,4)];}
// The PC ending plates and the preceding story illustrations are distinct
// assets. Let a player revisit both, keeping every plate in its authored colour.
static vector<string> unlockedArt(int id){
 vector<string> keys{fmt("T_ENDING_%03d",id*10)};
 auto scenes=[&](int a,std::initializer_list<int> ids){for(int n:ids)keys.push_back(fmt("T_EVENT_%03d_%03d",a,n));};
 switch(id){
  case 0:scenes(0,{20,40,50,80,95,100,120});scenes(20,{1,2,3,10,20,25});break;
  case 1:scenes(40,{10,20,30,40,50});break;
  case 2:scenes(10,{50});scenes(30,{0,5,10,20,25,40,50,60});break;
  case 3:scenes(10,{50});scenes(30,{0,5,20});break;
  case 5:scenes(20,{1,2,3});break;
  case 6:for(int i=0;i<3;i++)keys.push_back(fmt("T_SPECIALART_%03d",i*10));break;
  case 7:scenes(20,{10,20});break;
  case 8:scenes(50,{30,40,60,70,80});break;
  case 9:scenes(60,{10,20,30,40});break;
  default:break;
 }
 return keys;
}
void Game::updateLayer(const Input&in){
 if(layer==Layer::Guide&&sub==98&&screen==Screen::Soul){
  if(in.hit(Ok|Back|Start|Tri|Select|Square)||in.tap(368,308,224,60)){
   layer=Layer::None;sub=0;sound.se("CancelSelected");
  }
  return;
 }
 if(layer==Layer::ItemRead){
  if(in.tx>=0)touchChoice=true;
  else if(in.pressed)touchChoice=false;
  if(in.hit(Ok|Back|Start)||in.tap(345,432,270,72)){
   layer=Layer::None;sound.se("ClickButton");
  }
  return;
 }
 if(layer==Layer::Link){
  if(in.hit(Ok|Back|Start|Tri|Square)||in.tx>=0){layer=Layer::None;sound.se("CancelSelected");}
  return;
 }
 if(layer==Layer::Challenge){
  if(in.hit(Back|Start)){layer=Layer::None;sound.se("CancelSelected");return;}
  if(menuInput(in,row,2,480,244,234,50)){
   layer=Layer::None;
   if(row==0){saved.selectRun(true);resume();}
   else confirm(Prompt::Challenge);
  }
  return;
 }
 if(layer==Layer::Guide&&sub==99&&(screen==Screen::Battle||screen==Screen::Bar||screen==Screen::Soul||screen==Screen::Ending||showingLevel())){
  if(in.hit(Ok|Back|Start|Tri|Select|Square)||in.tap(368,343,224,52)){
   if(previous==Layer::Inspect){
    row=clamp(inspectReturn,0,max(0,d.count-1));inspectReturn=-1;
    layer=Layer::Inspect;previous=Layer::None;
   }else layer=previous==Layer::Pause?Layer::Pause:Layer::None;
   sub=0;sound.se("CancelSelected");
  }
  return;
 }
 if(seeTable()){
  if(in.hit(Tri|Back|Ok|Start|Select|Square)||in.tap(704,466,212,59)){
   if(phase==Phase::Hand){
    handEnter=.10f;firstHand=false;camTilt=seatTilt();
    // Returning by tapping the right side leaves the pointer over Duel.
    // Highlight it without confirming. A button return keeps card focus.
    if(in.tap(766,466,150,59)){duelReady=true;focusTime=0;}
   }
   layer=Layer::None;sound.se("CancelSelected");
  }
  return;
 }
 if(layer==Layer::Inspect){
  if(d.count&&!inspectBack&&in.tap(676,388,46,74)){
   inspectReturn=row;instructions(2);sub=99;return;
  }
  if(in.tap(727,420,181,59)){layer=Layer::None;sound.se("CancelSelected");return;}
  if(d.count&&(in.hit(Down)||(inspectBack&&in.hit(Up)))){
   inspectBack=!inspectBack;sound.se("FocusButton",68);return;
  }
  if(in.hit(Up|Back|Ok|Tri|Square|Start|Select)||in.tap(0,480,960,64)||in.tap(842,0,118,92)){
   layer=Layer::None;sound.se("CancelSelected");return;
  }
  int pick=tapCard(in);
  if(pick>=0){row=pick;inspectBack=false;lt=0;sound.se("FocusButton",68);return;}
  int delta=in.horizontal()+int(in.hit(R))-int(in.hit(L));
  if(in.tap(0,90,349,385))delta=-1;
  if(in.tap(610,90,350,385))delta=1;
  if(delta&&d.count>0){inspectBack=false;row=cycle(row,delta,d.count);lt=0;sound.se("FocusButton",68);}
  return;
 }
 if(layer==Layer::Book&&(tab==4||tab==1)&&gallery>=0){
  if(in.hit(Back|Square|Start|Tri|Select)||in.tap(810,477,150,67)){gallery=-1;sound.se("CancelSelected");return;}
  int delta=in.horizontal()+int(in.hit(R))-int(in.hit(L));
  if(in.tap(0,0,320,544))delta=-1;
  if(in.hit(Ok)||in.tap(640,0,320,477))delta=1;
  if(delta){
   if(tab==4)gallery=cycle(gallery,delta,int(unlockedArt(page).size()));
   else for(int i=1;i<=3;i++){int next=cycle(page-16,delta>0?i:-i,3)+16;if(noteSeen(next)){page=next;break;}}
   sound.se("ArtNext");lt=0;
  }
  return;
 }
 if(layer==Layer::Book&&gallery<0&&useCatalog(in))return;
 if(layer==Layer::Backlog){updateBacklog(in);return;}
 if(layer==Layer::Confirm){
  if(prompt==Prompt::Skip&&(screen==Screen::Opening||story==Story::Intro)&&
     (in.hit(Square)||in.tap(260,380,440,44))){
   layer=Layer::None;sound.stopCinematic();sound.hush();story=Story::Intro;endScript();return;
  }
  if(in.hit(Back)){layer=previous;sound.se("CancelSelected");return;}
  bool choose=false;
  if(shortPrompt()){
   bool single=prompt==Prompt::Skip&&screen!=Screen::Opening&&story!=Story::Intro&&story!=Story::Meet&&story!=Story::Accept&&story!=Story::Refuse;
   if(in.horizontal()||in.vertical()){option=1-option;sound.se("FocusButton",70);}
   for(int i=0;i<2;i++)if(in.tap(361,284+46*i-(single?15:0),238,40)){option=i;choose=true;}
   choose=choose||in.hit(Ok);
  }else choose=menuInput(in,option,2,365,376,208,230,true);
  if(choose){
   sound.se("ClickButton");
   if(option==0)acceptPrompt();else layer=previous;
  }
  return;
 }
 if(layer==Layer::Pause){
  if(pauseSoulInput(in))return;
  if(in.hit(Back|Start)){sound.stopReplay();menuVoiceTime=0;layer=Layer::None;return;}
  constexpr int sequence[]={0,2,4,5,6};
  int dir=in.vertical();
  if(dir){
   int i=0;while(i<4&&sequence[i]!=row)i++;
   row=sequence[cycle(i,dir,5)];sound.se("FocusButton",70);
  }
  int pick=-1;
  for(int j=0;j<4;j++)if(in.tap(513,179+j*59,254,47))pick=sequence[j+1];
  if(in.tap(712,427,193,52))pick=0;
  if(in.hit(Tri)||in.tap(84,157,376,258)||in.tap(81,423,133,59))pick=1;
  if(in.hit(Square)||in.tap(215,423,145,59))pick=3;
  if(pick>=0||in.hit(Ok)){
   if(pick>=0)row=pick;
   sound.stopReplay();menuVoiceTime=0;sound.se("ClickButton");
   switch(row){
    case 0:layer=Layer::None;break;
    case 1:overlay(Layer::Status);break;
    case 2:overlay(Layer::Book);tab=page=0;break;
    case 3:instructions();break;
    case 4:overlay(Layer::Settings);menuSpeak("SETTINGS",4);break;
    case 5:confirm(Prompt::ReturnTitle);break;
    case 6:confirm(Prompt::Quit);break;
   }
  }return;
 }
 if(layer==Layer::Jump){
  if(in.hit(Back|Select)){layer=Layer::None;return;}
  if(menuInput(in,row,int(points.size()),750,89,321,jumpSpacing())){
   int pick=row;layer=Layer::None;moveTo(pick);
  }
  return;
 }
 if(layer==Layer::Settings){updateSettings(in);return;}
 if(in.hit(Back|Start|Tri|Select)||in.tap(814,484,146,60)){
  layer=previous==Layer::Pause?Layer::Pause:Layer::None;row=0;sound.se("CancelSelected");return;
 }
 if(layer==Layer::Guide){
  int delta=in.horizontal()+in.vertical()+int(in.hit(R))-int(in.hit(L));
  if(in.tap(14,150,143,255))delta=-1;
  if(in.tap(804,150,141,255))delta=1;
  if(in.hit(Ok)||in.tap(290,435,383,101)){
   if(page==9||sub==99){layer=previous==Layer::Pause?Layer::Pause:Layer::None;row=sub=0;return;}
   delta=1;
  }
  if(delta){page=cycle(page,delta,10);sound.se("SwitchTab");}
 }else if(layer==Layer::Book){
  if((tab==4&&(in.hit(Square)||in.tap(239,110,482,266))&&(profile.endings&(1<<page)))||
     (tab==1&&page>=16&&noteSeen(page)&&(in.hit(Square)||in.tap(103,153,354,246)))){
   gallery=0;galleryShown=-1;lt=0;sound.se("ArtNext");return;
  }
  int delta=int(in.hit(R))-int(in.hit(L));
  if(in.tap(82,49,800,48))delta=(in.tx-82)/160-tab;
  if(delta){tab=cycle(tab,delta,5);page=0;sound.se("SwitchTab");return;}
  if(tab==3){selectAchievement(in);return;}
  int size=bookSize(tab);
  int dir=in.horizontal()+in.vertical();
  if(in.tap(35,119,89,335))dir=-1;
  if(in.tap(830,119,93,335)||in.hit(Ok))dir=1;
  if(dir){page=cycle(page,dir,size);sound.se("FocusButton");}
 }else if(layer==Layer::Status&&in.hit(Ok|Square)){layer=previous==Layer::Pause?Layer::Pause:Layer::None;row=0;}
}

static float pauseSlot(int i,int count){return 162.f+i*min(56.f,292.f/max(1,count-1));}
bool Game::pauseSoulInput(const Input&in){
 int items[7],n=run.recentSouls(items);
 if(n<1||in.hit(Start)){pauseSoul=-1;return false;}
 if(in.horizontal()){
  pauseSoul=pauseSoul<0?(in.horizontal()<0?n-1:0):cycle(pauseSoul,in.horizontal(),n);
  sound.se("FocusButton",70);return true;
 }
 if(in.ty>=374&&in.ty<442){
  int nearest=-1;float dx=28;
  for(int i=0;i<n;i++){
   float dist=fabsf(pauseSlot(i,n)-in.tx);
   if(dist<dx){nearest=i;dx=dist;}
  }
  if(nearest>=0){
   pauseSoul=pauseSoul==nearest?-1:nearest;
   sound.se(pauseSoul<0?"CancelSelected":"FocusButton",70);return true;
  }
 }
 if(pauseSoul>=0){
  if(in.hit(Ok|Back)||in.tx>=0){
   pauseSoul=-1;sound.se("CancelSelected");return true;
  }
  if(in.vertical()||in.hit(Tri|Square))pauseSoul=-1;
 }
 return false;
}
void Game::drawPauseSouls(){
 int items[7],n=run.recentSouls(items);
 p.text(get("SYS_05BTN_MNU_024"),142,352,16,white,0,96);
 for(int i=0;i<n;i++){
  int id=items[i],icon=soulDetail(id,run.soul[id]).sprite;
  float x=pauseSlot(i,n);
  if(i==pauseSoul)p.rect(x-24,378,48,56,rgb(255,255,255,36));
  p.pic(flips::soulMenu[icon].at(lt,true),x+1,408,96);
 }
 if(pauseSoul<0||pauseSoul>=n)return;
 // WB_GameMenu.SoulPopup. Descriptions come from the acquired rank, not
 // the next offer which can have a different name, effect and price.
 int id=items[pauseSoul],rank=id<=Gluttony&&(run.boost&(1<<id))?5:run.soul[id];
 string key=run.soulKey(id,rank);
 p.rect(99,262,421,95,rgb(27,25,30,249));
 p.img("box",96.5f,259.5f,427,100);
 p.center("green",310,279,260,18);
 p.text(get(key+"_NAME"),310,271,14.67f,black,1,234,true);
 const string&body=get(key+"_TEXT");
 int lines=p.paragraph(body,126.5f,0,12,367,4,0);
 p.paragraph(body,126.5f,313-(lines-1)*7.5f,12,367,4,mint,0,1.25f);
}
void Game::drawPause(){
 p.img("cutin",0,2,W,540);
 menuHeading(get("SYS_05BTN_MNU_000"));
 if(auto* coin=p.art.get(tag("money")))gpu::quad(*coin,69,87,166,43,white,0,14.f*coin->w/180.f,0,166.f*coin->w/180.f,float(coin->h));
 boardNumber(profile.coins,127,110,21,106,false);
 p.center("white",735,103,260,20);
 p.text(roundTitle(),735,94,14.67f,black,1,222);
 if(screen==Screen::Battle)p.price.draw(fmt("TURN %d",d.turn),735,121,20,white,1,173);
 // BackgroundImage in WB_GameMenu has a partial border at each end.
 // The menu's content canvas clips the wide DialogueBox_sub brush.
 menuPanel(160,265);
 showStats(profile,run.hard,false,126,160);
 drawPauseSouls();
 for(int j=0;j<4;j++){
  constexpr int order[]={2,4,5,6};
  button(get(fmt("SYS_05BTN_MNU_%03d",10+j)),640,205+59*j,240,36,pauseSoul<0&&row==order[j],true,18);
 }
 button(get("SYS_05BTN_MNU_014"),811,451,155,28,row==0&&pauseSoul<0,true,16);
 label(keyName(Tri)+"  "+get("SYS_05BTN_ING_090")+"      "+keyName(Square)+"  "+get("PSV_HELP"),111,445,14,muted,0,448);
}
bool Game::shortPrompt()const{
 return prompt==Prompt::Overwrite||prompt==Prompt::Skip;
}
void Game::drawShortPrompt(){
 namespace u=entrance;
 bool first=screen==Screen::Opening||story==Story::Intro||story==Story::Meet||story==Story::Accept||story==Story::Refuse;
 string text=get(prompt==Prompt::Overwrite?"SYS_05BTN_TTL_080":first?"SYS_CONTINUE_EVE_SKIP":"SYS_CONTINUE_EVE_SKIP_NORMAL");
 float fade=opts.animation?ease((lt+1.f/60)/u::dialogIn):1.f;
 float shift=text.find('\n')==string::npos?15.f:0.f;
 u32 color=alpha(white,fade);
 p.rect(0,0,W,H,alpha(black,u::dim*fade));
 p.img("panel",250,172+shift,460,104-2*shift,color);
 p.paragraph(text,480,199+shift,u::dialogText,414,2,color,1,1.48f);
 for(int i=0;i<2;++i){
  float y=306+46*i-shift;
  bool active=option==i;
  p.center(active?(held&Ok?"pickDown":"pickFocus"):"pickNormal",480,y,235,40,color);
  p.text(get(i?"SYS_05BTN_SET_062":"SYS_05BTN_SET_061"),480,y-11,18,active?color:alpha(ink,fade),1,140);
  padMark(active?Ok:(i?Down:Up),437,y,26,fade);
 }
 if(prompt==Prompt::Skip&&(screen==Screen::Opening||story==Story::Intro)){
  label((keyHints?string():keyName(Square)+"   ")+get("PSV_SKIP"),keyHints?493:480,393,15,alpha(muted,fade),1,404);
  padMark(Square,370,402,23,fade);
 }
}
void Game::drawLayer(){
 if(layer==Layer::Confirm&&shortPrompt()){drawShortPrompt();return;}
 if(layer==Layer::ItemRead){drawItemGet(row);return;}
 if(layer==Layer::Guide&&sub==98&&screen==Screen::Soul){
  p.rect(0,0,W,H,rgb(0,0,0,187));
  trickPlate(sinCard[clamp(soulId,0,6)],clamp(run.nextRank(soulId),1,4),186);
  button(get("SYS_05BTN_MNU_060"),480,337,191,28,false,true,16);padMark(Ok,438,337,24);return;
 }
 if(layer==Layer::Inspect){drawInspection();return;}
 if(seeTable()){
  button(get("SYS_05BTN_SET_052"),805,497,192,28,false,true,16);padMark(Back,764,497,24);return;
 }
 if(layer==Layer::Guide&&sub==99&&(screen==Screen::Battle||screen==Screen::Bar||screen==Screen::Soul||screen==Screen::Ending||showingLevel())&&page<7){
  if(previous==Layer::Inspect)drawInspection();
  const bool inBattle=screen==Screen::Battle;
  const float reveal=inBattle&&opts.animation&&opts.effects?sat((lt+1.f/30)/.20f):1.f;
  const u32 paperTone=alpha(white,reveal);
  p.rect(0,0,W,H,alpha(rgb(0,0,0,187),reveal));
  p.img("panel",245,164,470,175,paperTone);
  p.center("white",480,199,218,26,paperTone);
  p.text(get(fmt("HELP_%03d_TITLE",page*10)),480,191.16f,14,alpha(black,reveal),1,183.12f,true);
  p.paragraph(get(fmt("HELP_%03d_TEXT",page*10)),291,225,13.5f,382,5,paperTone,0,2.25f);
  bool focus=!inBattle||!touchBattle;
  p.center(held&Ok?"pickDown":focus?"pickFocus":"pickNormal",480,368,191,28,paperTone);
  p.body.draw(get("SYS_05BTN_MNU_060"),480,355,17,focus?paperTone:alpha(ink,reveal),1,80,.79f);
  padMark(Ok,440,368,24,reveal);return;
 }
 p.rect(0,0,W,H,rgb(5,0,9,175));
 switch(layer){
  case Layer::Pause:drawPause();break;
  case Layer::Challenge:
   button(get("SYS_05BTN_TTL_010")+"  "+numberText("SYS_05BTN_TURN_010",saved.slot(true).run.round),480,244,235,38,row==0,true,18);
   button(get("SYS_05BTN_TTL_000"),480,294,235,38,row==1,true,18);
   break;
  case Layer::Link:{
   auto& ln=titleLinks[clamp(row,0,3)];
   box(196,74,568,394);
   titleStrip(get(fmt("SYS_05BTN_TTL_%03d",linkLabels[clamp(row,0,3)])),480,114,315,white,20);
   int scale=231/ln.size,edge=scale*ln.size,x0=480-edge/2,y0=263-edge/2;
   p.rect(x0-10,y0-10,edge+20,edge+20,white);
   for(int y=0;y<ln.size;y++)for(int x=0;x<ln.size;){
    int first=x++;
    if(!(ln.rows[y]&(1ull<<first)))continue;
    while(x<ln.size&&(ln.rows[y]&(1ull<<x)))++x;
    p.rect(x0+first*scale,y0+y*scale,(x-first)*scale,scale,black);
   }
   label(ln.url,480,394,15,white,1,529);
   label(btn(false)+"  "+get("SYS_05BTN_SET_052"),480,429,16,mint,1,239);
   break;
  }
  case Layer::Confirm:{
   string text;bool big=false;
   switch(prompt){
    case Prompt::Quit:text=get("SYS_05BTN_TTL_090");break;
    case Prompt::Unsaved:text=get("PSV_SAVE_QUIT");break;
    case Prompt::Overwrite:case Prompt::Skip:return;
    case Prompt::Challenge:text=get("SYS_DIALOGUE_99inHELL_TEXT")+"\n"+get(saved.hasRun(true)?"PSV_OVERWRITE":"PSV_SEPARATE");big=true;break;
    case Prompt::ReturnTitle:text=get("PSV_TO_TITLE");break;
    case Prompt::Reset:text=get("PSV_ERASE");break;
    case Prompt::Door:text=get("PSV_DOOR");break;
    case Prompt::Rest:text=get("BAR_F_NEXTBATTLE_PHASE000_110");break;
    case Prompt::Documents:text=get("SYS_BAR_FAMROOM_DOCUMENTS");break;
    case Prompt::Finish:text=get("EVE_240_080");break;
    case Prompt::Restart:text=get("PSV_RETRY");break;
   }
   if((prompt==Prompt::Quit||prompt==Prompt::ReturnTitle)&&screen==Screen::Battle)text+="\n"+get("PSV_ROUND_RESTART");
   box(131,big?67:135,698,big?387:305,true);
   titleStrip(big?get("SYS_05BTN_TTL_005"):prompt==Prompt::Reset?get("SYS_05BTN_TTL_070"):get("SYS_05BTN_SET_051"),480,big?108:182,380,pink,24);
   p.paragraph(text,480,big?150:242,big?18:22,596,big?8:3,paper,1);
   button(prompt==Prompt::Documents?get("SYS_BAR_FAMROOM_DOCUMENTS_READ"):prompt==Prompt::Finish?get("EVE_240_CHOICE_YES"):get("SYS_05BTN_SET_061"),365,376,208,46,option==0);
   button(prompt==Prompt::Documents?get("SYS_BAR_FAMROOM_DOCUMENTS_CANCEL"):prompt==Prompt::Finish?get("EVE_240_CHOICE_NO"):get("SYS_05BTN_SET_062"),595,376,208,46,option==1);
   padMark(option==0?Ok:Left,284,376,26);padMark(option==1?Ok:Right,514,376,26);
   break;
  }
  case Layer::Guide:drawGuide();break;
  case Layer::Book:drawCollection();break;
  case Layer::Settings:drawSettings();break;
  case Layer::Jump:drawMap();break;
  case Layer::Inspect:drawInspection();break;
  case Layer::Status:drawStatus();break;
  case Layer::Backlog:drawBacklog();break;
  default:break;
 }
}
void Game::updateBacklog(const Input&in){
 if(in.hit(Back|Tri|Start)||in.tap(755,480,205,64)){
  sound.stopReplay();sound.se("CancelSelected");layer=Layer::None;return;
 }
 int n=int(history.size());
 if(!n){layer=Layer::None;return;}
 int delta=in.vertical()+in.horizontal()+3*(int(in.hit(R))-int(in.hit(L)));
 int old=row;row=clamp(row+delta,0,n-1);
 bool listen=in.hit(Ok)||in.tap(263,480,400,64);
 if(in.tap(108,96,745,366)){
  int i=clamp(old-1,0,max(0,n-3))+(in.ty-96)/122;
  if(i<n){if(i==old)listen=true;row=i;}
 }
 if(row!=old){sound.stopReplay();sound.se("FocusButton",68);lt=0;}
 if(listen){
  if(sound.has(history[row]))sound.replay(history[row]);
  else sound.se("Error");
 }
}
void Game::drawBacklog(){
 int n=int(history.size());
 box(56,22,848,457,true);titleStrip(get("PSV_LOG"),480,62,317,pink,24);
 label(fmt("%02d / %02d",row+1,n),827,51,17,muted,2);
 int top=clamp(row-1,0,max(0,n-3));
 for(int i=top;i<min(top+3,n);i++){
  const string&key=history[i];bool active=i==row;
  float y=96.f+(i-top)*122;
  if(active){
   p.rect(105,y,750,114,rgb(163,32,89,82));p.rect(105,y,4,114,pink);
  }
  string name=get("SYS_MEMO_040_TITLE");
  if(key.find("SOULS_")==0)name=get(key.substr(0,key.size()-3)+"NAME");
  else if(key.find("PAST_")==0||key.find("SYS_")==0||key.find("EVE_220_000_")==0)name=get("PSV_LOG");
  label(name,129,y+5,16,active?blush:muted,0,396);
  if(sound.has(key))label(get("SYS_05BTN_SET_043"),826,y+5,16,active?mint:muted,2);
  p.paragraph(get(key),129,y+31,18,690,3,active?white:paper,0,1.31f);
 }
 guide(controlsText("PSV_LOG_GUIDE"));
}
void Game::drawInspectFrame(){
 float edge=opts.animation&&opts.effects?ease(inspectFrame):1.f;
 if(edge<=0)return;
 float scale=mix(choice::frameScale,1.f,edge);
 p.center("cutin",480,272,W*scale,540*scale,alpha(white,edge));
}
void Game::drawInspection(){
 // Keep the offer and the stage behind this fan. Reading a card does not
 // change the active hand cursor or the pending accept / change action.
 drawInspectFrame();
 if(d.count){
  int at=clamp(layer==Layer::Guide?inspectReturn:row,0,d.count-1);
  drawFan(at,false,true);
  if(!inspectBack)showCardInfo(at,false);
 }else{
  p.center("box",480,391,337,52);
  label(get("PSV_NO_HAND"),480,378,18,white);
 }
 button(get("SYS_05BTN_SET_052"),811,452,155,28,inspectBack,true,16);
 if(layer==Layer::Inspect)padMark(Back,772,452,23);
}
void Game::drawGuide(){
 static const char* extraTitles[]={"PSV_KEYS","PSV_EXPLORE","PSV_SAVING"};
 static const char* extraBody[]={"PSV_GUIDE_PAD","PSV_GUIDE_MOVE","PSV_GUIDE_RULES"};
 string heading=page<7?get(fmt("HELP_%03d_TITLE",page*10)):get(extraTitles[page-7]);
 string body=page<7?get(fmt("HELP_%03d_TEXT",page*10)):controlsText(extraBody[page-7]);
 box(79,57,802,419,true);
 titleStrip(heading,480,116,590,pink,26);
 if(page<7){
  string icon=page==0?"glass":page==1?"bottle2":page==2?"card1_1":page==3?"coin":page==4?"ruleicon":page==5?"ghost0_0":"stand";
  p.pic(icon,239,274,page==3||page==4?111.f:168.f);
  p.paragraph(body,351,196,21,415,8,paper,0,1.43f);
 }else p.paragraph(body,183,181,20,594,8,paper,0,1.43f);
 label("←",123,253,26,muted);label("→",836,253,26,muted);
 label(fmt("%02d / 10",page+1),480,414,18,muted);
 guide(controlsText("PSV_PAGES")+"       "+btn()+"  "+get(sub==99?"SYS_05BTN_END_020":"PSV_NEXT")+"       "+btn(false)+"  "+get("SYS_05BTN_SET_052"));
}
void Game::drawStatus(){
 box(59,36,842,451,true);
 p.center("frame",480,101,388,99.4f);
 label(get("PSV_STATUS"),480,65,24,white,1,255,true);
 bool fighting=screen==Screen::Battle;
 int next=profile.need(run.hard);
 label(numberText("SYS_05BTN_TURN_000",profile.level),135,134,25,white,0,200,true);
 label(next?fmt("EXP  %d / %d",profile.xp,next):"EXP  MAX",412,141,16,gold,2);
 p.img("barneg",136,180,276,9);
 if(profile.xp||!next)p.img("barpos",136,180,276*(next?sat(float(profile.xp)/next):1),9);
 const char* names[]={"SYS_05BTN_MNU_020","SYS_05BTN_MNU_021","SYS_05BTN_MNU_022","SYS_05BTN_MNU_023","HELP_030_TITLE"};
 int val[]={fighting?d.cap:run.maxDrunk(profile),run.candles,run.startCards(profile),run.maxHand(profile),profile.coins};
 for(int i=0;i<5;i++){
  p.text(get(names[i]),135,217+i*42,20,paper,0,220);
  p.text(fmt("%d",val[i]),411,216+i*42,21,i==4?gold:mint,2);
 }
 p.rect(458,142,1,285,rgb(123,97,108));
 if(fighting&&d.rules[0]){
  for(int i=0;i<2&&d.rules[i];i++){
   int id=d.rules[i];float y=136+i*151;
   p.text(get("SYS_05BTN_ING_060")+"  "+ruleText(id),507,y,21,blush,0,305,true);
   p.paragraph(ruleText(id,1),507,y+36,17,316,5);
  }
 }else{
  p.text(run.challenge?get("SYS_05BTN_TTL_005"):get(run.hard?"SYS_SELECT_DIFFICULTY_02_TITLE":"SYS_SELECT_DIFFICULTY_01_TITLE"),507,134,24,blush,0,312,true);
  p.text(numberText("SYS_05BTN_TURN_010",run.displayRound())+"    "+numberText("PSV_WINS",profile.totalWins),507,190,20,paper,0,317);
  p.text(numberText("PSV_CHANGES",1+run.ice+run.soul[Rejection]),507,234,19,paper,0,317);
  for(int i=0;i<3;i++){
   bool got=run.hasKey(i);
   p.pic("key"+fmt("%d",i),548+i*104,347,119,got?white:rgb(88,77,91,150));
  }
 }
 guide(btn(false)+"  "+get("SYS_05BTN_SET_052"));
}
int Game::bookRequirement(int card,int level)const{
 if(screen==Screen::Battle)return d.req(run,card,level);
 // Title and exploration show the next duel's threshold, without stale round effects.
 Duel next;
 next.cap=run.maxDrunk(profile);
 return next.req(run,card,level);
}
namespace {
constexpr int gridCols=7,gridRows=5,cellW=108,cellH=45;
constexpr int gridLeft=480-gridCols*cellW/2,gridTop=151;
static_assert(gridCols*gridRows==AchievementCount,"Achievement layout");
constexpr u32 champagne=rgb(255,218,145);
}
void Game::selectAchievement(const Input&in){
 int target=page;
 if(in.tap(gridLeft,gridTop,gridCols*cellW,gridRows*cellH)){
  target=(in.ty-gridTop)/cellH*gridCols+(in.tx-gridLeft)/cellW;
 }else{
  int step=in.horizontal()+gridCols*in.vertical();
  if(in.hit(Ok))step=1;
  if(step)target=cycle(page,step,AchievementCount);
 }
 if(page!=target){page=target;sound.se("FocusButton",70);}
}
void Game::drawAchievements(){
 int count=profile.trophyCount();
 const bool complete=count==AchievementCount;
 const int id=clamp(page+1,1,AchievementCount);
 const bool earned=profile.trophy(id);
 const auto gold=champagne;
 const auto dim=rgb(186,163,187);
 label(get(complete?"PSV_ACH_ALL":"PSV_ACHIEVEMENTS"),109,111,20,complete?gold:paper,0,192,true);
 p.rect(319,122,425,5,rgb(75,53,76));
 if(count)p.rect(319,122,425.f*count/AchievementCount,5,complete?gold:pink);
 label(fmt("%02d / %02d",count,AchievementCount),849,109,22,gold,2,96,true);
 for(int i=0;i<AchievementCount;++i){
  float x=gridLeft+cellW*(i%gridCols)+cellW*.5f,y=gridTop+cellH*(i/gridCols)+cellH*.5f;
  bool lit=profile.trophy(i+1),focus=id==i+1;
  if(focus)p.center("soft",x,y,149,74,alpha(pink,.45f));
  p.center(focus?"focus":"button",x,y,100,37,focus?white:lit?rgb(255,219,169):rgb(181,160,184,179));
  medal(lit,x-19,y,27,focus||lit?1.f:.8f);
  p.text(fmt("%02d",i+1),x+16,y-10.7f,19,focus?white:lit?gold:dim,1,51,true);
 }
 p.rect(134,384,692,1,rgb(133,94,119,150));
 if(earned){
  label(get(fmt("TROPHY_%02d_NAME",id)),480,391,21,gold,1,722,true);
  p.paragraph(get(fmt("TROPHY_%02d_TEXT",id)),480,421,17,742,3,paper,1,1.20f);
 }else{
  label(fmt("%02d",id)+"    "+get("PSV_LOCKED"),480,411,21,dim,1,722,true);
 }
 guide(controlsText("PSV_TABS")+"       "+keyName(Left)+" "+keyName(Right)+" "+keyName(Up)+" "+keyName(Down)+
       "  "+get("PSV_SELECT")+"       "+btn(false)+"  "+get("SYS_05BTN_SET_052"));
}
void Game::drawAward(){
 // Use the narrow top margin. Scoreboard, subtitle baseline, prompts
 // and auto-save indicator remain visible. Never advance on a menu.
 const int id=awards.active();
 float a=opts.animation?ease(min(awards.elapsed,AwardFeed::seconds-awards.elapsed)/.19f):1.f;
 if(a<=0||!id)return;
 auto cue=get("PSV_ACHIEVED"),name=get(fmt("TROPHY_%02d_NAME",id));
 float left=min(168.f,p.body.width(cue,15)),right=min(282.f,p.body.width(name,17));
 float width=left+right+74,x=W-9-width,y=-8*(1-a);
 p.rect(x,y,width,24,alpha(rgb(19,9,23,245),a));
 p.rect(x,y+23,width,1,alpha(champagne,.8f*a));
 medal(true,x+16,y+11.5f,22,a);
 p.text(cue,x+33,y+3,15,alpha(champagne,a),0,left);
 p.rect(x+left+43,y+5,1,13,alpha(champagne,.6f*a));
 p.text(name,x+left+54,y+2,17,alpha(white,a),0,right);
}
void Game::drawCollection(){
 if(gallery>=0&&tab==1&&page>=16&&noteSeen(page)){
  p.rect(0,0,W,H,black);
  if(p.art.prepare(tag(fmt("T_SPECIALART_%03d",(page-16)*10))))galleryShown=page;
  if(galleryShown>=16)p.pic(fmt("T_SPECIALART_%03d",(galleryShown-16)*10),480,272,540);
  if(lt<1.6f){
   p.img("shade",0,464,960,80,rgb(9,2,11,214));
   label(memoText(page,false),42,503,17,paper,0,320);
   label(controlsText("PSV_PAGES")+"       "+btn(false)+"  "+get("SYS_05BTN_SET_052"),916,503,17,paper,2,370);
  }
  return;
 }
 if(gallery>=0&&tab==4){
  auto list=unlockedArt(page);
  string img=list[clamp(gallery,0,int(list.size())-1)];
  p.rect(0,0,W,H,black);
  if(p.art.prepare(tag(img))){
   galleryShown=gallery;
   if(list.size()>1)p.art.prepare(tag(list[(gallery+1)%list.size()]));
  }
  if(galleryShown>=0&&galleryShown<int(list.size()))p.pic(list[galleryShown],480,272,540);
  if(lt<1.6f){
   p.img("shade",0,464,960,80,rgb(9,2,11,214));
   label(fmt("%02d / %02d    ",gallery+1,int(list.size()))+(gallery?get("PSV_ART"):get("PSV_END_ART")),42,503,17,paper,0,320);
   label(controlsText("PSV_PAGES")+"       "+btn(false)+"  "+get("SYS_05BTN_SET_052"),916,503,17,paper,2,370);
  }
  return;
 }
 if(tab==0){drawTrickGrid(page+1,false);return;}
 if(tab==1){drawNotes();return;}
 static const char* titles[]={"SYS_05BTN_MNU_010","SYS_BAR_TIPS","SYS_05BTN_MNU_024","PSV_ACHIEVEMENTS","PSV_ENDINGS"};
 box(43,22,874,468,true);
 for(int i=0;i<5;i++)button(get(titles[i]),162+i*160,73,153,41,tab==i,true,19);
 if(tab==3){drawAchievements();return;}
 int i=page+1;
 string name,body,img;bool seen=true;
 switch(tab){
 case 0:{
  int lv=i>10?1:run.maxLv(i);
  name=cardText(i,lv);body=cardText(i,lv,1);
  if(i<=10)body+="\n\n"+get(fmt("SYS_00TRK_00_%02d",lv))+"    "+numberText("SYS_05BTN_MNU_051",bookRequirement(i,lv));
  img=fmt("card%d_%d",i,lv);break;
 }
 case 1:
  seen=noteSeen(page);name=memoText(page,false);body=memoText(page,true);
  if(page>=16)img=fmt("T_SPECIALART_%03d",(page-16)*10);
  break;
 case 2:{
  int lv=run.soul[page];seen=lv>0;
  string k=run.soulKey(page,max(1,lv));name=get(k+"_NAME");body=get(k+"_TEXT");
  int ghost=soulDetail(page,max(1,lv)).sprite;
  img=flips::soulMenu[ghost].at(time,true);break;
 }
 case 4:seen=(profile.endings&(1<<page))!=0;name=endName(page);body=get(fmt("END_%03d_VOICE",page*10));img=fmt("T_ENDING_%03d",page*10);break;
 }
 if(!seen){name="？？？";body=tab==1&&page>=16?get("PSV_FIND_ART"):tab==1&&page!=13&&page!=15?get("PSV_FIND_RABBIT"):tab==2?get("PSV_UNSEEN"):get("PSV_LOCKED");img="";}
 if(!img.empty()&&tab==1){
  label(name,480,134,25,blush,1,602,true);
  if(p.art.prepare(tag(img)))p.pic(img,277,278,194);
  p.paragraph(body,659,182,17,350,10,paper,1,1.31f);
 }else if(!img.empty()&&tab==4){
  if(p.art.prepare(tag(img)))p.pic(img,480,247,234);
  label(name,480,373,23,paper,1,616,true);
  p.text(body,480,410,17,blush,1,665);
 }else{
  if(!img.empty())p.pic(img,250,276,tab==0?247:147);
  float x=img.empty()?480:583,w=img.empty()?611:406;
  label(name,x,163,26,blush,1,w,true);p.paragraph(body,x,221,19,w,8,paper,1,1.36f);
 }
 label("←",99,250,27);label("→",861,250,27);
 p.text(fmt("%02d / %02d",i,bookSize(tab)),480,450,17,muted,1);
 guide(controlsText("PSV_TABS")+"       "+controlsText("PSV_PAGES")+"       "+(seen&&(tab==4||(tab==1&&page>=16))?keyName(Square)+"  "+get("PSV_ART")+"       ":"")+btn(false)+"  "+get("SYS_05BTN_SET_052"));
}
}
