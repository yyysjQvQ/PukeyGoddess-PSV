#pragma once
// Only the transitions test links these wrappers. Match a test-only name,
// never a normal game path. All non-injected operations use the Vita SDK.
#if defined(__vita__) && defined(PGST_TRANSITIONS)
#include <atomic>
#include <vitasdk.h>
namespace pg::auto_test {
enum Fault {None,Open,Write,Verify};
static std::atomic<int> fault{None},tracked{-1},remaining{0},affected{0},writes{0};
static int code=0;
extern "C" SceUID __real_sceIoOpen(const char*,int,SceMode);
extern "C" SceSSize __real_sceIoWrite(SceUID,const void*,SceSize);
static bool inject(){
 if(remaining.load()<=0)return false;
 --remaining;++affected;return true;
}
extern "C" SceUID __wrap_sceIoOpen(const char* name,int flags,SceMode mode){
 const auto kind=fault.load();
 if(kind!=None&&name&&strstr(name,"/auto-io-")&&strstr(name,"/progress-b.dat")){
  if(flags&SCE_O_WRONLY){
   if(kind==Open&&inject())return code;
   int fd=__real_sceIoOpen(name,flags,mode);
   if(fd>=0)tracked.store(fd);
   return fd;
  }
  if(kind==Verify&&writes.load()>0&&inject())return code;
 }
 return __real_sceIoOpen(name,flags,mode);
}
extern "C" SceSSize __wrap_sceIoWrite(SceUID fd,const void* bytes,SceSize n){
 if(fd>=0&&fault.load()!=None&&fd==tracked.load()){
  tracked.store(-1);
  if(fault.load()==Write&&inject())return code;
  ++writes;
 }
 return __real_sceIoWrite(fd,bytes,n);
}
static bool automaticIO(const string& parent){
 struct Case {Fault phase;u32 error;int count;};
 const Case cases[]={
  {Open,0x8001000d,4}, // access denied
  {Open,0x80010010,5}, // busy
  {Open,0x80010013,6}, // device unavailable
  {Open,0x80010018,4}, // no free file handles
  {Write,0x80010009,5}, // invalid handle before first byte
  {Verify,0x80010005,4}, // readback I/O error
  {Verify,0x80010002,6}, // written file temporarily missing
 };
 for(const auto& item:cases){
  const string dir=parent+"/auto-io-"+std::to_string(micros());
  if(sceIoMkdir(dir.c_str(),0777)<0)return false;
  Storage db;db.directory=dir+"/";
  Save s,v;
  s.current.checkpoint=InBar;s.current.profile.coins=21;
  s.other.run.challenge=1;s.other.checkpoint=BeforeDuel;s.other.run.round=77;
  s.current.profile.award(3);s.shareUnlocks();
  if(!db.write(s))return false;
  s.current.profile.coins=51;if(!db.write(s))return false;
  tracked=-1;affected=0;writes=0;remaining=item.count;code=int(item.error);fault=item.phase;
  s.current.checkpoint=BeforeDuel;s.current.profile.coins=73;
  bool okay=db.request(s);
  s.current.checkpoint=InBar;s.current.profile.coins=91;
  okay=okay&&db.request(s);
  while(db.pending())sceKernelDelayThread(1000);
  bool flushed=db.finish(s);
  fault=None;
  Storage fresh;fresh.directory=db.directory;
  const bool reload=fresh.read(v)&&v.writes==4&&v.current.checkpoint==InBar&&
    v.current.profile.coins==91&&v.other.run.round==77&&v.other.profile.trophy(3)&&
    fresh.readOne(v,1)&&v.writes==3&&v.current.checkpoint==BeforeDuel&&v.current.profile.coins==73;
  const bool ok=okay&&flushed&&db.confirmed()&&reload&&
     writes.load()==1&&affected.load()==item.count&&remaining.load()==0;
  log("Autosave ARM %s stage=%s injected=0x%08x faults=%d primary_writes=%d checkpoints=%d",
      ok?"PASS":"FAIL",item.phase==Open?"open":item.phase==Verify?"verify":"write",
      item.error,affected.load(),writes.load(),reload?2:0);
  if(!ok||sceIoRemove(db.filename(0).c_str())<0||sceIoRemove(db.filename(1).c_str())<0||
     sceIoRemove(db.recoveryPath().c_str())<0||sceIoRmdir(dir.c_str())<0)return false;
 }
 return true;
}
}
#endif
