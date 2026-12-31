#include "game.hpp"
#include "search_props.inc"
#include "item_layout.inc"
#include "panel_layout.inc"
#include "comic_layout.inc"
#include "flipbooks.inc"
namespace pg {
#include "poses.inc"
#include "talks.inc"
int barGreetingFace(const string&key){return authoredFace(key,3);}
static string ev(int group,int n){return fmt("EVE_%03d_%03d",group,n);}
static string endEv(int group,int n){return fmt("EVE_END%02d_%03d",group,n);}
static string art(int group,int n){return fmt("T_EVENT_%03d_%03d",group,n);}
static bool startsWith(const string&s,const char*v){return s.compare(0,strlen(v),v)==0;}
void Game::play(Story sequence){
 soloFragment=sequence==Story::Fragment&&(run.wins<3||run.promise);
 story=sequence;setScreen(Screen::Script);lines.clear();current=0;response=0;backdrop.clear();storyTime=viewTime=0;
 string view;int face=1;
 auto say=[&](string key,int pose=0,string effect="",string music=""){
  if(pose)face=pose;
  if(view.empty()&&!key.empty())face=authoredFace(key,face);
  lines.push_back({key,view,effect,music,face,0,{}});
 };
 auto panel=[&](string image,float duration=0,string effect="ArtNext",string music=""){
  view=image;lines.push_back({"",view,effect,music,face,duration,{}});
 };
 auto choose=[&](std::initializer_list<string> keys){
  lines.push_back({"",view,"","",face,0,vector<string>(keys)});
 };
 auto seq=[&](int a,int from,int to){for(int i=from;i<=to;i+=10)say(ev(a,i),1+decor.pick(10));};
 auto en=[&](int a,int from,int to){for(int i=from;i<=to;i+=10)say(endEv(a,i),1+decor.pick(10));};
 auto movie=[&](string key,string se="",string music=""){panel(key,max(.25f,length(key)),se,music);};
 auto comicVomit=[&](){
  panel(art(20,1),.6f,"PlayerVomit");panel(art(20,2),.4f,"");view=art(20,3);
 };
 auto keyRitual=[&](int n){
  if(opts.animation){
   movie(n?"T_PRERENDER_PUNISHMENT":"T_PRERENDER_CRIME");
   panel("key-settle",1.25f,"");
   view="soul-hold";say(run.soulKey(n?Gold:Silver,1)+"_020");
   panel("soul-drink",1.72f,"");
   panel("key-black",.90f,"");
   panel("T_PLAYER_BLOODVOMIT_A",2.10f,"");
   panel(fmt("key-hand%d",n),0,"KeyReveal");
   panel("key-clear",.60f,"");
  }
  panel(fmt("item%d",n),0,opts.animation?"me006":"KeyReveal");
 };
 using S=Story;
 switch(sequence){
 case S::Intro:
  view=art(0,20);say(ev(0,0),1,"ArtNext","bgm070");say(ev(0,10));
  panel(art(0,40),1.8f,"CloseBarDoor");panel(art(0,50),0,"JustLocked");
  panel("entry-light",entry::lead,"");view="wave";say(ev(0,20));break;
 case S::Meet:
  view="T_FAM_BOW_A";say(ev(0,30),2,"SitDown","bgm070");view="";say(ev(0,40),3);
  view="first";choose({"SYS_05BTN_DRK_SOUL_000"});
  view="T_FAM_CHEERS_A_TYPEA";say(ev(0,50),1,"CheersReaction");
  panel("T_FAM_DRINK_A_TYPEA_01",opts.animation?length("T_FAM_DRINK_A_TYPEA_01"):.55f,opts.animation?"":"Drinking");
  panel(art(0,80),0,"PutGlass");view="T_EVENT_010_090";
  say(ev(0,60),1,"ArtNext");seq(0,70,80);
  say(ev(0,90),1,"","bgm150_2");say(ev(0,100));
  view=art(0,100);say(ev(0,110),1,"ArtNext");
  choose({"EVE_000_CHOISE_010","EVE_000_CHOISE_000"});break;
 case S::Accept:case S::Refuse:
  view=art(0,120);say(ev(0,sequence==S::Accept?120:130),1,"ArtNext");seq(0,140,150);break;
 case S::FirstWin:
  // enterSettlement has already played me002 over this same pose.
  transition=0;
  view="pair:event0";say(ev(10,0),1,"","bgm130");
  view="pair:event1";say(ev(10,10));
  view="pair:event2";say(ev(10,20));
  if(opts.animation)panel("first-rise",2.f+itemLayout::firstWait,"");
  view="";seq(10,30,50);say(ev(10,60),4);
  if(opts.animation)panel("first-exit",1.f+itemLayout::firstLinger,"");
  break;
 case S::Win:
  // CS_Battle_Win returns to the speaking pose after the scored reaction.
  view="";
  if(visit.rest)say(ev(80,0),4,"","bgm130");
  else say(words.randomLine("BAR_F_START000_PHASE000_",decor),4,"","bgm130");
  break;
 case S::Loss:{
  // CS_Battle_Lose and CS_Search_DoorToBar are two halves of one
  // conversation. Persist the selected branch across a save in the bathroom.
  int group=21+clamp(lifeBefore-1,0,2);
  visit.lossVoice=group;
  say(ev(group,0),4,"Playerlimit");say(ev(group,10),3,"","bgm150_2");
  if(group==23)say(ev(group,20),3);
  if(opts.animation)panel("life",10.f,"Blackout");
  break;
 }
 case S::AcquireSoul:
  movie("T_PLAYER_PRAY_SOUL_A","Soul_Confess");
  view="soul-hold";say((topic.empty()?run.soulKey(Dareka,1):topic)+"_020");
  panel("soul-drink",1.72f,"");
  panel(soulDetail(soulId<0?Dareka:soulId,acquiredRank).count?"soul-rank":"soul-result",0,"Soul_Gain");break;
 case S::SilverSoul:
  keyRitual(0);view="";say(ev(30,0),4,"RewardKey");say(ev(30,10),9);
  view="";seq(30,20,40);choose({ev(30,45),ev(30,55)});break;
 case S::GoldSoul:
  keyRitual(1);view="";say(ev(50,0),4,"RewardKey");say(ev(50,10),9);
  choose({ev(50,13),ev(50,15)});break;
 case S::KeyYes:case S::KeyNo:
  say(ev(30,sequence==S::KeyYes?50:60),6);say(ev(40,0),1);seq(40,10,30);break;
 case S::GoldYes:case S::GoldNo:
  seq(50,20,30);say(ev(60,0),6);choose({ev(60,5),ev(60,25)});break;
 case S::Confront:
  if(heading==0){
   seq(60,10,20);
   if(opts.animation)panel("T_FAM_DRINK_A_KEY",3.8f,"Drinking");
   view="";say(ev(60,50),4);
  }
  else seq(60,30,40);
  seq(70,0,10);break;
 case S::Break:say(ev(80,0),21);break;
 case S::AtDoor:
  view="room-exit";say("BAR_F_NEXTBATTLE_PHASE000_110");
  choose({"BAR_F_NEXTBATTLE_PHASE000_115","BAR_F_NEXTBATTLE_PHASE000_125","BAR_F_NEXTBATTLE_PHASE000_135"});break;
 case S::RestReady:case S::RestLater:
  view="room-exit";say(sequence==S::RestReady?"BAR_F_NEXTBATTLE_PHASE000_120":"BAR_F_NEXTBATTLE_PHASE000_130");break;
 case S::Room:
  if(opts.animation){panel("black",.8f,"OpenFamDoor","bgm110");panel("black",.5f,"CloseFamDoor");}
  view=art(40,10);say(ev(90,0),1,"","bgm110");say(ev(90,10));
  view=art(40,20);say(ev(90,20),1,"EVE_090_020_SE_1");
  panel(art(40,30),0,"EVE_090_020_SE_2");
  panel(art(40,40),opts.animation?(run.visits>=2?2.f:3.5f):.5f,"");
  panel("black",opts.animation?1.5f:.25f,"EVE_090_030_SE_BLACK");
  if(run.visits>=2)break;
  panel("black",opts.animation?1.5f:.2f,"Kiss");
  if(!(profile.memos&(1<<15))){
   view="lust-soul";say(ev(90,35));
   panel("lust-tip",0,"YourMemoOpen");
  }
  break;
 case S::LeaveRoom:
  view="room-exit";choose({ev(90,33),ev(90,36)});break;
 case S::UnlockLust:
  view="";say(ev(90,40),1,"CloseFamDoor","bgm090");say(ev(90,50),3);say(ev(90,60),3);break;
 case S::Secret:
  view="T_SPECIALART_000";
  for(int i=0;i<7;i++)say(fmt("PAST_020_%03d",i*10));
  break;
 case S::Fragment:case S::ReturnKeys:
  if(!soloFragment&&d.over){
   panel("T_FAM_PUKE_A_04",opts.animation?4.95f:.54f,"me002");
  }else{
   if(soloFragment)panel("pair:event0",opts.animation?itemLayout::intro:.1f,"");
   else{view="pair:event0";say(ev(110,0));}
   view="pair:event1";say(ev(110,10));
   panel("fragment-hold",opts.animation?itemLayout::hold:.1f,"");
  }
  if(!soloFragment){
   which=0;view="pair";choose({"SYS_00KEY_02_00","SYS_00KEY_01_00"});
   lines.back().effect="KeyReveal";
   panel("pair-hold",opts.animation?itemLayout::between:.1f,"");
  }
  if(sequence==S::Fragment){
   if(!soloFragment)panel("pair-hold",opts.animation?itemLayout::between:.1f,"");
   panel("fragment-pick",0,"KeyReveal");
   panel("item2",0,"RewardKey");
   panel("fragment-away",opts.animation?itemLayout::after:.1f,"SelectGlass");
  }
  if(!soloFragment){
   view="";say(ev(110,20),7);say(ev(110,30),8);say(ev(110,40),9);
   if(visit.rest)say(ev(80,0),4);
  }
  break;
 case S::Escape:
  say(ev(120,0),6,"","bgm180");seq(120,10,20);
  choose({"EVE_120_CHOICE_CONTINUE","EVE_120_CHOICE_DOOR","EVE_120_CHOICE_CLOSE"});break;
 case S::ContinueBattle:say(ev(120,30),3);break;
 case S::OpeningDoor:
  say(ev(120,40),6);
  panel(art(10,50),.50f,"","bgm160");panel(art(10,50),1.20f,"UnlockBarDoor");
  panel(art(30,0),1.f,"OpenBarDoor_Entrance");
  panel(art(30,5),1.f,"");say(endEv(2,0));break;
 case S::Seal:
  say(ev(120,50),4);say(ev(120,60),8,"","bgm200");
  seq(200,0,60);
  movie("T_PRERENDER_PUKEY","T_PRERENDER_PUKEY");
  view="T_PRERENDER_PAINFUL";say(ev(200,80),1,"T_PRERENDER_PAINFUL");seq(200,90,100);
  view="pain";say(ev(200,110));break;
 case S::Memory:
  view="T_PRERENDER_PAINFUL";
  for(int i=0;i<3;i++)say(fmt("EVE_220_000_%02d",i),1,"",i==0?"bgm190":"");
  choose({"EVE_220_CHOICE_CONTINUE","EVE_220_CHOICE_END08"});break;
 case S::Resolve:seq(220,0,20);choose({ev(220,25),ev(220,35)});break;
 case S::Reckon:say(ev(220,heading==0?30:40),7);seq(220,50,80);break;
 case S::Finale:
  if(opts.animation)panel("T_FAM_PUKE_A_06",length("T_FAM_PUKE_A_06"),"LEVEL4_OVERKILL_PUKE_SE");
  view="T_FAM_STANDBY_A_TYPEC_04";say(ev(230,0),4,"","bgm190");
  view="";seq(230,30,50);seq(240,0,70);
  view="last";choose({"EVE_240_CHOICE_CLOSE","EVE_240_CHOICE_CONTINUE"});break;
 case S::FinalClose:case S::FinalStay:
  say(ev(240,80),5);choose({"EVE_240_CHOICE_YES","EVE_240_CHOICE_NO"});break;
 case S::Picture1:case S::Picture2:case S::Picture3:{
  int id=int(sequence)-int(S::Picture1);
  view=fmt("T_SPECIALART_%03d",id*10);
  for(int i=0;i<(id==0?9:id==1?10:7);++i)say(fmt("PAST_%03d_%03d",id*10,i*10),1,"",i==0?"bgm160":"");
  if(paintingHint())say(fmt("SYS_DIALOGUE_FEMMEART_%02d_TEXT",id+1),1,"Book_Open",id==0?"bgm110":"");
  break;
 }
 case S::DrinkTogether:{
  // CBS_Command_Weight branches are pairs, not individual random lines.
  // Keep the original groups and their three discovery requirements.
  const int group=lateBarTalk()?3:run.challenge?4:clamp(run.tier-1,0,3);
  const int first=talkRanges[group],end=talkRanges[group+1];
  auto eligible=[&](int i){
   switch(talkPairs[i].requirement){
    case 1:return (profile.memos&(1<<1))!=0;
    case 2:return (run.keys&1)!=0;
    case 3:return profile.unlockedLust||(profile.memos&(1<<15));
    default:return true;
   }
  };
  int pool[27],count=0;
  for(int pass=0;pass<2&&!count;pass++)for(int i=first;i<end;i++)
   if(eligible(i)&&(pass||!(profile.talks[i/32]&(1u<<(i%32)))))pool[count++]=i;
  const int pick=pool[decor.pick(count)];
  profile.talks[pick/32]|=1u<<(pick%32);
  // One glass marked 1, then both meters showing the next duel's bonus.
  // This scene must not deal cards or modify the battle random number stream.
  view="first";choose({"SYS_05BTN_DRK_SOUL_000"});
  panel(lateBarTalk()?"T_FAM_CHEERS_A_TYPEC_01":"T_FAM_CHEERS_A_TYPEA",opts.animation?2.10f:.45f,"CheersReaction");
  string drinking=lateBarTalk()?"T_FAM_DRINK_A_TYPEC_02":"T_FAM_DRINK_A_TYPEA_02";
  panel(drinking,opts.animation?length(drinking)+.60f:.55f);
  panel("toast-board",opts.animation?2.8f:.9f,"PutGlass");
  view="";
  say(talkPairs[pick].first,2);say(talkPairs[pick].next,3);
  break;
 }
 case S::FirstChallenge:
  say("EVE_CHALLENGE_000_000",1,"SitDown","bgm140");say("EVE_CHALLENGE_000_010",3);break;
 case S::ToBar:case S::WelcomeBack:{
  int group=visit.lossVoice>=21&&visit.lossVoice<=23?visit.lossVoice:21+clamp(run.candles,0,2);
  if(sequence==S::ToBar){
   panel("black",.24f,"OpenToiletDoor");
   movie("T_PRERENDER_TOILET_STAIRS","TOILET_STAIRS");
  }
  view="";int from=group==23?30:20;
  say(ev(group,from),group==22?2:5,"OpenBarDoor_Entrance","bgm070");
  seq(group,from+10,group==21?40:group==22?30:50);break;
 }
 case S::ToToilet:panel("black",.42f,"CloseFamDoor");break;
 case S::End0:
  panel("black",.38f,"Playerlimit","bgm200");
  comicVomit();say(endEv(1,0));
  view=art(20,10);en(1,10,30);view=art(20,20);en(1,40,60);
  panel(art(20,25));break;
 case S::End1:
  panel("black",opts.animation?1.5f:.2f,"Kiss","bgm200");
  view=art(40,50);say(ev(100,0));seq(100,10,30);break;
 case S::End2:
  view=art(30,10);en(2,10,20);view=art(30,20);en(2,30,40);
  panel("black",opts.animation?2.6f:.25f,"CloseBarDoor");
  panel("T_PRERENDER_CORRIDO",3.f,"Footstep_Outside");
  panel("T_PRERENDER_TITLE",2.f,"");
  panel("black",opts.animation?.8f:.2f,"PaperPuke");
  panel("T_EVENT_030_030",3.3f,"");
  panel(art(30,40),0,"YourMemoOpen");panel(art(30,50),0,"YourMemoOpen");
  view=art(30,60);say(endEv(2,45),1,"YourMemoOpen");break;
 case S::ExitEpilogue:
  view="black";
  if(ending==9){
   for(int i=0;i<3;i++)say(fmt("EPILOGUE_000_%03d",i*10));
   panel(art(60,40),0,"");
  }else en(2,50,70);
  break;
 case S::ChallengeEpilogue:
  view="black";say("EPILOGUE_010_000");say("EPILOGUE_010_010");break;
 case S::End3:
  view=art(30,20);en(3,0,10);
  panel("black",.35f,"");panel("black",.25f,"KeyPuke");
  panel("T_PLAYER_BLOODVOMIT_A",1.9f,"");panel("T_PLAYER_BLOODVOMIT_A",0,"");
  view="frozen-corridor";say(endEv(3,20));
  view=art(30,20);en(3,30,60);
  panel("T_PRERENDER_PUKEY_CORRIDO",1.9f,"T_PRERENDER_PUKEY_CORRIDO","bgm200");
  say(endEv(4,10));say(endEv(4,20));break;
 case S::End4:
  movie("T_PRERENDER_TOILET_STAIRS_DEATH","T_PRERENDER_TOILET_STAIRS_DEATH");
  panel("death-call",0,"Blackout");
  view="black";say(endEv(5,0),1,"","bgm200");say(endEv(5,10));break;
 case S::End5:
  say(endEv(6,0),14,"Playerlimit","bgm200");say(endEv(6,10),14);
  comicVomit();panel(art(20,3),0,"");break;
 case S::End6:
  say(endEv(7,0),9,"","bgm200");say(endEv(7,10),10);say(endEv(7,20),4);
  comicVomit();panel(art(20,3),0,"");panel("T_SPECIALART_030",3.f,"");break;
 case S::End7:
  if(opts.animation){
   panel("limit-board",1.3f,"me004","bgm200");panel("limit-board",1.0f,"Playerlimit");
   panel("pair:win",.82f,"");
  }
  view=art(20,10);say(endEv(8,0),1,"","bgm200");say(endEv(8,10));
  view=art(20,20);en(8,20,50);break;
 case S::End8:
  panel("keys",0,"EVE_240_SE_KEYGLOW","bgm190");
  panel("seal-white",0,"SealFemme");panel("seal-noise",0,"EVE_END09_SE_NOISE");
  panel(art(50,30),0,"EVE_END09_SE_KEY1");panel(art(50,40),0,"EVE_END09_SE_KEY2");
  panel(art(50,60),0,"EVE_END09_SE_KEY3");
  view=art(50,70);say(endEv(9,0));panel(art(50,70),0,"EVE_END09_SE_NOISE");
  view=art(50,80);say(endEv(9,10));break;
 case S::End9:
  say(endEv(10,0),3,"","bgm170");
  panel("black",opts.animation?1.6f:.2f,"");view="pain";
  for(int i=1;i<=4;++i)say(endEv(10,i));
  panel(art(60,20),0,"");panel(art(60,10),0,"");panel(art(60,30),0,"");
  view="black";say(endEv(10,10));break;
 case S::End10:
  if(opts.animation)panel("T_FAM_PUKE_A_06",length("T_FAM_PUKE_A_06"),"LEVEL4_OVERKILL_PUKE_SE");
  view="T_FAM_STANDBY_A_TYPEC_04";say(ev(230,0),4);view="";
  for(int i=0;i<3;i++)say(fmt("EVE_CHALLENGE_100_%03d",10*i),4,"",i==0?"bgm170":"");
  break;
 }
 if(sequence==S::FirstWin||sequence==S::Win||sequence==S::Loss||(sequence==S::Fragment&&!soloFragment)||sequence==S::ReturnKeys)
  panel("level",0,"");
 cue(0);
}

size_t Game::dialogueEnd(float elapsed)const{
 // WB_ComicEvent and WB_SearchMode instantiate WB_MainGame_DialogueText.
 // Use the battle widget's timer for speech and story text alike, including
 // punctuation. Consume complete UTF-8 characters, never individual bytes.
 if(opts.speed>=3||saying.empty())return saying.size();
 float interval=opts.speed==0?.152f:opts.speed==1?.125f:.1f;
 int n=int((max(0.f,elapsed)+.005f)*revealRate/interval);
 const char* start=saying.c_str(),*p=start;
 while(*p&&n-->0)utf(p);
 return size_t(p-start);
}
void Game::cue(int i){
 if(i<0||i>=int(lines.size())){endScript();return;}
 current=i;sel=0;cueTime=0;textTimer=0;fully=false;
 const auto&c=lines[i];
 // CS_EVENT_000_01 grants the first toast immediately after EVE_000_050.
 if(story==Story::Meet&&c.view=="T_FAM_DRINK_A_TYPEA_01")profile.award(1);
 bookDetail=-1;
 if(receivedCard()){
  int id=soulId>=Pride&&soulId<=Gluttony?sinCard[soulId]:Check;
  page=id-1;
  newTricks|=(soulId==Dareka?7u:1u)<<id;
 }
 if(backdrop!=c.view){
  sound.stopCinematic();
  if(c.view!="lust-tip"||backdrop!="lust-soul")viewTime=0;
  backdrop=c.view;
 }
 else if(i>0&&c.view.empty()&&c.actor!=lines[i-1].actor)viewTime=0;
 if(startsWith(c.view,"T_EVENT_"))p.art.prepare(tag(c.view));
 // The final question has two possible successors, both in other
 // sequences. Queue both without predicting or changing the answer.
 if(sound.readerReady&&story==Story::Meet&&c.answers.size()==2){
  sound.prepare("EVE_000_120");sound.prepare("EVE_000_130");
 }
 if(sound.readerReady&&i+1<int(lines.size())){
  auto& next=lines[i+1];
  sound.prepare(next.text);sound.prepare(next.effect);sound.prepare(next.music);
 }
 if(p.art.worker&&i+1<int(lines.size())&&(p.art.bank.find(tag(c.view))||c.view=="black")){
  // A full-screen still leaves the video stream idle. Decode the next
  // animated panel while the player is still looking at the drawing.
  const string& look=lines[i+1].view;
  if((startsWith(look,"T_EVENT_")||startsWith(look,"T_PRERENDER_")||
      startsWith(look,"T_PLAYER_"))&&p.movies.find(tag(look)))
   p.overlay.prime(p.movies,tag(look));
 }
 // The player film owns overlay for two cues before the frozen scene.
 // Warm the other channel while that film is still playing.
 if(p.art.worker&&c.view=="T_PLAYER_BLOODVOMIT_A"&&i+1<int(lines.size())&&
    (lines[i+1].view=="frozen-corridor"||(i+2<int(lines.size())&&lines[i+2].view=="frozen-corridor")))
  p.actor.prime(p.movies,tag("T_PRERENDER_CORRIDO"));
 if(p.art.worker&&c.view=="T_PRERENDER_CORRIDO"&&i+1<int(lines.size())&&lines[i+1].view=="T_PRERENDER_TITLE")
  p.actor.prime(p.movies,tag("T_PRERENDER_TITLE"));
 if(p.art.worker&&i+1==int(lines.size())&&(story==Story::Accept||story==Story::Refuse))
  p.actor.prime(p.movies,tag("T_FAM_STANDBY_A_TYPEA_01"));
 if(story==Story::FirstWin&&p.art.worker&&c.view=="pair:event2")
  p.actor.prime(p.movies,tag("T_FAM_STANDBY_A_TYPEA_04"));
 if(c.view=="wave"&&p.art.worker)p.overlay.prime(p.movies,tag("T_FAM_BOW_A"));
 if(p.art.worker&&story==Story::Meet&&c.view=="T_FAM_BOW_A"&&i+1<int(lines.size())){
  const int face=lines[i+1].actor;
  if(face>=1&&face<=15){
   const u32 id=tag(fmt("T_FAM_STANDBY_A_TYPEA_%02d",face));
   if(p.actor.clip==id||p.actor.open(p.movies,id))p.actor.followLoop(time);
  }
 }
 if(p.art.worker&&i+1<int(lines.size())&&c.view.empty()&&lines[i+1].view=="first")
  p.overlay.prime(p.movies,tag("T_FAM_CHEERS_A_TYPEA_Still"));
 if(p.art.worker&&c.view=="first"&&i+1<int(lines.size()))
  // The first-person story shot plays the movie from cell zero. The
  // battle path alone uses hand-painted cels before movie cell 23.
  p.actor.prime(p.movies,tag(lines[i+1].view));
 if(p.art.worker&&startsWith(c.view,"T_FAM_CHEERS")&&i+1<int(lines.size())&&startsWith(lines[i+1].view,"T_FAM_DRINK"))
  p.overlay.prime(p.movies,tag(lines[i+1].view));
 if(p.art.worker&&(c.view=="key-black"||c.view=="soul-drink")&&(story==Story::SilverSoul||story==Story::GoldSoul)){
  if(p.overlay.clip!=tag("T_PLAYER_BLOODVOMIT_A"))p.overlay.prime(p.movies,tag("T_PLAYER_BLOODVOMIT_A"));
 }
 if(c.music.size())sound.music(c.music);
 if(c.effect.size()){
  bool track=startsWith(c.effect,"T_PRERENDER_")||c.effect=="TOILET_STAIRS"||
    c.effect=="CRIME"||c.effect=="Footstep_Outside"||c.effect=="EVE_END09_SE_NOISE"||
    c.effect=="LEVEL4_OVERKILL_PUKE_SE"||c.effect=="Drinking";
  if(track)sound.cinematic(c.effect);else sound.se(c.effect);
  if(c.effect=="LEVEL4_OVERKILL_PUKE_SE")sound.se("me002");
 }
 speak(c.text,0);voiceLen=speakLength;
 if(c.answers.size())fully=true;
}
void Game::nextCue(){
 if(current+1<int(lines.size()))cue(current+1);
 else endScript();
}
void Game::endScript(){
 using S=Story;
 sound.stopCinematic();sound.hush();speakTime=0;backdrop.clear();saying.clear();
 if(story>=S::End0){
  ending=int(story)-int(S::End0);
  if(ending==9||ending==2)showCredits(true);else startEnding(ending);
  return;
 }
 switch(story){
 case S::Intro:
  introBattle=1;visit=Visit{};visit.x=entry::spawn.x;visit.y=entry::spawn.y;visit.yaw=entry::yaw;
  openBar();transition=0;break;
 case S::Meet:play(response?S::Accept:S::Refuse);break;
 case S::Accept:case S::Refuse:profile.hasIntro=1;introBattle=0;beginDuel();break;
 case S::FirstChallenge:beginDuel();break;
 case S::FirstWin:
  checkpoint(InBar);openBar();notify(get("SYS_BAR_SEARCHSTART"),itemLayout::messageDelay+itemLayout::messageSpan,mint);speak(ev(10,70),3.1f);break;
 case S::Win:case S::Loss:case S::Break:
  if(story==S::Loss&&visit.room==1)profile.award(33);
  checkpoint(InBar);openBar();
  if(story==S::Win)notify(get("SYS_BAR_SEARCHSTART"),itemLayout::messageDelay+itemLayout::messageSpan);
  break;
 case S::AtDoor:
  if(response==2)enterRoom();else play(response==0?S::RestReady:S::RestLater);
  break;
 case S::RestReady:
  visit.rest=0;visit.x=visit.y=0;visit.yaw=-90;visit.pitch=0;checkpoint(InBar);openBar();break;
 case S::RestLater:openBar();break;
 case S::AcquireSoul:
  openBar();break;
 case S::SilverSoul:play(response?S::KeyNo:S::KeyYes);break;
 case S::GoldSoul:play(response?S::GoldNo:S::GoldYes);break;
 case S::GoldYes:case S::GoldNo:heading=response;play(S::Confront);break;
 case S::Fragment:
  if(soloFragment){
   // The balance and experience were already committed by finishDuel.
   // Commit just the item and return to the still-pending reward.
   checkpoint(PostDuel);keepFragmentPose=true;
   setScreen(Screen::Result);started=false;sound.music("bgm130");break;
  }
  [[fallthrough]];
 case S::KeyYes:case S::KeyNo:case S::Confront:case S::ReturnKeys:
  checkpoint(InBar);openBar();
  if(story==S::Fragment||story==S::ReturnKeys)
   notify(get("SYS_BAR_SEARCHSTART"),itemLayout::messageDelay+itemLayout::messageSpan);
  break;
 case S::Room:
  ++run.visits;profile.award(27);
  profile.unlockedLust=1;unlockMemo(15);
  if(run.visits>=3){play(S::End1);break;}
  visit.room=2;visit.rest=2;visit.x=-320;visit.y=-355;visit.yaw=180;visit.pitch=-15;
  openBar();memo(13);break;
 case S::LeaveRoom:
  if(response)openBar();else play(S::UnlockLust);
  break;
 case S::UnlockLust:
  visit.rest=0;visit.room=0;visit.x=0;visit.y=0;visit.yaw=-90;visit.pitch=0;
  checkpoint(InBar);openBar();notify(get("PSV_LUST"),3,blush);break;
 case S::Secret:
  // CS_EVENT_END07_00 only marks the documents as read.
  visit.read=1;checkpoint(InBar);openBar();
  break;
 case S::Escape:
  play(response==0?S::ContinueBattle:response==1?S::OpeningDoor:S::Seal);
  break;
 case S::ContinueBattle:beginDuel();break;
 case S::ExitEpilogue:startEnding(ending==9?9:2);break;
 case S::ChallengeEpilogue:
  // The win and retry record are already durable. Returning from the two
  // final voice lines only opens the growth / retry menu.
  setScreen(Screen::Ending,0);t=1.f;sel=0;cueTime=0;started=true;challengeEpilogue=true;break;
 case S::OpeningDoor:play(run.ice>=3?S::End3:S::End2);break;
 case S::Seal:
  if((run.keys&7)==7){checkpoint(FinalQuestion);play(S::Memory);}
  else play(S::End7);
  break;
 case S::Memory:if(response)play(S::End7);else play(S::Resolve);break;
 case S::Resolve:heading=response;play(S::Reckon);break;
 case S::Reckon:profile.award(34);run.tier=4;run.wins=0;run.finale=1;run.look=3;beginDuel();break;
 case S::Finale:play(response?S::FinalStay:S::FinalClose);break;
 case S::FinalClose:case S::FinalStay:
  if(response){play(S::Finale);cue(int(lines.size())-1);}
  else play(story==S::FinalClose?S::End8:S::End9);
  break;
 case S::Picture1:case S::Picture2:case S::Picture3:
  run.paintings=max(run.paintings,1+int(story)-int(S::Picture1));
  if(!run.challenge)unlockMemo(16+int(story)-int(S::Picture1));
  if(story==S::Picture3&&paintingHint()){play(S::End6);break;}
  checkpoint(InBar);openBar();break;
 case S::DrinkTogether:
  visit.x=0;visit.y=0;visit.yaw=-90;visit.pitch=0;
  run.barDrinks++;visit.drank=1;checkpoint(InBar);openBar();notify(get("PSV_TOAST"),2.5f,mint);break;
 case S::ToBar:case S::WelcomeBack:
  visit.room=0;visit.x=-327;visit.y=19;visit.yaw=5;visit.pitch=0;
  if(run.lastLoss)beginDuel();else{checkpoint(InBar);openBar();}
  break;
 case S::ToToilet:
  visit.room=1;visit.x=-1417;visit.y=-567;visit.yaw=-111;visit.pitch=-4;
  checkpoint(InBar);openBar();break;
 default:openBar();break;
 }
}
// WB_GameOver counts twenty points a second in the supplied recordings.
// The active save already contains the award. Derive a visible intermediate
// value from the pre-duel level, including every threshold crossed on Hard.
float Game::experienceEnd()const{
 if(screen==Screen::Ending&&!pendingGrowth)return expStart;
 int amount=max(0,d.xp);
 if(profile.level==20){
  int toCap=-max(0,d.startXP);
  for(int i=clamp(d.startLv,1,20);i<20;i++)toCap+=run.hard?levels[i].hard:levels[i].xp;
  amount=clamp(toCap,0,amount);
 }
 return expStart+amount*.05f;
}
Game::Experience Game::experience(float age)const{
 auto need=[&](int lv){return lv>=20?0:run.hard?levels[lv].hard:levels[lv].xp;};
 if(screen==Screen::Ending&&!pendingGrowth)return {profile.level,profile.visibleXP(),need(profile.level),-8};
 int lv=clamp(d.startLv,1,profile.level);
 int shown=clamp(int((age-expStart)*20+.0002f),0,max(0,d.xp));
 int xp=d.startXP+shown;
 float crossed=-8;
 while(lv<profile.level&&xp>=need(lv)){
  xp-=need(lv++);
  crossed=expStart+.05f*(shown-xp);
 }
 if(age+.00001f>=experienceEnd()){lv=profile.level;xp=profile.visibleXP();}
 return {lv,xp,need(lv),crossed};
}
bool Game::tickExperience(const Input&in,bool retry){
 fully=true;
 if(in.tx>=0)touchChoice=true;
 else if(in.pressed)touchChoice=false;
 const float before=cueTime-dt,end=experienceEnd();
 const bool shortcuts=in.hit(Ok|Back|Start);
 const bool skip=opts.animation&&before<end&&cueTime>.10f&&
                 (shortcuts||in.tap(749,417,125,49));
 if(skip){cueTime=end+.02f;sound.se("ClickButton");}
 auto crossed=[&](float t0){return before<t0&&cueTime>=t0;};
 if(opts.animation&&!skip&&end>expStart&&crossed(.30f))sound.play("ExpGauge_Loop",3,true);
 if((opts.animation&&crossed(expStart))||(!opts.animation&&before<.0001f)){
  // prepareVisit has already set the return point. Resuming once the
  // counter starts must not play the payout or the item drop twice.
  if(!retry){
   checkpoint(InBar);
   if(saveInd>0)saveInd=saveSpan=3.f;
  }else if(endingSaved){
   // startEnding already saved the retry point. Never replace it with
   // the bar snapshot, and never award this XP a second time.
   saveInd=saveSpan=3.f;
  }
 }
 if(opts.animation){
  if(experience(cueTime).level>experience(before).level){
   sound.se("LevelUp");sound.se("StatUp");
  }
  if(crossed(end)){
   sound.stopCinematic();if(end>expStart)sound.se("ExpGauge_Stop");
  }
  if(skip||cueTime<end+.16f)return false;
 }
 return true;
}
void Game::updateExperience(const Input&in){
 if(!tickExperience(in,false))return;
 const bool shortcuts=in.hit(Ok|Back|Start);
 if((!(profile.seenHelp&8)&&!run.challenge)||in.tap(619,127,52,54)||in.hit(Tri)){
  profile.seenHelp|=8;instructions(6);sub=99;return;
 }
 if(cueTime>.12f&&(shortcuts||in.tap(368,348,224,51))){
  sound.se("ClickButton");nextCue();
 }
}
void Game::updateScript(const Input&in){
 if(current>=int(lines.size()))return;
 const Cue& c=lines[current];
 viewTime+=dt;cueTime+=dt;textTimer+=dt;storyTime+=dt;
 if(c.view=="life")lossSound(cueTime-dt,cueTime);
 auto reached=[&](float start){return cueTime>=start&&cueTime-dt<start;};
 if(c.view=="soul-drink"&&reached(.22f))sound.cinematic("Drinking");
 if(story==Story::Meet&&c.view=="T_FAM_DRINK_A_TYPEA_01"&&opts.animation&&reached(.32f))sound.cinematic("Drinking");
 if(c.view=="T_PRERENDER_CRIME"&&reached(.25f))sound.cinematic("CRIME");
 if(c.view=="T_PRERENDER_PUNISHMENT"&&reached(.25f))sound.cinematic("T_PRERENDER_PUNISHMENT");
 if(c.view=="key-black"&&reached(.65f))sound.se("KeyPuke");
 if(c.view=="level"){updateExperience(in);return;}
 if(c.view=="lust-tip"){
  fully=true;
  if(cueTime>=.13f&&(in.hit(Ok|Back)||in.tap(375,322,211,53))){
   sound.se("ClickButton");nextCue();
  }
  return;
 }
 if(c.view=="soul-result"||c.view=="soul-rank"){
  fully=true;updateSoulResult(in);return;
 }
 if(startsWith(c.view,"key-hand")||c.view=="fragment-pick"||startsWith(c.view,"item")){
  // Original WaitNext, WaitPickKeyItems and ItemGet wait for the player.
  // Auto-text and the shoulder fast-forward only affect dialogue.
  fully=true;
  bool item=startsWith(c.view,"item"),pick=c.view=="fragment-pick";
  if(in.tx>=0)touchChoice=true;
  else if(in.pressed)touchChoice=false;
  if(pick&&reached(itemLayout::touchDown))sound.se("PutGlass");
  bool tap=item?in.tap(345,440,270,67):pick?in.tap(399,256,156,217):in.tx>=0;
  float ready=pick&&opts.animation?itemLayout::touchDown:.13f;
  if(cueTime>=ready&&(in.hit(Ok)||(!pick&&in.hit(Back))||tap)){
   if(pick){run.keys|=4;profile.award(31);}
   else sound.se("ClickButton");
   nextCue();
  }
  return;
 }
 if(story==Story::DrinkTogether&&opts.animation){
  bool later=lateBarTalk();
  if(startsWith(c.view,"T_FAM_CHEERS")&&reached(.30f)){
   speak(later?barCheersLate[decor.pick(2)]:barCheers[decor.pick(3)],0);fully=true;
  }
  if(startsWith(c.view,"T_FAM_DRINK")){
   if(reached(.22f))sound.cinematic("Drinking");
   if(reached(later?3.40f:2.20f)){
    speak(later?barDrinkLate[decor.pick(2)]:barDrink[decor.pick(2)],0);fully=true;
   }
  }
 }
 if(c.text=="EVE_110_010"){
  if(reached(itemLayout::sound))sound.se("me002");
  if(cueTime>=max(itemLayout::dust+.61f,voiceLen)){nextCue();return;}
 }
 if(c.view=="pair"&&reached(itemLayout::touchDown))sound.se("PutGlass");
 if(!c.answers.empty()){
  bool ok=false;
  int n=int(c.answers.size());
  if(c.view=="pair"){
   if(in.horizontal()||in.vertical()){
    touchChoice=false;
    if(!(which&(1<<(sel^1))))sel^=1;
   }
   if(in.tap(358,267,322,211)){sel=in.tx>=516;ok=true;touchChoice=true;}
   ok|=in.hit(Ok);
   if(opts.animation&&cueTime<itemLayout::touchDown)return;
   if(ok&&!(which&(1<<sel))){
    which|=1<<sel;sound.se("RewardKey");sel^=1;
    if(which==3){run.promise=1;nextCue();}
   }
   return;
  }
  if(story==Story::Meet&&c.view=="T_EVENT_000_100"){
   if(in.hit(Left|L))sel=0;
   if(in.hit(Right|R))sel=1;
   if(in.tap(0,305,245,239)){sel=0;ok=true;}
   if(in.tap(715,305,245,239)){sel=1;ok=true;}
   ok|=in.hit(Ok);
  }else if(c.view=="first")ok=in.hit(Ok)||in.tap(300,139,360,380);
  else if(c.view=="last"){
   ok=menuInput(in,sel,n,357,338,233,246,true);
   if(in.tap(218,160,526,259)){sel=in.tx>=480;ok=true;}
  }else{
   if(in.horizontal())sel=cycle(sel,in.horizontal(),n);
   ok=menuInput(in,sel,n,480,348-(n-1)*44,375,44);
  }
  if(ok){response=sel;sound.se("ClickButton");nextCue();}
  return;
 }
 if(in.hit(Select)){opts.autoText^=1;notify(opts.autoText?get("PSV_AUTO_ON"):get("PSV_AUTO_OFF"));}
 if(cueTime<.08f)return;
 bool skip=in.hit(Ok|Back)||in.tx>=0;
 bool quick=(in.held&R)&&cueTime>.15f&&!noSkipComic();
 if(!fully)fully=dialogueEnd(textTimer)==saying.size();
 if(skip&&!fully){fully=true;return;}
 bool wave=c.view=="wave";
 if(skip||quick||(c.duration>0&&cueTime+.00001f>=c.duration)||
    (wave&&cueTime>=max(56.f/24,voiceLen+entry::tail))||
    (!wave&&c.duration<=0&&opts.autoText&&fully&&cueTime>max(voiceLen+.35f,min(7.5f,1.3f+saying.size()/40.f)))){
  if(skip)sound.se("TextNext",45);
  nextCue();
 }
}
void Game::storyTable(const string& view,int face){
 bool pick=view=="first";
 bool shared=story==Story::DrinkTogether;
 bool toast=startsWith(view,"T_FAM_CHEERS");
 bool judge=view=="toast-board";
 float zoom=judge?ease(cueTime*2.7f):0;
 Vec eye=pick?Vec{0,14,147}:judge?Vec{60,-60,170}:Vec{0,0,165};
 camera.set(eye,-90,0,pick?73:70);
 p.world.drawTable(camera,min(3,run.paintings+1),opts.effects?run.look:0);
 drawWicks();if(!judge)drawTableGlow();
 float cx=mix(480.f,180.f,zoom),w=pick?872:mix(964.f,1404.f,zoom);
 float top=pick?-37.f:mix(-16.f,-99.f,zoom),a,b,k;
 if(!judge&&camera.project({0,-173,120},a,b,k))p.actor.bottom=b+1;
 string name=pick?"T_FAM_CHEERS_A_TYPEA_Still":judge?"T_FAM_STANDBY_A_TYPEA_03":view;
 float s=toast?max(0.f,viewTime-(shared?.30f:0.f)):viewTime;
 femme(name,s,cx-w*.5f,top,w,w*.5625f,judge,opts.effects?rgb(254,216,222):white);
 p.actor.bottom=H;
 if(opts.effects)p.center("soft",cx,judge?362:321,w*.60f,272,rgb(251,156,182,56));
 aura();p.img("shade",0,110,960,-110,rgb(0,0,0,234));p.img("shade",0,395,960,149,rgb(0,0,0,217));
 if(shared){
  float value=run.initialDrink(profile)+(judge?ease((cueTime-.16f)*2.4f):0);
  drawBoard(mix(766,555,zoom),mix(232,273,zoom),mix(1.11f,1.79f,zoom),value);
 }
 if(pick){
  p.center("shadow",480,398,96,19,alpha(black,.8f));
  p.pic(flips::GLASS_A_TYPEA_LOOP.at(time,true),480,367,62);
  if(shared)numbers(1,480,286,48);else p.pic("ink10",480,286,44);
  p.center("box",480,479,336,47);label(get("SYS_BATTLE_GRASSCHOSEN"),480,467,18,white,1,313);
  if(layer==Layer::None)padMark(Ok,438,479,28);
  if(!shared&&!cleanView&&current>0)subtitle(get(lines[current-1].text),30,false,17);
 }else if(!judge){
  if(toast){
   if(viewTime<.37f)p.img("Player_WaitCheer0",0,2,960,540);
   else p.img(flips::Player_Cheer.at(max(0.f,viewTime-.37f)),0,2,960,540);
  }else p.img(flips::Player_Drink.at(max(0.f,viewTime-.10f)),176,2,960,540);
 }
}
// The PC script switches between full-screen, comic, and in-world shots.
// Use one classification for drawing the border and hit-testing its button.
bool Game::comicCue()const{
 if(screen!=Screen::Script||current>=int(lines.size()))return false;
 const auto&c=lines[current];const string&v=c.view;
 if(story==Story::End4)return false;
 return startsWith(v,"T_EVENT_")||v=="T_SPECIALART_030"||startsWith(c.text,"PAST_")||
        v=="black"||v=="pain"||v=="T_PRERENDER_PAINFUL"||v=="lust-soul"||v=="lust-tip"||
        story==Story::End2||story==Story::End3||story==Story::ExitEpilogue||story==Story::ChallengeEpilogue;
}
// StartComicNoSkip is used for these two epilogues only. The ordinary
// ExitEpilogue after ending 2 still has the standard skip command.
bool Game::noSkipComic()const{
 return screen==Screen::Script&&(story==Story::ChallengeEpilogue||
        (story==Story::ExitEpilogue&&ending==9));
}
bool Game::comicSkip()const{
 if(screen!=Screen::Script||current>=int(lines.size())||!lines[current].answers.empty())return false;
 if(noSkipComic())return false;
 return comicCue()||backdrop=="T_PLAYER_PRAY_SOUL_A";
}
void Game::drawScript(){
 if(current>=int(lines.size()))return;
 const Cue&c=lines[current];const string&v=c.view;
 if(startsWith(v,"T_EVENT_")&&!p.art.prepare(tag(v))){p.rect(0,0,W,H,black);return;}
 // Read a single future illustration, while keeping the current one in use.
 if(p.art.worker){
  // The player can leave the level panel directly for the bar. The
  // room lighting and apparent actor size can both change on that cut.
  if(v=="level"&&!visit.room&&(story==Story::Win||story==Story::FirstWin||
     story==Story::Break||story==Story::Fragment||story==Story::ReturnKeys)){
   const int stage=roomLighting();
   p.art.anticipate(tag("stand1"),stage);
  }
  // The next two dialogue shots share the same 8 pairs of cels. Load
  // them under the same LUT as backdropScene while the first pose holds.
  if((story==Story::FirstWin||story==Story::Fragment||story==Story::ReturnKeys)&&
     (v=="pair:event0"||v=="pair:event1"||v=="pair:event2")){
   const auto& back=flips::FAM_PUKE_A_02_BACK_Event_010_02;
   const auto& front=flips::FAM_PUKE_A_02_FRONT_Event_010_02;
   int grade=story==Story::FirstWin?victoryLighting(p.art.grade):p.art.grade;
   float t=v=="pair:event2"?viewTime:
           v=="pair:event1"&&story!=Story::FirstWin?max(0.f,viewTime-itemLayout::duck):0.f;
   // Refresh the future poses even when the worker is busy. Otherwise
   // cache trimming can evict a ready front layer while the back loads.
   u32 bk=0,fg=0;
   for(int j=clamp(int(t*back.rate),0,back.size-1);j<back.size;++j){
    u32 a=tag(back.cells[j]),b=tag(front.cells[min(j,front.size-1)]);
    if(a!=bk)p.art.anticipate(a,grade);
    if(b!=fg)p.art.anticipate(b,grade);
    bk=a;fg=b;
   }
  }
  if(story==Story::AcquireSoul&&v=="soul-drink"&&
     (soulDetail(soulId<0?Dareka:soulId,acquiredRank).count||
      (soulId>=Pride&&soulId<=Gluttony&&acquiredRank==1))){
   // drawTrickGrid shows the updated levels, including the three
   // basic cards granted together. Do not fetch locked card faces.
   bool hidden=false;
   for(int i=1;i<=10;i++){
    if(!trickUnlocked(i)){hidden=true;continue;}
    p.art.anticipate(tag(fmt("card%d_%d",i,run.maxLv(i))),p.art.grade);
   }
   if(hidden)p.art.anticipate(tag("cardback"),p.art.grade);
  }
  u32 next=v=="T_EVENT_010_090"?tag("T_EVENT_000_095"):0;
  for(int i=current+1;!next&&i<int(lines.size());++i){
   const string& look=lines[i].view;
   if(look!=v&&startsWith(look,"T_EVENT_")&&p.art.bank.find(tag(look))){next=tag(look);break;}
   if(look!=v&&((look=="T_PLAYER_BLOODVOMIT_A"&&story==Story::End3)||look=="T_EVENT_030_030")){next=tag(art(30,25));break;}
  }
  if(!next&&story==Story::Meet)next=tag(art(0,120));
  if(!next&&story==Story::OpeningDoor)next=tag(art(30,run.ice>=3?20:10));
  if(!next&&story==Story::End9)next=tag(art(60,40));
  if(!next&&story==Story::ExitEpilogue&&ending==9)next=tag("T_ENDING_090");
  if(!next&&story>=Story::End0)next=tag(fmt("T_ENDING_%03d",(int(story)-int(Story::End0))*10));
  if(next)p.art.prepare(next);
  // Let the next full-screen panel take priority. While the door
  // closes the spare worker can stage the first 16 waving cels.
  if(story==Story::Intro&&(v=="T_EVENT_000_040"||v=="T_EVENT_000_050"))
   anticipateWave(-1);
  // Reserve the upcoming animation in the dark interval. The same
  // worker queues one illustration per frame and retires it normally.
  for(int i=current+1;i<=current+2&&i<int(lines.size());++i){
   const auto& look=lines[i].view;
   if(look=="lust-soul"||look=="frozen-corridor"){
    p.warmSpirit(look=="lust-soul"?4:12,0);break;
   }
  }
 }
 bool past=startsWith(c.text,"PAST_"),picture=startsWith(c.text,"SYS_DIALOGUE_FEMMEART"),info=startsWith(c.text,"EVE_220_000_");
 bool last=v=="last";
 // The comic widget faces the player. A ghost in the 3D bar is
 // projected from the other side. Reuse its original, unmirrored cel
 // positions with no extra halo or synthetic bobbing inside the frame.
 auto ghost=[&](int id,comic::Fire f,float age){
  if(cleanView){
   float k=W/comic::normal.w;
   f.x=480+(f.x-480)*k;f.y=272+(f.y-272)*k;f.side*=k;
  }
  p.spirit(id,age,f.x,f.y,f.side,1.f,false);
 };
 auto noise=[&](float opacity){
  if(!opts.effects)return;
  p.img("staticNoise",-12*(frame%5),-18*((frame+3)%4),W+60,H+64,alpha(white,opacity*.40f));
  p.img("lookGrain",-(frame%4)*19.f,-(frame%3)*23.f,W+80,H+72,alpha(white,opacity));
 };
 if(v=="level"){drawExperience();return;}
 if(v=="first-rise"||v=="first-exit"){
  // CS_EVENT_010_00 fades all layers out, waits in darkness, then
  // returns to the seated pose without a wallet or a tilted board.
  bool rise=v=="first-rise";
  float hold=rise?itemLayout::firstWait:itemLayout::firstLinger;
  bool outgoing=rise&&cueTime<1.f;
  if(rise&&!outgoing&&cueTime<1.f+hold){p.rect(0,0,W,H,black);return;}
  if(outgoing){
   backdropScene(0,1,"pair:event2",9.f,false,1.30f);
   drawFireflies(3.f+cueTime);
   resultBoard(9.f);
  }else{
   backdropScene(0,4,"",viewTime,false,1.30f);
   drawBoard(769.5f,233.f,1.10f);
  }
  float k=outgoing?sat(cueTime):rise?1.f-sat(cueTime-1.f-hold):sat(cueTime-hold);
  if(k>0)p.rect(0,0,W,H,alpha(black,1.f-sqrtf(1.f-k)));
  return;
 }
 bool framed=comicCue();
 auto filmPlate=[&](const string&k,float at,bool actor=false){
  comic::Plate m=cleanView?comic::Plate{480,272,960,540}:comic::normal;
  if(!cleanView)p.rect(0,0,W,H,black);
  (actor?p.actor:p.overlay).play(p.movies,tag(k),at,false,m.x-m.w*.5f,m.y-m.h*.5f,m.w,m.h);
 };
 bool seated=(story==Story::Meet||story==Story::DrinkTogether)&&
  (v=="first"||v=="toast-board"||startsWith(v,"T_FAM_CHEERS")||startsWith(v,"T_FAM_DRINK"));
 bool portrait=(v.empty()||v=="T_FAM_BOW_A")&&!afterMatchScene()&&(story<Story::End0||story==Story::End6)&&story!=Story::Intro;
 if(v=="soul-result"||v=="soul-rank"){drawSoulResult();return;}
 if(startsWith(v,"item")){drawItemGet(clamp(int(v.back()-'0'),0,2));return;}
 if(startsWith(v,"fragment-")||v=="pair-hold"||startsWith(v,"key-")||((story==Story::SilverSoul||story==Story::GoldSoul)&&
     (v=="T_PLAYER_BLOODVOMIT_A"||v=="T_PRERENDER_CRIME"||v=="T_PRERENDER_PUNISHMENT"))){
  drawRitual(v);return;
 }
 if(story==Story::Meet&&v=="T_FAM_BOW_A"&&layer==Layer::None&&p.art.worker)p.actor.followLoop(time);
 if(seated){storyTable(v,c.actor);}
 else if(portrait){barPortrait(c.actor,v,viewTime);}
 else if(v=="black"){p.rect(0,0,W,H,black);}
 else if(v=="death-call"){
  p.rect(0,0,W,H,black);
  if(!cleanView)p.text(endName(4),480,248,48,alpha(rgb(232,1,1),ease(cueTime/1.5f)),1,190,true);
  return;
 }else if(v=="seal-noise"){
  p.rect(0,0,W,H,white);noise(.78f);
 }else if(v=="lust-soul"||v=="lust-tip"){
  p.rect(0,0,W,H,black);
  ghost(4,comic::room,viewTime);
 }else if(v=="frozen-corridor"){
  filmPlate("T_PRERENDER_CORRIDO",0,p.actor.clip==tag("T_PRERENDER_CORRIDO"));
  ghost(12,comic::corridor,viewTime);
 }else if(v=="limit-board"){
  backdropScene(0,3);
  float zoom=ease(viewTime*1.7f);
  float value=mix(float(run.initialDrink(profile)),float(run.maxDrunk(profile)),ease(viewTime-.26f));
  drawBoard(mix(767,543,zoom),mix(232,262,zoom),1.2f+.88f*zoom,value);
 }
 else if(v=="life"){lossScene(cueTime);return;}
 else if(v=="pain"){
  p.rect(0,0,W,H,black);
  if(!cleanView)p.center("msgStrip",480,272,835,109);
 }
 else if(v=="wave"||v=="entry-light"){
  camera.set({entry::spawn.x,entry::spawn.y,entry::eyeHeight},entry::yaw,0,float(opts.fov));
  p.world.draw(camera,1,0,true,0,0,-1);
  gpu::begin3D(camera);drawStanding(true,v=="wave"?viewTime:-1.f);gpu::end3D();aura();
  if(v=="entry-light")return;
 }else if(startsWith(v,"pair:")){
  bool frag=story==Story::Fragment||story==Story::ReturnKeys;
  bool next=frag&&v=="pair:event1"&&viewTime>=itemLayout::duck;
  backdropScene(0,1,next?"pair:event2":v,next?viewTime-itemLayout::duck:viewTime,false,1.30f);
  if(frag){
   drawBoard(769.5f,233,1.1f);
   if(next)drawFireflies(viewTime-itemLayout::dust);
   if(!cleanView&&!saying.empty())subtitle(saying,29,false,17);
   return;
  }else if(afterMatchScene()){
   if(story==Story::FirstWin&&v=="pair:event2")drawFireflies(viewTime-itemLayout::firstDust);
   resultBoard(story==Story::FirstWin?storyTime:9.f);
  }else drawBoard(767,231,1.20f);
 }else if(last||v.empty()||startsWith(v,"T_FAM_")){
  bool spray=v=="T_FAM_PUKE_A_06",inkIdle=v=="T_FAM_STANDBY_A_TYPEC_04";
  string actor=spray?"T_FAM_PUKE_A_05":inkIdle?"pair:idle":v;
  bool close=startsWith(v,"T_FAM_PUKE")||startsWith(v,"T_FAM_DRINK")||startsWith(v,"T_FAM_CHEERS");
  backdropScene(last?.94f:0,c.actor,last?"":actor,viewTime,false,close?1.27f:1.f);
  if(story==Story::FirstWin)drawBoard(769.5f,233.f,1.10f);
  else if(afterMatchScene())resultBoard(v=="T_FAM_PUKE_A_04"&&opts.animation?viewTime-itemLayout::overWait:9.f);
  if(spray&&opts.effects)p.film(v,viewTime);
  if(inkIdle&&opts.animation)p.film(v,viewTime,true);
  if(last){
   int n=2;
   for(int i=0;i<n;++i){
    float x=480+(i-(n-1)*.5f)*246;
    p.center("shadow",x,308,148,34,rgb(0,0,0,189));
    if(sel==i)p.center("soft",x,269,246,209,alpha(pink,.68f));
    p.pic(flips::GLASS_A_TYPEA_LOOP.at(time,true),x,273-(sel==i?5:0),84);
    if(!c.answers.empty())button(get(c.answers[i]),x,349,224,43,sel==i);
   }
  }else if(startsWith(v,"T_FAM_DRINK")&&v!="T_FAM_DRINK_A_KEY"){
   p.img(flips::Player_Drink.at(max(0.f,viewTime-.10f)),0,0,W,H);
  }else if(startsWith(v,"T_FAM_CHEERS")){
   p.img(flips::Player_Cheer.at(max(0.f,viewTime-.40f)),0,0,W,H);
  }
 }else if(v=="room-exit"){
  viewExplore();p.rect(0,0,W,H,alpha(black,.35f));
 }else if(v=="pair"){
  keyBackdrop();
  for(int i=0;i<2;++i)if(!(which&(1<<i)))drawCounterKey(1-i,!touchChoice&&sel==i);
  return;
 }else if(v=="soul-drink"||v=="soul-hold"||v=="T_PLAYER_PRAY_SOUL_A"){
  viewExplore();
  bool pray=v=="T_PLAYER_PRAY_SOUL_A";
  int price=pray&&soulId>=0?soulDetail(soulId,acquiredRank).price:0;
  float payment=pray?ease(viewTime/.74f):1.f;
  if(pray&&soulId>=0){
   int type=soulDetail(soulId,acquiredRank).sprite;
   float fade=1-ease((viewTime/max(.1f,c.duration)-.64f)*3.f);
   float y=212+82*(1-fade);
   p.center("soft",480,y,425,406,alpha(type==12?mint:pink,.23f*fade));
   p.spirit(type,viewTime,480,y,586*(1-(1-fade)*.55f),fade);
  }
  if(!cleanView){
   p.img("money",-13,138,225,53);
   boardNumber(profile.coins+int(price*(1-payment)),99,164,21,111,false);
   if(price&&viewTime<.97f)label(fmt("-%d",price),139,142-25*payment,21,alpha(white,ease((.97f-viewTime)*3)),1,86,true);
  }
  if(pray){
   p.film(v,viewTime);
   if(!cleanView){p.img("cutin",0,2,W,540);actionButton(get("SYS_05BTN_EVT_000"),810);}
  }else p.img(flips::Player_Drink.at(v=="soul-hold"?0:viewTime),0,2,960,540);
  if(v=="soul-hold"&&(story==Story::SilverSoul||story==Story::GoldSoul)&&viewTime<.40f)
   p.rect(0,0,W,H,alpha(black,1-ease((.25f+viewTime)/.65f)));
 }else if(startsWith(v,"key")||v=="seal-white"){
  backdropScene(0,c.actor);p.rect(0,0,W,H,rgb(9,1,16,180));
  int n=v=="keys"||v=="seal-white"?3:1;
  for(int i=0;i<n;++i){
   float x=480+(i-(n-1)*.5f)*176;
   p.center("soft",x,218,429,488,alpha(gold,.7f+.18f*sinf(viewTime*4)));
   p.pic(n==1?v:fmt("key%d",i),x,222+4*cosf(viewTime*3),260);
  }
  if(v=="seal-white")p.rect(0,0,W,H,alpha(white,ease(viewTime/1.5f)));
 }else if(startsWith(v,"T_PLAYER_")||v=="T_EVENT_030_030"){
  if(story==Story::SilverSoul||story==Story::GoldSoul){viewExplore();p.film(v,viewTime);}
  else{
   comic::Plate m=cleanView?comic::Plate{480,272,960,540}:comic::normal;
   p.rect(0,0,W,H,black);
   if(p.art.prepare(tag("T_EVENT_030_025")))p.center("T_EVENT_030_025",m.x,m.y,m.w,m.h);
   p.overlay.play(p.movies,tag(v),viewTime,false,m.x-m.w*.5f,m.y-m.h*.5f,m.w,m.h);
  }
  if(story==Story::End3&&c.duration==0)ghost(12,comic::palm,cueTime);
 }else if(v=="T_EVENT_010_090"){
  // This movie introduces the held 095 illustration. Keeping the last
  // drawing separate avoids restarting the same gesture for every line.
  p.rect(0,0,W,H,black);
  if(!cleanView&&(viewTime<length(v)||!p.art.prepare(tag("T_EVENT_000_095")))){
   constexpr auto m=comic::meet;
   p.overlay.play(p.movies,tag(v),viewTime,false,m.x-m.w*.5f,m.y-m.h*.5f,m.w,m.h,white);
  }else if(p.art.prepare(tag("T_EVENT_000_095")))p.img("T_EVENT_000_095",0,cleanView?2:comic::meetHoldTop,960,540);
 }else if(p.movies.find(tag(v))){
  if(framed&&startsWith(v,"T_PRERENDER_"))
   filmPlate(v,viewTime,v=="T_PRERENDER_TITLE"&&p.actor.clip==tag(v));
  else p.film(v,viewTime,startsWith(v,"T_SPECIALART_")||startsWith(v,"T_EVENT_"));
 }else if(p.art.bank.find(tag(v))){
  p.rect(0,0,W,H,black);
  if(!cleanView&&startsWith(v,"T_EVENT_")){
   comic::Plate m=comic::normal;
   if(v=="T_EVENT_000_120"){
    float age=opts.animation?ease(viewTime/comic::motionSeconds):.5f;
    m.y=mix(comic::fromY,comic::toY,age);
   }else if(v=="T_EVENT_040_050")m=comic::chains;
   else if(v=="T_EVENT_030_040"||v=="T_EVENT_030_050"||v=="T_EVENT_030_060")m=comic::paper;
   p.center(v,m.x,m.y,m.w,m.h);
  }else p.center(v,480,272,960,540);
  if(c.effect=="EVE_END09_SE_NOISE"&&!cleanView&&cueTime<1.f)
   noise(.26f*(1-ease(cueTime)));
 }else p.rect(0,0,W,H,black);
 if(cleanView){
  if(picture){
   string plate=fmt("T_SPECIALART_%03d",(int(story)-int(Story::Picture1))*10);
   if(p.art.prepare(tag(plate)))p.center(plate,480,272,960,540);
  }
  return;
 }
 if(framed){
  p.img("fontShade",0,comic::shadowTop,W,comic::shadowHeight);
  p.img("cutin",0,2,W,540);
  if(comicSkip())actionButton(get("SYS_05BTN_EVT_000"),810);
  if(v=="lust-tip"){
   p.rect(0,0,W,H,rgb(0,0,0,202));memoBox(15);return;
  }
 }
 if(viewTime<.18f&&opts.effects&&v!="seal-noise")p.rect(0,0,W,H,alpha(black,1-viewTime/.18f));
 if(!c.answers.empty()){
  if(v=="first")return;
  if(story==Story::Meet&&v=="T_EVENT_000_100"){
   if(current>0)subtitle(get(lines[current-1].text),-1,true,16);
   drawBothHands(get(c.answers[0]),get(c.answers[1]),sel);return;
  }
  if(!last){vector<string>a;for(const auto&key:c.answers)a.push_back(get(key));choices(a,sel);}
  guide(controlsText("PSV_CHOICE_GUIDE"));
  return;
 }
 if(c.duration>0){
  if(story==Story::DrinkTogether&&speakTime>0&&!saying.empty()){
   subtitle(saying,30,false,17);
  }
  return;
 }
 if(saying.empty()){if(!framed)p.pic("wait",891,471+3*sinf(time*4),18);return;}
 string s=fully?saying:saying.substr(0,dialogueEnd(textTimer));
 if(framed){
  if(c.text=="EVE_END02_045")subtitle(s,comic::letterY-3,fully,16,707,comic::letterX);
  else if(past||info||story==Story::ExitEpilogue||story==Story::ChallengeEpilogue||
          v=="pain"||v=="T_PRERENDER_PAINFUL"||c.text=="EVE_END10_010"){
   if(v!="pain"&&v!="black")p.img("shade",0,133,960,280,rgb(0,0,0,60));
   subtitle(s,c.text=="EVE_200_080"?comic::introY:comic::centerY+7.f,fully,16,660);
  }else{
   subtitle(s,v=="lust-soul"?comic::roomY-2:-1,fully,16,707);
  }
  return;
 }
 if(story==Story::End4&&v=="black"){subtitle(s,35,fully,16);return;}
 if(v=="wave"){subtitle(s,33,false,17);return;}
 if(afterMatchScene()||portrait||seated||v=="soul-hold"||v=="room-exit"){
  if(afterMatchScene()||v=="soul-hold")p.img("shade",0,121,960,-121,rgb(0,0,0,145));
  subtitle(s,29,fully,17);return;
 }
 if(picture){
  // The animated background is intentionally very dark. Show its original
  // full-colour gallery plate separately while the caption is being read.
  string plate=fmt("T_SPECIALART_%03d",(int(story)-int(Story::Picture1))*10);
  if(p.art.prepare(tag(plate)))p.center(plate,480,224,694,390);
  box(120,375,720,149);titleStrip(get(c.text.substr(0,c.text.size()-4)+"TITLE"),480,386,347,mint,21);
  p.paragraph(s,480,405,17,647,6,paper,1,1.08f,0,&saying);
 }else caption(s,startsWith(c.text,"SOULS_")?get(c.text.substr(0,c.text.size()-3)+"NAME"):get("SYS_MEMO_040_TITLE"),fully,394);
 if(t<4.2f||opts.autoText)label(opts.autoText?controlsText("PSV_AUTO_GUIDE"):controlsText("PSV_STORY_GUIDE"),932,15,15,muted,2,867);
}
void Game::startEnding(int id){
 ending=id;challengeEpilogue=false;prevEndings=profile.endings;profile.endings|=1<<id;
 profile.award(trophyEnd[id]);mergeProgress();
 saved.current.profile=profile;
 if(id==10){
  // Continuing a finished challenge should replay the last match, not its ending.
  saved.current.run.round=99;saved.current.run.wins=98;
  saved.current.checkpoint=BeforeDuel;
 }
 if(id==0||id==5||id==4){
  saved.current.run.candles=profile.stats().lives;
  saved.current.checkpoint=BeforeDuel;
 }
 endingSaved=save();setScreen(Screen::Ending,1.f);sel=ending>=9?0:1;cueTime=0;
 endFocus[0]=endFocus[1]=0;endAction=-1.f;
 p.art.prepare(tag(fmt("T_ENDING_%03d",ending*10)));
 string key=fmt("END_%03d_VOICE",id*10);
 sound.music(id==9||id==10?"bgm210":id==2||id==8?"bgm160":"bgm200");
 speak(key);started=false;
}
void Game::finishEnding(){
 if(sel==0||ending>=9){title();return;}
 if(ending==0){
  confirm(run.challenge?Prompt::Challenge:Prompt::Overwrite);return;
 }
 resume(true);
}
void Game::updateEnding(const Input&in){
 if(t<.5f)return;
 if(!started){
  if(in.hit(Ok|Start|Back)||in.tx>=0||t>max(4.f,speakLength+1)){
   if(ending==10&&!challengeEpilogue){play(Story::ChallengeEpilogue);return;}
   started=true;t=.5f;cueTime=0;saveInd=0;
  }
  return;
 }
 cueTime+=dt;
 if(endAction>=0){
  endAction+=dt;
  if(endAction>=1.30f||in.hit(Ok|Back|Start)||in.tx>=0){
   endAction=-1.f;finishEnding();
  }
  return;
 }
 if(in.hit(Back)){title();return;}
 if(!tickExperience(in,true))return;
 if(in.tap(619,127,52,54)||in.hit(Tri)){instructions(6);sub=99;return;}
 if(ending==0&&in.hit(Square)){resume(true);return;}
 int old=sel;
 bool choose=ending>=9?(in.hit(Ok|Start)||in.tap(0,320,252,224)):handInput(in,354,463,224,252);
 if(ending>=9)sel=0;
 for(int i=0;i<2;++i)endFocus[i]=clamp(endFocus[i]+(sel==i?dt:-dt)/choice::focus,0.f,1.f);
 if(old!=sel)focusTime=0;
 if(choose){
  sound.se("ClickHand");
  if(opts.animation)endAction=0;
  else finishEnding();
 }
}
void Game::drawEnding(){
 namespace l=panelLayout;
 string illustration=fmt("T_ENDING_%03d",ending*10);
 if(!p.art.prepare(tag(illustration)))return;
 if(cleanView){p.pic(illustration,480,272,540);return;}
 if(started){
  drawExperience(true);
  if(endingReadyAge()<0)return;
  if(endAction>=0)p.rect(0,0,W,H,alpha(black,ease((endAction-.15f)/choice::growthOut)));
  string next=ending>=9?"":ending==0?get("SYS_05BTN_TTL_000"):get("SYS_05BTN_END_020");
  drawBothHands(get("SYS_05BTN_END_000"),next,ending>=9?0:sel);
  if(ending==0&&endAction<0&&endingReadyAge()>4.f)
   label(keyName(Square)+"  "+get("SYS_05BTN_END_010"),480,451,16,white,1,277);
  return;
 }
 bool wide=ending>=9;
 auto* image=p.art.get(tag(illustration));if(!image)return;
 if(wide){
  // ScaleToFill first, then apply the ShowEnding zoom about its UV centre.
  const float scale=max(l::fullW/image->w,l::fullH/image->h)*(ending==9?l::toastZoom:1.f);
  const float iw=l::fullW/scale,ih=l::fullH/scale;
  const float cx=ending==9?l::toastCenterX:.5f,cy=ending==9?l::toastCenterY:.5f;
  gpu::quad(*image,l::fullX-l::fullW*.5f,l::fullY-l::fullH*.5f,l::fullW,l::fullH,
            white,0,image->w*cx-iw*.5f,image->h*cy-ih*.5f,iw,ih);
  p.rect(l::voiceL,l::voiceY,l::voiceW,l::voiceH,alpha(black,l::voiceAlpha));
  p.rect(l::bandX,l::bandY,l::bandW,l::bandH,black);
 }else{
  const float h=min(l::imageH,l::imageW*image->h/image->w);
  p.pic(illustration,480,l::imageY,h);
 }
 p.img("cutin",0,2,W,540);
 string type=ending==2?"END_HEADING_TRUE_Q":ending==8?"END_HEADING_TRUE":wide?"END_HEADING_HAPPY":"END_HEADING_BAD";
 menuHeading(get(type));
 label(get(fmt("END_%03d_VOICE",ending*10)),wide?l::voiceCX:480.f,
       wide?l::voiceCY-6.5f:l::voiceTop+5.5f,16,white,1,786);
 p.title.draw(endName(ending),480,l::nameCY-.5f*l::nameSize+.15f,l::nameSize,
              l::nameInk,1,l::nameW,.985f,0,0,l::nameSpace);
}
}
