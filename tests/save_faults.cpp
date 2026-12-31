// Link the regular Storage worker with an injected journal sink. All good
// writes use the real I/O backend. Only disposable test slots are touched.
#include "store.hpp"
#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <share.h>
#include <thread>
namespace fs=std::filesystem;
using namespace pg;
namespace {
enum class Mode{Normal,Full,Access,Handles,Partial,Damage,LockRead,Mirror,Replace,ReplaceVerify,Missing,Return,Future,ReadOnly,BusyMirror,NewDevice,StaleSeek,StaleWrite,ReadMissing};
Mode mode=Mode::Normal;
int attempts=0,copies=0;
std::thread unlock;
string watched,otherData;
FILE* held=nullptr;
void replaceWith(const string& path,const string& data){
 assert(data.size()==832&&writeFileExact(path,data.data(),u32(data.size())));
}
string bytes(const string& path){
 std::ifstream stream(path,std::ios::binary);
 return string(std::istreambuf_iterator<char>(stream),{});
}
}
namespace pg::saveio {
// Compiled by tools/check_storage.ps1 with the production writer exported
// under this additional name. No injection code is linked into a VPK.
bool writeRealJournal(const string&,const void*,u32,FileFault&);
bool writeJournal(const string& path,const void* ptr,u32 n,FileFault& out){
 assert(n==832);
 if(path.find("progress-rescue.dat")!=string::npos){
  ++copies;
  if(mode==Mode::Mirror){out={"open",int(0x8001001cu),0};return false;}
  return writeRealJournal(path,ptr,n,out);
 }
 ++attempts;
 switch(mode){
 case Mode::StaleSeek:case Mode::StaleWrite:
  if(attempts<=5){
   if(attempts==1&&!fs::exists(path)){
    std::ofstream empty(path,std::ios::binary);assert(empty.good());
   }
   out={mode==Mode::StaleSeek?"length":"write",int(0x80010009u),0};
   return false;
  }
  return writeRealJournal(path,ptr,n,out);
 case Mode::ReadMissing:{
  if(!writeRealJournal(path,ptr,n,out))return false;
  fs::rename(path,path+".offline");
  unlock=std::thread([path](){
   std::this_thread::sleep_for(std::chrono::milliseconds(400));fs::rename(path+".offline",path);
  });
  return true;
 }
 case Mode::ReadOnly:out={"open",int(0x8001001eu),0};return false;
 case Mode::Replace:case Mode::Future:case Mode::Missing:case Mode::Return:
 case Mode::BusyMirror:case Mode::NewDevice:{
  if(attempts==1){
   if(mode==Mode::Return||mode==Mode::Missing){
    assert(fs::remove(watched));
    if(mode==Mode::Return)unlock=std::thread([](){
     std::this_thread::sleep_for(std::chrono::milliseconds(300));replaceWith(watched,otherData);
    });
   }else if(mode==Mode::BusyMirror){
    held=_fsopen(watched.c_str(),"rb",_SH_DENYRW);assert(held);
   }else replaceWith(watched,otherData);
   out={"open",int(0x80010013u),0};return false;
  }
  return writeRealJournal(path,ptr,n,out);
 }
 case Mode::ReplaceVerify:
  replaceWith(path,otherData);return true;
 case Mode::Full:out={"write",int(0x8001001cu),0};return false;
 case Mode::Access:out={"open",int(0x8001000du),0};return false;
 case Mode::Handles:out={"open",int(0x80010018u),0};return false;
 case Mode::Partial:
  assert(writeFileExact(path,ptr,249));out={"write",int(0x80010005u),249};return false;
 case Mode::Damage:{
  Bytes bad(static_cast<const u8*>(ptr),static_cast<const u8*>(ptr)+n);
  bad[125]^=1;return writeRealJournal(path,bad.data(),n,out);
 }
 case Mode::LockRead:{
  if(!writeRealJournal(path,ptr,n,out))return false;
  FILE* lock=_fsopen(path.c_str(),"rb",_SH_DENYRW);assert(lock&&!unlock.joinable());
  unlock=std::thread([lock](){
   std::this_thread::sleep_for(std::chrono::milliseconds(900));fclose(lock);
  });
  return true;
 }
 default:return writeRealJournal(path,ptr,n,out);
 }
}
}
int main(){
 fs::path home=fs::current_path()/"build"/"testsave"/("faults-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 if(!fs::create_directories(home))return 89;
 Storage db;db.directory=home.string()+"/";Save s,v;
 s.current.checkpoint=BeforeDuel;s.current.profile.coins=410;s.current.profile.award(3);
 s.other.run.challenge=1;s.other.checkpoint=InBar;s.other.run.round=77;s.shareUnlocks();
 assert(db.write(s));
 s.current.profile.coins=411;assert(db.write(s));
 auto a=db.filename(0),b=db.filename(1),c=db.recoveryPath();
 assert(s.writes==2&&db.lastGood==0);
 auto stable=bytes(a),mirror=bytes(c);
 assert(stable.size()==832&&stable==mirror);
 auto reject=[&](Mode how,SaveIssue issue,const char* key,int tries){
  mode=how;attempts=copies=0;s.current.profile.coins=500;
  assert(db.request(s)&&!db.read(v)&&!db.confirmed());
  assert(!db.poll(s)&&!db.pending()&&s.writes==2&&!db.confirmed());
  assert(db.issue==issue&&!strcmp(key,db.errorKey()));
  assert(db.failure.slot&&!strcmp(db.failure.slot,"b")&&db.failure.stage&&db.failure.attempts>=1);
  if(how==Mode::Access)assert(u32(db.failure.code)==0x8001000du&&db.failure.attempts==7);
  if(how==Mode::Full)assert(u32(db.failure.code)==0x8001001cu&&db.failure.attempts==1);
  assert(attempts==tries&&!copies&&bytes(a)==stable&&bytes(c)==mirror);
  Storage reload;reload.directory=db.directory;
  assert(reload.read(v)&&v.writes==2&&v.current.profile.coins==411&&v.other.run.round==77&&v.other.profile.trophy(3));
  assert(reload.lastGood==0&&!reload.blocked());
  printf("Journal fault PASS %s attempts=%d old=2 copies=%d\n",key,attempts,copies);
 };
 reject(Mode::Full,SaveIssue::Full,"PSV_SAVE_FULL",1);
 reject(Mode::Access,SaveIssue::Access,"PSV_SAVE_ACCESS",7);
 reject(Mode::ReadOnly,SaveIssue::Access,"PSV_SAVE_ACCESS",4);
 reject(Mode::Handles,SaveIssue::Write,"PSV_SAVE_ERROR",7);
 reject(Mode::Partial,SaveIssue::Write,"PSV_SAVE_ERROR",4);
 assert(bytes(b).size()==249);
 reject(Mode::Damage,SaveIssue::Verify,"PSV_SAVE_VERIFY",1);
 assert(bytes(b).size()==832);
 mode=Mode::LockRead;attempts=copies=0;
 assert(db.request(s)&&db.finish(s));
 unlock.join();
 assert(!db.failure.slot&&attempts==1&&copies==1&&db.confirmed()&&s.writes==3&&bytes(a)==stable&&bytes(b)==bytes(c));
 assert(db.read(v)&&v.current.profile.coins==500&&v.other.run.round==77);
 printf("Journal fault PASS temporary readback lock, no duplicate primary write\n");
 mode=Mode::Mirror;attempts=copies=0;
 auto good=bytes(c);
 s.current.profile.coins=555;
 assert(db.request(s)&&db.finish(s)&&db.confirmed()&&s.writes==4&&db.lastGood==0);
 assert(attempts==1&&copies==1&&db.issue==SaveIssue::None&&bytes(c)==good);
 assert(db.read(v)&&v.writes==4&&v.current.profile.coins==555);
 printf("Journal fault PASS mirror full, primary remains verified\n");
 mode=Mode::Normal;
 s.current.profile.coins=601;
 assert(db.request(s)&&db.finish(s)&&db.read(v)&&v.writes==5&&v.current.profile.coins==601&&bytes(b)==bytes(c));
 assert(v.other.run.round==77&&v.other.profile.trophy(3));
 printf("Journal fault PASS resume, both campaigns, awards and mirror\n");
 // Every replacement and lock below is in this uniquely named scratch directory.
 auto prev=bytes(a),active=bytes(b),copy=bytes(c);
 string changed=active;
 Save different=s;different.current.profile.coins=777;
 memcpy(&changed[16],&different,sizeof(different));
 u32 hash=checksum(&different,sizeof(different));
 memcpy(&changed[12],&hash,sizeof(hash));
 assert(changed!=active);
 auto protect=[&](Mode how,const char* why,const string& target,string data){
  mode=how;watched=target;otherData=data;attempts=copies=0;
  Storage test;test.directory=db.directory;Save live;
  assert(test.read(live)&&live.writes==5&&live.current.profile.coins==601);
  live.current.profile.coins=702;assert(test.request(live));
  assert(!test.finish(live)&&!test.confirmed()&&!test.pending()&&live.writes==5);
  assert(test.issue==SaveIssue::Changed&&test.blocked()&&attempts==1&&!copies);
  assert(!strcmp(test.failure.stage,"changed")&&!strcmp(test.errorKey(),"PSV_SAVE_BLOCKED"));
  assert(!test.request(live)&&!test.write(live)&&!test.eraseProgress(live));
  assert(bytes(c)==copy&&bytes(a)==(target==a?data:prev)&&bytes(b)==(target==b?data:active));
  replaceWith(target,target==a?prev:active);
  printf("Journal guard PASS %s\n",why);
 };
 protect(Mode::Replace,"same sequence but different player data",b,changed);
 string future=prev;future[4]=6;
 protect(Mode::Future,"newer format on inactive slot",a,future);
 protect(Mode::Missing,"active slot missing throughout retry",b,"");
 protect(Mode::ReplaceVerify,"replacement while verifying",a,changed);
 {
  mode=Mode::NewDevice;attempts=copies=0;
  Storage test;test.directory=db.directory+"new-";Save fresh;
  watched=test.filename(0);otherData=changed;
  assert(test.request(fresh)&&!test.finish(fresh)&&test.blocked()&&fresh.writes==0);
  assert(bytes(watched)==changed&&!fs::exists(test.filename(1))&&!fs::exists(test.recoveryPath()));
  assert(attempts==1&&!copies&&fs::remove(watched));
  printf("Journal guard PASS unexpected profile on first save\n");
 }
 mode=Mode::Return;attempts=copies=0;watched=b;otherData=active;
 s.current.profile.coins=703;
 assert(db.request(s)&&db.finish(s)&&db.confirmed());unlock.join();
 assert(attempts==2&&copies==1&&bytes(b)==active&&bytes(a)==bytes(c));
 assert(db.read(v)&&v.current.profile.coins==703&&v.writes==6);
 printf("Journal guard PASS original reappeared intact\n");
 mode=Mode::BusyMirror;attempts=copies=0;watched=c;
 auto locked=bytes(c);s.current.profile.coins=704;
 bool completed=db.request(s)&&db.finish(s);assert(held);fclose(held);
 assert(completed&&db.confirmed()&&s.writes==7&&bytes(c)==locked);
 assert(db.read(v)&&v.current.profile.coins==704&&v.other.run.round==77);
 printf("Journal guard PASS optional mirror unavailable during primary recovery\n");
 for(auto how:{Mode::StaleSeek,Mode::StaleWrite,Mode::ReadMissing}){
  mode=how;attempts=copies=0;
  auto seq=s.writes;s.current.profile.coins++;
  const auto original=bytes(db.filename(db.lastGood));
  bool accepted=db.request(s)&&db.finish(s);
  if(unlock.joinable())unlock.join();
  assert(accepted&&db.confirmed()&&s.writes==seq+1);
  assert(attempts==(how==Mode::ReadMissing?1:6)&&copies==1);
  assert(bytes(db.filename(db.lastGood))==bytes(c)&&bytes(db.filename(1-db.lastGood))==original);
  assert(db.read(v)&&v.current.profile.coins==s.current.profile.coins&&v.other.run.round==77);
  printf("Journal wake PASS %s primary_calls=%d seq=%u\n",
     how==Mode::ReadMissing?"missing-readback":how==Mode::StaleSeek?"badfd-length":"badfd-write",attempts,v.writes);
 }
 {
  mode=Mode::StaleSeek;attempts=copies=0;
  Storage test;test.directory=db.directory+"first-";Save first;
  first.current.checkpoint=BeforeDuel;first.current.profile.coins=988;
  assert(test.request(first)&&test.finish(first)&&first.writes==1&&attempts==6&&copies==1);
  assert(test.read(v)&&v.current.profile.coins==988&&bytes(test.filename(1))==bytes(test.recoveryPath()));
  fs::remove(test.filename(1));fs::remove(test.recoveryPath());
  printf("Journal wake PASS descriptor lost after first creation, empty target recovered\n");
 }
 fs::remove(a);fs::remove(b);fs::remove(c);fs::remove(home);
 return 0;
}
