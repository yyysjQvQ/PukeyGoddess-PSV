#pragma once
#include <filesystem>
#include <fstream>
#include <share.h>
#include <thread>
#include <chrono>
namespace pg{
static int recoveryTest(Game&g){
 namespace fs=std::filesystem;
 const string root=fmt("build/testsave/session-%llu",(unsigned long long)micros());
 if(!fs::create_directories(root))return 60;
 int failed=0;
 auto check=[&](bool ok,const char*what){
  log("Recovery %s %s",ok?"PASS":"FAIL",what);failed+=!ok;
 };
 auto key=[&](u32 button){
  Input i;i.pressed=i.held=button;
  g.step(i,.08f);
 };
 auto restore=[&](){
  g.saved=Save{};g.disk.read(g.saved);g.live=g.saved.current;
  g.setScreen(Screen::Notice,0);g.title();
 };
 g.disk.enabled=true;
 g.disk.directory=root+"/erase-";
 auto a=g.disk.filename(0),b=g.disk.filename(1);
 std::ofstream(a,std::ios::binary)<<"broken A";std::ofstream(b,std::ios::binary)<<"broken B";
 restore();
 check(g.disk.blocked()&&g.tipTime>0&&!g.tip.empty(),"tell the player progress is protected at the title");
 g.menu=0;key(Ok);
 check(g.screen==Screen::Title&&g.tipTime>0,"no new run over unreadable files");
 g.setScreen(Screen::Title,0);g.overlay(Layer::Settings);key(Back);
 check(!g.disk.pending()&&fs::file_size(a)==8&&fs::file_size(b)==8,"closing settings never repairs a broken pair with default data");
 // An explicit, confirmed reset is the only way out for a broken pair.
 g.overlay(Layer::Settings,19);key(Ok);key(Left);key(Ok);
 Save after;
 check(!g.disk.blocked()&&g.disk.read(after)&&!after.hasRun(false)&&!after.hasRun(true),"explicit reset after two corrupt files");
 g.disk.close();g.disk.directory=root+"/lost-";
 restore();g.live=Record{};g.profile.coins=729;g.profile.award(17);g.checkpoint(InBar);
 check(g.disk.close(),"initial campaign persisted");
 std::ofstream(g.disk.filename(0))<<"x";std::ofstream(g.disk.filename(1))<<"y";
 restore();
 check(g.menu==1&&g.saved.current.profile.coins==729&&g.profile.trophy(17)&&g.tipTime>0,"recovery notice with a working Continue");
 g.confirm(Prompt::Reset);g.acceptPrompt();g.disk.close();
 std::ofstream(g.disk.filename(0))<<"x";std::ofstream(g.disk.filename(1))<<"y";
 restore();
 check(!g.saved.hasRun(false)&&!g.profile.trophy(17),"all copies obey explicit erase");
 g.disk.close();g.disk.directory=root+"/readonly-";
 restore();g.profile.coins=884;g.checkpoint(InBar);g.disk.close();
 // The very next save cannot be opened, e.g. the card went read-only.
 fs::create_directory(g.disk.filename(0));
 g.confirm(Prompt::Reset);g.acceptPrompt();g.disk.close();
 check(g.saved.hasRun(false)&&g.saved.current.profile.coins==884&&g.tip!=g.get("PSV_CLEARED"),"a failed erase keeps the working copy and never reports success");
 restore();g.menu=0;key(Ok);
 check(g.screen==Screen::Title&&g.layer==Layer::None&&g.saved.current.profile.coins==884,"I/O blocked launch cannot overwrite a valid campaign");
 // Exercise the real frame poll and two game checkpoints, with a lock
 // that outlasts the old 152 ms budget. No manual save or quit can rescue it.
 g.disk.close();g.disk.directory=root+"/auto-";restore();
 g.profile.coins=101;g.saved.other.run.challenge=1;g.saved.other.checkpoint=BeforeDuel;
 g.saved.other.profile.coins=452;g.checkpoint(InBar);
 check(g.disk.finish(g.saved)&&g.saved.writes==1,"seed automatic save");
 FILE* busy=_fsopen(g.disk.filename(0).c_str(),"wb",_SH_DENYRW);
 if(!busy)return 61;
 g.profile.coins=102;g.checkpoint(BeforeDuel);
 g.profile.coins=103;g.checkpoint(InBar);
 check(!g.disk.confirmed()&&g.disk.pending()&&g.saved.writes==3,"pending save is not confirmed");
 for(int i=0;i<20;i++){key(0);std::this_thread::sleep_for(std::chrono::milliseconds(16));}
 fclose(busy);
 for(int i=0;g.disk.pending()&&i<160;i++){key(0);std::this_thread::sleep_for(std::chrono::milliseconds(16));}
 key(0);
 Storage fresh;fresh.directory=g.disk.directory;
 check(!g.disk.pending()&&g.disk.confirmed()&&!g.saveTip&&fresh.read(after)&&after.writes==3&&
       after.current.profile.coins==103&&after.current.checkpoint==InBar&&
       after.hasRun(true)&&after.other.profile.coins==452,
       "two automatic saves survived 320 ms contention without another input");
 // A live I/O error is different from a state that cannot be serialized.
 // Force it after startup so normal read protection doesn't mask it.
 g.disk.close();g.disk.directory=root+"/busy-";restore();
 g.profile.coins=981;g.checkpoint(InBar);g.disk.close();
 fs::create_directory(g.disk.filename(0));
 g.profile.coins=982;g.checkpoint(InBar);
 check(!g.disk.read(after),"unwritable alternate slot reached the worker");
 key(0);
 check(g.tip==g.get("PSV_SAVE_ACCESS")&&g.tipTime>0&&!g.saveInd&&!g.disk.pending()&&g.saved.writes==1,
       "access error is not a space warning or a successful save");
 check(g.disk.failure.slot&&g.disk.failure.stage&&g.disk.failure.code!=0,"photo contains a concrete I/O return code");
 fs::remove(g.disk.filename(0));
 check(g.save()&&g.disk.close()&&g.disk.read(after)&&after.current.profile.coins==982,
       "new input can save a current checkpoint after the fault clears");
 g.saved.current.run.visit.pitch=91;
 bool accepted=g.save();g.setScreen(Screen::Explore,0);
 check(!accepted&&g.tip==g.get("PSV_SAVE_STATE")&&g.tipTime>0&&!g.saveInd&&!g.disk.pending(),
       "invalid data is reported across a screen change without opening a file");
 g.saved.current.run.visit.pitch=0;
 check(g.disk.read(after)&&after.current.profile.coins==982&&after.writes==2,"failed validation kept the latest committed slot");
 g.notify(g.get("SYS_BAR_SEARCHSTART"));
 check(g.tip==g.get("PSV_SAVE_STATE")&&g.tipTime>0,"a simultaneous gameplay notice cannot mask an error");
 g.setScreen(Screen::Title,0);g.confirm(Prompt::Quit);
 auto stopFile=g.disk.filename(1);
 auto backup=stopFile+".backup";
 fs::rename(stopFile,backup);fs::create_directory(stopFile);
 g.acceptPrompt();
 check(!g.leaving&&g.layer==Layer::Confirm&&g.prompt==Prompt::Unsaved&&g.option==1&&
       g.tip==g.get("PSV_SAVE_ACCESS")&&!g.disk.pending()&&g.saved.writes==2,
       "failed final write defaults to staying in game and leaves a visible reason");
 key(Ok);
 check(g.running&&!g.leaving&&g.layer==Layer::None,"confirming the default does not quit without saving");
 fs::remove(stopFile);fs::rename(backup,stopFile);
 g.confirm(Prompt::Quit);g.acceptPrompt();
 check(g.leaving&&g.disk.read(after)&&after.writes==3&&after.current.profile.coins==982&&g.tipTime<=0,
       "successful retry dismisses the error and quits only after verified save");
 g.leaving=false;
 g.saved.current.run.visit.pitch=91;
 g.confirm(Prompt::Quit);g.acceptPrompt();
 key(Left);key(Ok);
 check(g.leaving&&g.disk.read(after)&&after.writes==3&&after.current.profile.coins==982,
       "explicit exit remains possible on a persistent error without replacing the good checkpoint");
 g.leaving=false;
 g.disk.enabled=false;
 for(const auto& item:fs::directory_iterator(root))fs::remove(item.path());
 fs::remove(root);
 return failed;
}
}
