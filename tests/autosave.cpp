// Real isolated Windows directories. No user save file or device is accessed.
#include "store.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <iterator>
#include <thread>
#include <share.h>
#include <fstream>
namespace fs=std::filesystem;
using namespace pg;
using Clock=std::chrono::steady_clock;
using ms=std::chrono::milliseconds;
static string blob(const string& p){
 std::ifstream f(p,std::ios::binary);
 return string(std::istreambuf_iterator<char>(f),{});
}
int main(int argc,char**argv){
 const fs::path home=fs::current_path()/"build"/"testsave"/("autosave-"+std::to_string(Clock::now().time_since_epoch().count()));
 if(!fs::create_directories(home))return 93;
 if(argc<2)return 94;
 int lost=0;
 for(int k=1;k<argc;k++){
  const int block=atoi(argv[k]);const bool two=block<0;
  auto delay=ms(std::abs(block));
  Storage db;db.directory=home.string()+"/"+std::to_string(k)+"-";
  Save s{},v{};
  s.current.checkpoint=InBar;s.current.profile.coins=18;
  s.other.checkpoint=BeforeDuel;s.other.run.challenge=1;s.other.run.round=77;s.shareUnlocks();
  assert(db.write(s));s.current.profile.coins=51;assert(db.write(s));
  auto a=db.filename(0),b=db.filename(1);const auto safe=blob(a),old=blob(b);
  assert(safe.size()==832&&old.size()==832&&s.writes==2);
  FILE *lock=_fsopen(b.c_str(),"rb",_SH_DENYRW);assert(lock);
  const auto start=Clock::now();
  std::thread release([lock,start,delay](){std::this_thread::sleep_until(start+delay);fclose(lock);});
  int failed=0,enqueued=0;long long stop=-1;
  s.current.checkpoint=BeforeDuel;s.current.profile.coins=73;
  enqueued+=db.request(s);
  if(two){s.current.checkpoint=InBar;s.current.profile.coins=91;enqueued+=db.request(s);}
  const int want=two?91:73;
  // Simulate the game's per-frame poll with no further checkpoint or quit request.
  for(int n=0;n<420;n++){
   if(!db.poll(s))failed++;
   if(!db.pending()&&stop<0)stop=std::chrono::duration_cast<ms>(Clock::now()-start).count();
   if(Clock::now()-start>delay+ms(40)&&!db.pending())break;
   std::this_thread::sleep_for(ms(16));
  }
  release.join();
  bool closed=db.close();
  Storage fresh;fresh.directory=db.directory;
  assert(fresh.read(v)&&v.other.run.round==77&&v.other.run.challenge==1);
  if(delay>=ms(2100)){
   // The deadline expired. Opening a fresh reader must recover the
   // previous commit, not a queued value or a partially written slot.
   assert(closed&&failed==1&&!db.confirmed()&&!db.blocked()&&s.writes==2);
   assert(v.current.profile.coins==51&&v.writes==2&&blob(a)==safe&&blob(b)==old);
   assert(db.issue==SaveIssue::Access&&db.failure.attempts==7);
   assert(!strcmp(db.failure.stage,"recheck")&&db.failure.code!=0);
   // The next ordinary checkpoint saves the in-memory state when the
   // lock has cleared. It must not skip the sequence or the other mode.
   assert(db.request(s)&&db.finish(s)&&db.confirmed()&&s.writes==3);
   assert(fresh.read(v)&&v.current.profile.coins==want&&v.other.run.round==77);
   assert(v.writes==3&&blob(a)==safe&&blob(b)==blob(fresh.recoveryPath()));
   printf("AUTOSAVE timeout PASS blocked_ms=%d requested=%d prior_seq=2 next_seq=%u latest=%d\n",
          int(delay.count()),1+int(two),v.writes,v.current.profile.coins);
  }else{
   bool ok=closed&&v.current.profile.coins==want;
   if(ok){
    assert(!failed&&enqueued==1+int(two)&&stop>=0&&db.confirmed());
    assert(v.writes==u32(3+int(two))&&v.current.checkpoint==(two?InBar:BeforeDuel));
    assert(blob(fresh.recoveryPath())==blob(fresh.filename(fresh.lastGood)));
   }
   if(!ok){assert(safe==blob(a)&&old==blob(b));lost++;}
   printf("AUTOSAVE blocked_ms=%d requested=%d accepted=%d poll_errors=%d drained_ms=%lld wanted_coins=%d read_coins=%d seq=%u latest=%s\n",
       int(delay.count()),1+int(two),enqueued,failed,stop,want,v.current.profile.coins,v.writes,ok?"YES":"NO");fflush(stdout);
  }
  for(auto suffix:{"progress-a.dat","progress-b.dat","progress-rescue.dat"}){
   auto p=fs::path(db.directory+suffix);if(p.parent_path()!=home)return 97;
   if(fs::is_regular_file(p))fs::remove(p);
  }
 }
 assert(fs::is_empty(home));fs::remove(home);
 printf("AUTOSAVE result total=%d missing_latest=%d\n",argc-1,lost);
 return lost?7:0;
}
