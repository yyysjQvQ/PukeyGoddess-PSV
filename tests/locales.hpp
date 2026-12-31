#pragma once
#include "reward_text.hpp"
namespace pg {
static void auditRewardText(Game& g,Rig& r,int locale){
 int full[3]={},total[3]={},longest=0,longestSoul=0,example=DoubleDrink;
 float points[3]={19,19,19};string soul;
 auto inspect=[&](const string& text,RewardBody::Panel panel,int maxLines,int maxHeight){
  RewardBody body(g.p.body,text,panel);
  auto& b=body.lines;
  r.check(!text.empty()&&b.count>=1&&b.count<=maxLines&&!b.condensed&&
          b.rows[b.count-1].end==text.size(),"complete reward text");
  r.check(body.height()<=maxHeight,"reward panel height");
  ++total[panel];full[panel]+=b.size>=19;
  for(int n=0;n<b.count;n++){
   auto row=b.rows[n];
   float width=g.p.body.width(text.substr(row.start,row.end-row.start),b.size);
   float size=b.size*body.width/max(body.width,width);
   points[panel]=min(points[panel],size);
   r.check(size>=15.4f,"reward text legible after punctuation fit");
  }
  return b.count*10000+int(text.size());
 };
 for(int id=Check;id<=Hangover;id++){
  int score=0;
  for(int lv=1;lv<=4;lv++)score+=inspect(g.cardText(id,lv,1),RewardBody::Card,3,64);
  if(score>longest){longest=score;example=id;}
 }
 for(const auto& kv:g.words.data){
  const auto& key=kv.first;
  if(key.compare(0,6,"SOULS_")!=0||key.size()<11||key.compare(key.size()-5,5,"_TEXT")!=0)continue;
  int score=inspect(kv.second,RewardBody::Soul,5,118);
  inspect(kv.second,RewardBody::Owned,4,86);
  if(score>longestSoul){longestSoul=score;soul=key;}
 }
 r.check(total[0]==48&&total[1]==54&&total[2]==54,"complete reward catalogue");
 log("REWARD %02d default19=%d/%d/%d min=%.2f/%.2f/%.2f card=%d soul=%s",locale,
     full[0],full[1],full[2],points[0],points[1],points[2],example,soul.c_str());
#ifndef __vita__
 // Inspect the densest real translation at native screen size.
 const auto state=g.live;auto screen=g.screen;auto layer=g.layer;auto fresh=g.newTricks;
 g.screen=Screen::Soul;g.layer=Layer::None;
 for(int i=Pride;i<=Gluttony;i++)g.run.soul[i]=4;
 g.run.soul[Dareka]=3;g.newTricks|=1u<<example;
 for(int kind=0;kind<2;kind++){
  gpu::begin();gpu::rect(0,0,W,H,rgb(30,18,24));
  if(!kind)g.drawTrickInfo(example);
  else if(!soul.empty())g.searchDescription(g.get(soul.substr(0,soul.size()-4)+"NAME"),g.get(soul),true);
  gpu::finish();gpu::capture(fmt("build/screens/reward-%02d-%s.ppm",locale,kind?"soul":"all").c_str());gpu::present();
 }
 g.live=state;g.screen=screen;g.layer=layer;g.newTricks=fresh;
#endif
}
// App startup must be independent of Continue, news flags and the
// original alcohol warning. Test the actual screen installed by init.
static void checkPortNotice(Rig& r){
 Game& g=r.g;const auto first=g.screen;
 const auto writes=g.saved.writes;
 r.check(first==Screen::Disclaimer,"dedicated port disclaimer before the original warning");
 r.input(Ok,.03f);
 r.check(g.screen==first&&g.layer==Layer::None,"ignore startup key bounce on disclaimer");
 r.pass(.8f);r.render("port-notice");
 r.input(Ok,.02f);
 r.check(g.screen==Screen::Notice&&g.t<.05f,"confirm continues to the original warning");
 g.setScreen(first,0);r.pass(.8f);r.input(Start);
 r.check(g.screen==Screen::Notice&&g.layer==Layer::None,"Start skips the disclaimer without opening pause");
 g.setScreen(first,0);r.pass(.8f);
 Input tap;tap.tx=480;tap.ty=338;g.step(tap,.04f);
 r.check(g.screen==Screen::Notice,"touch continues to the original warning");
 g.setScreen(first,0);r.pass(2.5f);
 r.check(g.screen==first,"allow time to read the disclaimer");
 r.pass(1.6f);
 r.check(g.screen==Screen::Notice&&g.t<1.f&&g.saved.writes==writes,"auto advance leaves progress untouched");
 log("Port notice: confirm, Start, tap, idle and journal checked");
}
static int verifyDevice(Game&g){
 using P=Game::SettingsPanel;
 Rig r{g};Repeat rep;
 checkPortNotice(r);
 auto physical=[&](u32 key,int tx=-1,int ty=-1){
  Input i;i.held=key;i.tx=tx;i.ty=ty;g.mapInput(i,rep,.04f);g.step(i,.04f);
 };
 auto tap=[&](u32 key){physical(key);physical(0);};
 auto click=[&](int x,int y){physical(0,x,y);physical(0);};
 auto check=[&](bool v,const char* s){r.check(v,s);};
 check(g.padIndex(Ok)==1&&g.padIndex(Back)==0,"circle and cross");
 g.title();g.t=g.titleTime=2;g.menu=0;
 tap(Left);check(g.menu==6,"reach title side options");
 r.render("input-side-on");g.keyHints=false;r.render("input-side-off");g.keyHints=true;
 click(230,265);check(g.layer==Layer::None,"past the title button and key");
 for(int n=0;n<4;n++){
  click(n&1?192:83,265+38*n);
  check(g.layer==Layer::Link&&g.row==n,"touch the visible part of the title link");
  tap(Ok);check(g.layer==Layer::None,"close title link");
 }
 click(212,265);check(g.layer==Layer::Link&&g.row==0,"touch title key");
 tap(Ok);g.menu=3;
 tap(Back);check(g.layer==Layer::Settings&&g.row==0,"physical Circle opens settings");
 tap(Down);tap(Back);
 check(g.panel==P::Bindings&&g.cursor==0,"physical binding page");
 r.render("input-map");tap(Back);
 check(g.bindingTime>0,"wait for a new key");r.render("input-wait");
 physical(L|R);physical(0);check(g.bindingTime>0,"chord rejected");
 physical(R);physical(R);
 check(g.bindingTime==0&&g.padIndex(Ok)==9&&g.padIndex(R)==1&&g.btn()=="R","auto-swap and release gate");
 physical(0);tap(Down);tap(R);tap(Select);
 check(g.btn(false)=="SELECT","rebind back");
 r.render("input-changed");tap(Select);check(g.panel==P::Main,"leave with remapped Back");
 tap(R);tap(R);click(862,514);
 check(g.bindingTime==0&&g.panel==P::Bindings&&g.btn()=="R","cancel capture by touch");
 click(480,437);check(g.btn()=="○"&&g.btn(false)=="×","recover all controls by touch");
 tap(Ok);tap(Up);check(g.panel==P::Main&&g.row==0,"return with cross");
 tap(Back);check(g.panel==P::LanguageList,"language picker");r.render("language-picker");
 tap(Right);tap(Back);check(g.device.language==Language::Hant&&g.panel==P::Main,"choose by name");
 tap(Back);tap(Right);tap(Ok);check(g.device.language==Language::Hant&&g.panel==P::Main,"cancel leaves text intact");
 auto keys=g.words.keys;check(keys.size()==1442,"original line count");
 for(int i=0;i<int(Language::Count);i++){
  // Skipping the opening enters title() and restores the active journal.
  // Inject the same unsaved game state before every language switch.
  g.profile.coins=1290;g.run.round=6;
  Language l=Language(i);
  check(g.changeLanguage(l),"switch locale");
  check(g.words.keys==keys&&g.words.misses==0,"stable dialogue IDs");
  check(g.profile.coins==1290&&g.run.round==6,"switch keeps play state");
  for(auto&kv:g.words.data)for(const char*s=kv.second.c_str();*s;){
   u32 ch=utf(s);if(ch<32)continue;
   if(g.p.body.glyph.count(ch)==0||g.p.title.glyph.count(ch)==0){log("Uncovered %s U+%04x",kv.first.c_str(),ch);++r.failures;break;}
  }
  auditRewardText(g,r,i);
  float widest=0;
  for(const char* key:{"PSV_SAVE_FULL","PSV_SAVE_ACCESS","PSV_SAVE_STATE","PSV_SAVE_VERIFY","PSV_SAVE_ERROR"}){
   auto line=g.get(key);
   widest=max(widest,g.p.body.width(line,18));
   check(!line.empty()&&g.p.body.width(line,18)<=624,"save notice fits at 18 px clear of title controls");
  }
  auto question=g.get("PSV_SAVE_QUIT");
  auto prompt=g.p.body.layout(question,22,596,3);
  check(!question.empty()&&prompt.count>0&&prompt.rows[prompt.count-1].end==question.size(),"full failed-exit prompt");
  log("Journal text %s: 5 notices max=%.1f, exit rows=%d",languageCode(l),widest,prompt.count);
  if(l==Language::English){
   string sample="one two three words";
   auto layout=g.p.body.layout(sample,20,g.p.body.width("one two th",20)+.1f,4);
   check(layout.count>=2&&layout.rows[0].end==7&&layout.rows[1].start==8,"keep words together");
  }
  for(const auto&key:g.words.keys){
   const auto& text=g.words.get(key);
   const bool help=key.find("HELP_")==0;
   auto layout=g.p.body.layout(text,help?21.f:18.f,help?415.f:684.f,help?8:6);
   check(layout.count>0&&layout.rows[layout.count-1].end==text.size(),"full caption");
  }
  check(g.p.movies.find(tag(introMovie(l)))!=nullptr&&g.p.art.bank.find(tag(titleArt(l)))!=nullptr,"localized logo and movie");
  auto logo=g.p.art.images.find(tag(titleArt(l)));
  check(logo!=g.p.art.images.end()&&logo->second.t.handle,"localized title ready before first draw");
  g.title();g.profile.coins=1290;g.run.round=6;g.t=g.titleTime=2;
  g.overlay(Layer::Settings);g.row=0;
  auto shot=[&](const char*id){r.render(fmt("lang-%02d-%s",i,id).c_str());};
  shot("main");g.row=1;
  tap(Down);check(g.row==3&&g.device.directScene(),"skip read-only output information");
  shot("direct");tap(Up);check(g.row==1&&g.device.language==l,"fixed output does not affect language");
  g.row=8;r.render();g.row=16;r.render();
  g.panel=P::Bindings;g.cursor=0;shot("pad");g.panel=P::Main;
  g.overlay(Layer::Guide);
  for(int j=0;j<10;j++){g.page=j;if(j==7)shot("guide");else r.render();}
  g.layer=Layer::None;g.overlay(Layer::Status);r.render();
  g.confirm(Prompt::Reset);r.render();
  g.layer=Layer::None;g.menu=3;shot("title");
  tap(Select);
  check(g.layer==Layer::Book&&g.tab==3,"localized achievement entry");
  const auto original=g.live;
  for(int n:{1,4,5,7,9,13,16,17,23,27,28,30,31,34,35})g.profile.award(n);
  g.page=15;shot("awards");g.page=2;r.render();
  for(int n=1;n<=AchievementCount;n++){
   check(!g.get(fmt("TROPHY_%02d_NAME",n)).empty()&&!g.get(fmt("TROPHY_%02d_TEXT",n)).empty(),"achievement localization");
  }
  g.live=original;tap(Ok); // physical Cross cancels in the default map
  check(g.layer==Layer::None,"exit collection");
  g.overlay(Layer::Backlog);g.history={"EVE_000_000","EVE_000_010","EVE_000_020"};g.row=1;shot("lines");
  g.history.clear();g.layer=Layer::None;
  g.setScreen(Screen::Disclaimer,0);g.t=1;shot("disclaimer");
  check(g.noticeFont.missing==0,"all disclaimer glyphs are available");
  if(i==0||i==1||i==2||i==4||i==14)check(g.noticeFont.atlas.handle!=0,"native notice type subset loaded");
  tap(g.device.pad.physical(Ok));
  check(g.screen==Screen::Notice&&!g.noticeFont.atlas.handle,"mapped confirm and release at the original notice");
  g.t=1;shot("notice");
  tap(Back);check(g.screen==Screen::Logo&&g.opLength>39,"localized opening length");
  g.t=36.42f;
  if(i==0||i==2||i==3)shot("opening");else r.render();
  check(g.p.overlay.clip==tag(introMovie(l))&&g.p.overlay.index==874,"render actual localized opening");
  tap(Ok);check(g.screen==Screen::Title,"skip localized intro");
  check(!g.p.body.missing&&!g.p.title.missing&&!g.words.misses,"complete glyph and text coverage");
  log("Locale %s: %d IDs, font %dx%d / %dx%d, missing %d",languageCode(l),int(keys.size()),
      g.p.body.atlas.w,g.p.body.atlas.h,g.p.title.atlas.w,g.p.title.atlas.h,g.words.misses);
 }
 check(g.changeLanguage(Language::Hans),"restore Hans");
 g.title();g.overlay(Layer::Settings);g.row=1;
 int priorCap=g.opts.fpsLimit;
 click(194,209);click(698,209);
 check(g.device.directScene()&&g.row==1&&g.opts.fpsLimit==priorCap,"output label ignores both touch halves");
 tap(Down);tap(Right);check(g.row==3&&g.opts.fpsLimit!=priorCap,"frame cap remains selectable");
 tap(Left);check(g.opts.fpsLimit==priorCap,"restore cap");
 g.row=18;tap(Back);
 check(g.device.directScene()&&g.btn()=="○"&&g.device.language==Language::Hans,"defaults keep direct output");
 tap(Ok);check(g.layer==Layer::None,"exit by Cross");
 // No writes just for reaching the title. Disabled test I/O still
 // signals each save request through Game::saveInd.
 check(!g.disk.enabled,"isolated settings fixture");
 g.saved.writes=38;g.saveInd=0;g.setScreen(Screen::Logo);g.title();
 check(g.saveInd==0,"opening preserves both journal slots");
 g.opts.fpsLimit=30;g.saveInd=0;g.setScreen(Screen::Logo);g.title();
 check(g.saveInd>0,"explicit boot cap still persists");
 g.opts.fpsLimit=60;g.saveInd=0;g.setScreen(Screen::Explore);g.title();
 check(g.saveInd>0&&g.saved.current.checkpoint==InBar,"leaving exploration still checkpoints");
 log("Device integration %d frames, %d errors",r.count,r.failures);
 return r.failures?24:0;
}
}
