// Real files, one new directory per run. This test never selects a player directory.
#include "store.hpp"
#include <chrono>
#include <filesystem>
#include <thread>
#include <fstream>
#include <share.h>
namespace fs=std::filesystem;
using namespace pg;
static int fails=0;
constexpr auto writes=fs::perms::owner_write|fs::perms::group_write|fs::perms::others_write;
static void protect(const string& path,bool on){
 fs::permissions(path,writes,on?fs::perm_options::remove:fs::perm_options::add);
 if(((fs::status(path).permissions()&writes)==fs::perms::none)!=on)throw std::runtime_error("Permission setting was not applied");
}
static void check(bool ok,const char* what){
 printf("Storage %s %s\n",ok?"PASS":"FAIL",what);if(!ok)++fails;
}
static string bytes(const string&name){
 std::ifstream f(name,std::ios::binary);
 return string(std::istreambuf_iterator<char>(f),{});
}
static void failure(const Storage& d,const char* expected){
 check(!strcmp(d.errorKey(),expected),expected);
}
int main(){
 fs::path root=fs::current_path()/"build"/"testsave"/("media-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 if(!fs::create_directories(root))return 99;
 Storage db;db.directory=root.string()+"/";Save s,v;
 s.current.checkpoint=InBar;s.current.profile.coins=111;
 s.other.checkpoint=BeforeDuel;s.other.run.challenge=1;s.other.run.round=6;
 s.current.profile.award(17);s.shareUnlocks();
 printf("Storage host_free_bytes=%llu journal_bytes=%zu\n",(unsigned long long)fs::space(root).available,16+sizeof(Save));
 check(db.write(s)&&s.writes==1,"first synchronous save");
 s.current.profile.coins=222;
 check(db.request(s)&&db.read(v)&&v.current.profile.coins==222&&v.writes==2,"worker online");
 auto a=db.filename(0),b=db.filename(1),c=db.recoveryPath();
 const auto bytesA=bytes(a),bytesB=bytes(b),copy=bytes(c);
 check(bytesA.size()==832&&bytesB.size()==832&&bytesA==copy,"two files and mirror");
 {
  FILE* lock=_fsopen(b.c_str(),"rb",_SH_DENYRW);if(!lock)return 98;
  s.current.profile.coins=333;
  const auto begin=std::chrono::steady_clock::now();
  bool fifo=db.request(s);
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  fclose(lock);
  bool ok=db.close();long long wall=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-begin).count();
  printf("Storage lock=30ms worker=%d wait=%lldms durable=%d\n",fifo,wall,ok);
  bool exists=db.read(v);
  check(fifo&&ok&&exists&&v.writes==3&&v.current.profile.coins==333&&bytes(a)==bytesA&&bytes(b)==bytes(c),"briefly busy alternate slot eventually committed the queued checkpoint");
  if(!ok){s=v;s.current.profile.coins=333;if(!db.write(s))return 94;}
  if(s.writes!=3||db.lastGood!=1||bytes(a)!=bytesA||bytes(b)!=bytes(c))return 93;
 }
 {
  const auto good=bytes(b),mirror=bytes(c);
  protect(a,true);
  s.current.profile.coins=444;
  bool queued=db.request(s);bool settled=db.read(v);bool ok=db.poll(s);
  protect(a,false);
  check(queued&&!settled&&!ok&&s.writes==3&&bytes(a)==bytesA&&bytes(b)==good&&bytes(c)==mirror,"read-only slot failure preserved both inputs and the verified recovery copy");
  failure(db,"PSV_SAVE_ACCESS");
  check(db.request(s)&&db.close()&&db.read(v)&&v.current.profile.coins==444&&v.writes==4,"resume after access restored");
 }
 {
  const auto before=bytes(c);
  protect(c,true);
  s.current.profile.coins=555;bool ok=db.request(s)&&db.close();
  protect(c,false);
  check(ok&&bytes(c)==before&&db.read(v)&&v.writes==5&&v.current.profile.coins==555,"an unavailable mirror does not invalidate a verified main save");
  s.current.profile.coins=666;
  check(db.request(s)&&db.close()&&bytes(a)==bytes(c),"mirror recovers on next commit");
 }
 {
  auto last=bytes(a);auto previous=bytes(b);auto recover=bytes(c);
  s.current.run.visit.pitch=120;
  check(!db.request(s)&&s.writes==6&&!db.pending()&&bytes(a)==last&&bytes(b)==previous&&bytes(c)==recover,"invalid game state cannot touch the journal");
  failure(db,"PSV_SAVE_STATE");s.current.run.visit.pitch=0;
 }
 {
  std::ofstream(b,std::ios::binary|std::ios::app)<<"unexpected suffix";
  s.current.profile.coins=777;
  check(db.write(s)&&bytes(b).size()==832&&bytes(b)==bytes(c)&&bytes(a).size()==832,"rewrite a rejected longer target without a stale tail");
  check(db.read(v)&&v.writes==7&&v.current.profile.coins==777&&v.other.run.round==6&&v.other.profile.trophy(17),"all committed data survived restart");
 }
 {
  Storage startup;startup.directory=db.directory;
  FILE* lock=_fsopen(b.c_str(),"rb",_SH_DENYRW);if(!lock)return 92;
  std::thread release([lock](){
   std::this_thread::sleep_for(std::chrono::milliseconds(30));fclose(lock);
  });
  Save boot;bool found=startup.read(boot);release.join();
  check(found&&startup.status==JournalStatus::Normal&&boot.writes==7&&boot.current.profile.coins==777,
        "a short read lock at startup does not hide the latest checkpoint");
  const auto savedA=bytes(a),savedB=bytes(b),savedC=bytes(c);
  lock=_fsopen(b.c_str(),"rb",_SH_DENYRW);if(!lock)return 91;
  found=startup.read(boot);
  bool protectedFiles=found&&startup.status==JournalStatus::Protected&&boot.writes==6&&!startup.request(boot)&&!startup.eraseProgress(boot);
  fclose(lock);
  check(protectedFiles&&bytes(a)==savedA&&bytes(b)==savedB&&bytes(c)==savedC,
        "a permanent read lock at startup keeps every file protected");
 }
 // Only these three files were created in this uniquely named directory.
 fs::remove(a);fs::remove(b);fs::remove(c);fs::remove(root);
 printf("Storage test failures=%d\n",fails);
 return fails?1:0;
}
