#pragma once
namespace pg {
static int verifyDevice(Game&g){
 using P=Game::SettingsPanel;
 Rig r{g};Repeat rep;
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
  g.overlay(Layer::Backlog);g.history={"EVE_000_000","EVE_000_010","EVE_000_020"};g.row=1;shot("lines");
  g.history.clear();g.layer=Layer::None;
  g.setScreen(Screen::Notice,0);g.t=1;shot("notice");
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
