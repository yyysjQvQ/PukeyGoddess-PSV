// The recording shows a returning player. Set up that player's balance
// once. From WB_Boot through the recorded 9 / 20 start, only input changes.
inline void Rig::launch(){
 if(!g.p.world.data)check(g.p.world.load(),"launch scene");
 g.saved=Save{};g.live=Record{};g.profile.seenHelp=15;g.profile.hasIntro=1;
 g.profile.coins=216;g.profile.level=7;g.profile.xp=16;g.run.candles=2;
 g.opts.speed=2;g.opts.effects=2;g.opts.animation=1;g.introBattle=0;
 g.saved.writes=3;g.checkpoint(InBar,false);g.sound.hush();g.sound.music("");
 g.setScreen(Screen::Notice,0);g.t=.89f;
 g.saveInd=g.menuVoiceTime=0;
 for(int n=41;n<=536;n++){
  u32 key=0;
  switch(n){
   case 78:case 103:case 158:case 189:case 279:case 513:key=Ok;break;
   case 119:case 164:case 466:key=Up;break;
   case 237:key=Down;break;
  }
  input(key,1.f/30);
  if(n==48)check(g.screen==Screen::Notice,"notice with dancing mascot");
  if(n==87)check(g.screen==Screen::Logo&&g.sound.song==tag("T_PRERENDER_OP_SC"),"boot movie");
  if(n==117)check(g.screen==Screen::Title&&g.menu==1,"continue is available");
  if(n==174)check(g.layer==Layer::Confirm&&g.option==0,"overwrite prompt");
  if(n==200||n==264)check(g.screen==Screen::Difficulty&&g.sel==(n==264)&&g.saved.slot(false).profile.level==7,"non-destructive difficulty preview");
  if(n==318)check(g.screen==Screen::Opening&&g.profile.level==6&&g.profile.xp==30,"opening with converted difficulty");
  if(n==470)check(g.screen==Screen::Opening&&g.layer==Layer::Confirm&&g.prompt==Prompt::Skip&&g.option==0,"returning player can skip prologue");
  // In the 1.0.2 recording the click at 513 cuts to black until
  // 528, exposes the eyes at 536 and reaches full light at 560.
  if(n==528)check(g.transition>=1.04f,"hold the table under the initial fade");
  if(n==536){
   log("First table fade %.3f left at %.3f",g.transition,g.pt);
   check(g.transition>.77f&&g.transition<.85f,"fading first board matches the skip timing");
  }
  if(n==536)check(g.screen==Screen::Battle&&g.phase==Phase::Start&&g.d.cap==20&&g.d.fcap==9&&g.d.count==1&&g.profile.coins==216,"launch to recorded hard first duel");
  switch(n){
   case 46:case 50:case 54:case 88:case 113:case 118:case 124:case 134:case 146:
   case 174:case 200:case 264:case 284:case 293:case 305:case 315:case 335:
   case 375:case 470:case 536:render(fmt("ref-launch-%03d",n).c_str());break;
  }
 }
 log("Launch: notice, intro movie, title, overwrite, both difficulties, 252 XP, door, skip and first board");
}
