#include "game.hpp"
namespace pg {
namespace {
constexpr u32 bindings[]={Ok,Back,Square,Tri,L,R,Start,Select,Up,Down,Left,Right};
constexpr const char* actionText[]={
 "SYS_05BTN_SET_051","SYS_05BTN_SET_052","PSV_SWAP","PSV_INFO","PSV_PREV","PSV_NEXT",
 "SYS_05BTN_MNU_000","PSV_SHORTCUT","PSV_UP","PSV_DOWN","PSV_LEFT","PSV_RIGHT"};
constexpr const char* settingText[]={
 "SYS_05BTN_SET_012","PSV_KEYS","SYS_05BTN_SET_030","SYS_05BTN_SET_033",
 "PSV_FPS","PSV_HINTS","PSV_EFFECTS","PSV_MOTION",
 "SYS_05BTN_SET_040","SYS_05BTN_SET_041","SYS_05BTN_SET_043","SYS_05BTN_SET_042",
 "SYS_05BTN_SET_034","PSV_AUTO","SYS_05BTN_SET_035","SYS_05BTN_SET_036",
 "SYS_05BTN_SET_ADD_010","SYS_05BTN_SET_ADD_020","PSV_DEFAULTS","SYS_05BTN_TTL_070"};
constexpr const char* speeds[]={"SYS_05BTN_SET_084","SYS_05BTN_SET_085","SYS_05BTN_SET_086","SYS_05BTN_SET_087"};
void replaceToken(string& s,const char* token,const string& value){
 size_t off=0,n=strlen(token);
 while((off=s.find(token,off))!=string::npos){s.replace(off,n,value);off+=value.size();}
}
}
string Game::numberText(const char* key,int number){
 string text=get(key);replaceToken(text,"{0}",fmt("%d",number));return text;
}
string Game::controlsText(const char* key){
 string v=get(key);
 constexpr const char* tokens[]={"{ok}","{back}","{sq}","{tri}","{l}","{r}","{start}","{select}","{up}","{down}","{left}","{right}"};
 for(int i=0;i<12;i++)if(v.find(tokens[i])!=string::npos)replaceToken(v,tokens[i],keyName(bindings[i]));
 return v;
}
bool Game::changeLanguage(Language next){
 if(next==device.language)return true;
 Texts replacement;
 if(!replacement.load(next)||replacement.keys!=words.keys||!p.setLanguage(next)){
  log("Could not load locale %s",languageCode(next));
  notify(get("PSV_LOCALE_ERROR"),3,blush);return false;
 }
 replacement.misses=words.misses;
 words=std::move(replacement);device.language=next;deviceDirty=true;
 if(!saying.empty()&&!sayingKey.empty()){saying=get(sayingKey);timeText();}
 tipTime=0;menuVoiceTime=0;
 if(screen==Screen::Explore){refreshPoints();locate();}
 return true;
}
void Game::padReset(){
 device.pad=PadMap{};opts.swap=1;deviceDirty=true;waitForRelease=true;
}
void Game::saveDevice(){
 if(deviceDirty){
  if(disk.saveDevice(device))deviceDirty=false;
  else{log("Device preferences write failed");notify(get("PSV_PREF_ERROR"),3,blush);}
 }
}
void Game::settingsPage(const Input&in){
 bool leave=in.tap(764,484,196,60);
 if(bindingTime>0){
  bindingTime=max(0.f,bindingTime-dt);
  if(in.tx>=0||bindingTime<=0){bindingTime=0;waitForRelease=true;sound.se("CancelSelected");return;}
  if(in.raw&&!PadMap::single(in.raw)){waitForRelease=true;return;}
  if(in.raw&&cursor>=0&&cursor<12&&device.pad.assign(bindings[cursor],in.raw)){
   opts.swap=device.pad.physical(Ok)==Back;
   deviceDirty=true;bindingTime=0;waitForRelease=true;sound.se("ClickButton");
  }
  return;
 }
 if(leave||in.hit(Back|Start)){
  panel=SettingsPanel::Main;sound.se("CancelSelected");return;
 }
 int old=cursor;
 bool choose=in.hit(Ok);
 if(panel==SettingsPanel::LanguageList){
  int x=cursor%3,y=cursor/3;
  x=cycle(x,in.horizontal(),3);y=cycle(y,in.vertical(),5);cursor=y*3+x;
  for(int i=0;i<15;i++)if(in.tap(102+254*(i%3),115+67*(i/3),248,56)){cursor=i;choose=true;}
  if(choose){
   if(changeLanguage(Language(cursor))){saveDevice();panel=SettingsPanel::Main;sound.se("ClickButton");}
   return;
  }
 }else{
  int delta=in.vertical();
  if(cursor==12&&delta)cursor=delta>0?0:5;
  else if(cursor<12){
   int k=cursor%6+delta;cursor=(k<0||k>=6)?12:(cursor/6*6+k);
   if(in.horizontal()&&cursor<12)cursor=(cursor+6)%12;
  }
  for(int i=0;i<12;i++)if(in.tap(114+374*(i/6),96+49*(i%6),361,45)){cursor=i;choose=true;}
  if(in.tap(310,412,340,50)){cursor=12;choose=true;}
  if(choose){
   if(cursor==12)padReset();
   else{bindingTime=9.f;waitForRelease=true;}
   sound.se("ClickButton");return;
  }
 }
 if(old!=cursor)sound.se("FocusButton",70);
}
void Game::updateSettings(const Input&in){
 if(panel!=SettingsPanel::Main){settingsPage(in);return;}
 const int n=screen==Screen::Title?20:19;
 if(in.hit(Back|Start)||in.tap(764,484,196,60)){
  if(keyHints!=priorHints){
   if(disk.saveHints(keyHints))priorHints=keyHints;
   else notify(get("PSV_PREF_ERROR"),2,blush);
  }
  saveDevice();sound.stopReplay();menuVoiceTime=0;sounds();save();
  layer=previous==Layer::Pause?Layer::Pause:Layer::None;row=4;return;
 }
 int old=row;
 const int step=in.vertical();
 row=cycle(row,step,n);
 // Show the fixed output in its usual location, without a selectable
 // row, prompts or slider noises. Keep every other touch region intact.
 if(row==2){row=step<0?1:3;if(!step)return;}
 if(in.hit(L|R))row=cycle(row/8,int(in.hit(R))-int(in.hit(L)),(n+7)/8)*8;
 int delta=in.horizontal();
 bool choose=in.hit(Ok);
 if(choose)delta=1;
 if(in.tap(155,99,650,360)){
  int i=(in.ty-99)/45+row/8*8;
  if(i==2)return;
  if(i<n){row=i;delta=in.tx<528?-1:1;choose=true;}
 }
 if(in.tap(82,209,71,120))row=cycle(row/8,-1,(n+7)/8)*8;
 if(in.tap(807,209,71,120))row=cycle(row/8,1,(n+7)/8)*8;
 if(old!=row)sound.se("FocusButton",70);
 if(!delta)return;
 switch(row){
  case 0:case 1:
   panel=row?SettingsPanel::Bindings:SettingsPanel::LanguageList;
   cursor=row?0:int(device.language);menuVoiceTime=0;sound.stopReplay();break;
  case 3:opts.fpsLimit=opts.fpsLimit==60?30:60;break;
  case 4:opts.showFps^=1;break;
  case 5:keyHints=!keyHints;break;
  case 6:opts.effects=cycle(opts.effects,delta,3);break;
  case 7:opts.animation^=1;break;
  case 8:opts.master=clamp(opts.master+delta*5,0,100);break;
  case 9:opts.music=clamp(opts.music+delta*5,0,100);break;
  case 10:opts.speech=clamp(opts.speech+delta*5,0,100);break;
  case 11:opts.fx=clamp(opts.fx+delta*5,0,100);break;
  case 12:opts.speed=cycle(opts.speed,delta,4);break;
  case 13:opts.autoText^=1;break;
  case 14:opts.sensitivity=clamp(opts.sensitivity+delta,1,10);break;
  case 15:opts.invert^=1;break;
  case 16:opts.fov=clamp(opts.fov+delta*2,62,92);break;
  case 17:opts.pace=clamp(opts.pace+delta,1,10);break;
  case 18:if(choose){opts=Options{};keyHints=true;device.usePanel();padReset();}break;
  case 19:
   if(choose){
    if(disk.status==JournalStatus::Protected){journalNotice();sound.se("Error");}
    else confirm(Prompt::Reset);
   }
   break;
 }
 sounds();sound.se("MoveSlider",65);
}
void Game::drawSettingsPage(){
 bool picking=panel==SettingsPanel::LanguageList;
 box(67,21,826,471,true);
 titleStrip(get(picking?"SYS_05BTN_SET_012":"PSV_KEYS"),480,58,420,pink,23);
 if(picking){
  for(int i=0;i<15;i++){
   bool selected=cursor==i,active=int(device.language)==i;
   int x=226+(i%3)*254,y=143+(i/3)*67;
   p.center(selected?"optionHover":"optionRow",x,y,248,53);
   if(selected)padMark(Ok,x-104,y,21);
   p.text(languageName(Language(i)),x,y-12,21,active?mint:paper,1,198);
   if(active)p.rect(x-53,y+16,106,2,mint);
  }
 }else{
  for(int i=0;i<12;i++){
   int x=294+i/6*374,y=118+i%6*49;
   bool selected=i==cursor;
   p.center(selected?"optionHover":"optionRow",x,y,361,45);
   p.text(get(actionText[i]),x-146,y-12,20,selected?white:paper,0,252);
   padMark(bindings[i],x+132,y,28);
  }
  p.center(cursor==12?"optionHover":"optionRow",480,437,338,46);
  p.text(get("PSV_DEFAULTS"),480,425,20,cursor==12?mint:paper,1,304);
  if(bindingTime>0){
   p.rect(0,0,W,H,rgb(9,4,13,166));box(191,185,578,165);
   titleStrip(get(actionText[cursor]),480,204,372,pink,20);
   label(get("PSV_PRESS"),480,255,22,white,1,500);
   label(get("PSV_SWAP_HINT"),480,289,16,muted,1,492);
   p.rect(248,322,464*bindingTime/9.f,3,mint);
   guide(get("PSV_CANCEL_TOUCH"));return;
  }
 }
 guide(controlsText("PSV_PICK_GUIDE"));
}
void Game::drawSettings(){
 if(panel!=SettingsPanel::Main){drawSettingsPage();return;}
 box(67,21,826,471,true);titleStrip(get("SYS_05BTN_SET_000"),480,64,318,pink,24);
 int n=screen==Screen::Title?20:19;
 int values[]={opts.master,opts.music,opts.speech,opts.fx,opts.speed,opts.autoText,opts.sensitivity,opts.invert,opts.fov,opts.pace};
 int first=row/8*8;
 auto onOff=[&](int enabled){return get(enabled?"SYS_05BTN_SET_037":"SYS_05BTN_SET_038");};
 for(int i=first;i<min(n,first+8);i++){
  float y=121+(i-first)*45;
  bool active=i==row&&i!=2;
  p.center(active?"optionHover":"optionRow",480,y,687,43);
  u32 c=active?white:paper;
  bool slider=(i>=8&&i<12)||i==14||i==17;
  p.text(get(settingText[i]),190,y-12,21,c,0,slider?226:336);
  if(active)padMark(Ok,162,y,24);
  string val;
  if(slider){
   int v=values[i-8],m=i<12?100:10;
   p.rect(429,y-3,220,6,alpha(c,.25f));p.rect(429,y-3,220.f*v/m,6,active?pink:mint);
   p.rect(426+220.f*v/m,y-8,6,16,c);val=fmt("%d",v);
  }else if(i==0)val=languageName(device.language);
  else if(i==1){padMark(Ok,735,y,27);padMark(Back,774,y,27);}
  else if(i==2)val=get("PSV_FAST")+" 960×544";
  else if(i==3)val=fmt("%d FPS",opts.fpsLimit);
  else if(i==4)val=onOff(opts.showFps);
  else if(i==5)val=onOff(keyHints);
  else if(i==6)val=opts.effects==2?get("PSV_FILTER"):opts.effects?get("PSV_ORIGINAL"):onOff(0);
  else if(i==7)val=get(opts.animation?"PSV_FULL":"PSV_SHORT");
  else if(i==12)val=get(speeds[opts.speed]);
  else if(i==13)val=onOff(opts.autoText);
  else if(i==15)val=onOff(opts.invert);
  else if(i==16)val=fmt("%d°",opts.fov);
  else val=btn()+"  "+get("SYS_05BTN_SET_051");
  if(i==1&&!keyHints)val=btn()+"    "+btn(false);
  p.text(val,768,y-12,21,c,2,225);
 }
 label(fmt("%d / %d",1+row/8,(n+7)/8),760,53,18,muted);
 label(keyName(L),117,244,23,white,1,58);label(keyName(R),843,244,23,white,1,58);
 guide(controlsText("PSV_SETTINGS_GUIDE"));
}
}
