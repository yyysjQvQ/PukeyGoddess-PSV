#include "store.hpp"
#include <type_traits>
#include <iterator>
#include <cstddef>
#include <atomic>
#include <new>
#ifdef __vita__
#include <vitasdk.h>
#else
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#endif
namespace pg {
constexpr u32 saveMagic=0x53554750u,saveVersion=5;
struct Header{u32 magic,version,size,hash;};
// Preserve the journal byte format, including any padding in the checked
// payload. The header and payload are committed through the same handle.
template<class T> static bool writeRecord(const string& path,const Header& h,const T& data,FileFault* journal=nullptr){
 static_assert(std::is_trivially_copyable<T>::value,"Binary journal type");
 u8 record[sizeof(h)+sizeof(data)];
 memcpy(record,&h,sizeof(h));memcpy(record+sizeof(h),&data,sizeof(data));
 if(journal)return saveio::writeJournal(path,record,sizeof(record),*journal);
 return writeFileExact(path,record,sizeof(record));
}
#include "device.inc"
static_assert(std::is_trivially_copyable<Save>::value,"The journal requires fixed-sized data.");
static_assert(sizeof(int)==4&&sizeof(float)==4,"Unexpected platform type layout");
static_assert(offsetof(Save,other)==440,"v4 journal prefix");
static_assert(sizeof(Save)==816&&offsetof(Run,coolLoss)==148,"v5 journal layout");
static_assert(offsetof(Run,lastKiss)==160 && offsetof(Run,boardEyes)==161 &&
              offsetof(Run,boardRules)==162 && offsetof(Run,wonWithKiss)==164,"journal board slots");
static const char* invalidRun(const Record&c,const Settlement&last){
 const Profile&p=c.profile;
 const Run&r=c.run;
 if(c.checkpoint<Empty||c.checkpoint>PostDuel||p.level<1||p.level>20||p.coins<0||p.coins>9999999||p.xp<0)return "profile";
 const int remainderLimit=p.level==20&&!r.hard&&!r.challenge?Profile::threshold(20,true)-Profile::threshold(20,false):200;
 if(p.xp>remainderLimit)return "experience";
 if(c.checkpoint==PostDuel&&(last.result<Victory||last.result>Draw||last.round<1||last.round>100000||last.life<0||last.life>3||last.turn<1||last.cap<0||last.fcap<=0||last.startLv<1||last.startLv>20))return "settlement";
 if(r.coolLoss<0||r.coolLoss>512)return "cooling";
 if(r.boardEyes>3||r.boardRules[0]>Tax||r.boardRules[1]>Tax)return "board";
 if(r.round<1||r.round>100000||r.tier<1||r.tier>4||r.candles<0||r.candles>3||r.paintings<0||r.paintings>3||r.ice<0||r.ice>3||r.visit.room<0||r.visit.room>2||r.keys<0||r.keys>7)return "run";
 if(!std::isfinite(r.visit.x+r.visit.y+r.visit.yaw+r.visit.pitch)||fabsf(r.visit.x)>3000||fabsf(r.visit.y)>3000||fabsf(r.visit.pitch)>90||fabsf(r.visit.yaw)>3600)return "position";
 for(int k:r.soul)if(k<0||k>4)return "soul";
 for(int k:r.visit.offers)if(k<-1||k>=SoulCount)return "offers";
 if(r.visit.key!=-1&&r.visit.key!=Silver&&r.visit.key!=Gold)return "key";
 if((r.hard!=0&&r.hard!=1)||(r.challenge!=0&&r.challenge!=1))return "mode";
 return nullptr;
}
const char* Save::invalidGroup()const{
 if(auto field=invalidRun(current,last))return field;
 if(auto field=invalidRun(other,otherLast))return field;
 if(current.checkpoint!=Empty&&other.checkpoint!=Empty&&current.run.challenge==other.run.challenge)return "campaigns";
 for(int v:{settings.master,settings.music,settings.speech,settings.fx})if(v<0||v>100)return "volume";
 if(settings.effects<0||settings.effects>2)return "effects";
 for(int v:{settings.invert,settings.swap,settings.autoText,settings.animation,settings.showFps})if(v!=0&&v!=1)return "flags";
 if(settings.pace<1||settings.pace>10||settings.fov<62||settings.fov>92)return "camera";
 if(settings.speed<0||settings.speed>3||settings.sensitivity<1||settings.sensitivity>10||(settings.fpsLimit!=30&&settings.fpsLimit!=60))return "controls";
 return nullptr;
}
bool Save::valid()const{return invalidGroup()==nullptr;}
const Record& Save::slot(bool challenge)const{
 return (current.run.challenge!=0)==challenge?current:other;
}
bool Save::hasRun(bool challenge)const{
 const Record& r=slot(challenge);
 return r.checkpoint!=Empty&&(r.run.challenge!=0)==challenge;
}
void Save::shareUnlocks(){
 auto& a=current.profile;auto& b=other.profile;
 a.endings=b.endings=a.endings|b.endings;
 a.unlockedLust=b.unlockedLust=a.unlockedLust|b.unlockedLust;
 a.memos=b.memos=a.memos|b.memos;
 a.hasIntro=b.hasIntro=a.hasIntro|b.hasIntro;
 a.seenHelp=b.seenHelp=a.seenHelp|b.seenHelp;
 for(int i=0;i<2;i++)a.trophies[i]=b.trophies[i]=a.trophies[i]|b.trophies[i];
 for(int i=0;i<4;i++)a.talks[i]=b.talks[i]=a.talks[i]|b.talks[i];
}
void Save::selectRun(bool challenge){
 shareUnlocks();
 if(bool(current.run.challenge)!=challenge){
  std::swap(current,other);std::swap(last,otherLast);
 }
 current.run.challenge=challenge?1:0;
 other.run.challenge=challenge?0:1;
}
enum class SlotState{Missing,Valid,Broken,Unavailable,Newer};
static SlotState inspectJournal(const string&path,Save&s,Header* observed=nullptr,int* error=nullptr,bool* empty=nullptr){
 FileReader file;bool missing=false;
 if(!file.open(path,&missing,error))return missing?SlotState::Missing:SlotState::Unavailable;
 const auto length=file.size(error);
 if(length<0)return SlotState::Unavailable;
 if(empty)*empty=length==0;
 if(length<int64_t(sizeof(Header)))return SlotState::Broken;
 Header h{};
 if(!file.read(0,&h,sizeof(h),error))return SlotState::Unavailable;
 if(h.magic!=saveMagic)return SlotState::Broken;
 if(h.version>saveVersion)return SlotState::Newer;
 if(observed)*observed=h;
 const bool format=(h.version==saveVersion&&h.size==sizeof(Save))||
   (h.version==4&&h.size==offsetof(Save,other))||(h.version==3&&h.size==offsetof(Save,last));
 if(!format||length!=int64_t(sizeof(h)+h.size))return SlotState::Broken;
 Save candidate{};
 if(!file.read(sizeof(h),&candidate,h.size,error))return SlotState::Unavailable;
 if(checksum(&candidate,h.size)!=h.hash||!candidate.valid())return SlotState::Broken;
 s=candidate;return SlotState::Valid;
}
bool Storage::readOne(Save&s,int slot){
 return inspectJournal(filename(slot),s)==SlotState::Valid;
}
static const char* issueName(SaveIssue issue){
 switch(issue){
 case SaveIssue::Full:return "full";
 case SaveIssue::Access:case SaveIssue::Changed:return "access";
 case SaveIssue::Verify:return "verify";
 case SaveIssue::State:return "state";
 default:return "write";
 }
}
const char* Storage::errorKey()const{
 switch(issue){
 case SaveIssue::Full:return "PSV_SAVE_FULL";
 case SaveIssue::Access:return "PSV_SAVE_ACCESS";
 case SaveIssue::Changed:return "PSV_SAVE_BLOCKED";
 case SaveIssue::Verify:return "PSV_SAVE_VERIFY";
 case SaveIssue::State:return "PSV_SAVE_STATE";
 default:return "PSV_SAVE_ERROR";
 }
}
// Capacity is diagnostic only. Never truncate a 64-bit free byte count,
// refuse a small update based on a space estimate or log a player path.
static void journalFailure(const char* slot,SaveIssue issue,const FileFault& fault,u32 seq,unsigned attempts){
 char space[100]="free=? total=?";
#ifdef __vita__
 if(issue!=SaveIssue::State){
  uint64_t total=0,available=0;
  const int rc=sceAppMgrGetDevInfo("ux0:",&total,&available);
  saveio::describeSpace(space,rc,total,available);
 }
#endif
 log("Journal failure slot=%s kind=%s stage=%s code=0x%08x bytes=%u seq=%u attempts=%u %s",
     slot,issueName(issue),fault.stage,u32(fault.code),fault.bytes,seq,attempts,space);
}
static bool rejectState(SaveIssue& issue,SaveTrace& failure,u32 seq,const char* group){
 failure={"none",group,0,0};
 issue=SaveIssue::State;
 journalFailure("none",issue,{group,0,0},seq,0);
 return false;
}
constexpr unsigned retryDelay[]={12,40,100};
static void retryWait(unsigned ms){
#ifdef __vita__
 sceKernelDelayThread(ms*1000);
#else
 std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}
// A new open after an access error may see a different mount. Do not
// blindly recreate a missing active save, or replace a new profile that
// arrived while the worker was asleep. No extra reads on a normal save.
enum class RetryView{Same,Wait,Unconfirmed,Changed};
struct PrimaryWrite{
 const Storage& disk;
 SaveTrace& failure;
 bool skipMirror=false;
 int openedEmpty=-1;
};
static RetryView retryView(PrimaryWrite& update,int& rc){
 const Storage& disk=update.disk;
 const auto& prior=disk.origin;
 bool busy=false;
 for(int i=0;i<3;i++){
  Save value;Header h{};int error=0;
  bool empty=false;
  auto state=inspectJournal(i==2?disk.recoveryPath():disk.filename(i),value,&h,&error,&empty);
  if(state==SlotState::Newer)return RetryView::Changed;
  if(i==prior.slot){
   if(state==SlotState::Missing||state==SlotState::Unavailable){
    rc=error;return RetryView::Unconfirmed;
   }
   if(state!=SlotState::Valid||value.writes!=prior.seq||h.hash!=prior.hash)return RetryView::Changed;
  }else if(state==SlotState::Unavailable){
   // An inaccessible optional copy cannot veto a verified active
   // primary. Do not write to the uninspected mirror this time either.
   if(i==2&&prior.slot>=0){update.skipMirror=true;continue;}
   busy=true;rc=error;
  }else if(state==SlotState::Valid){
   if(prior.slot<0||int32_t(value.writes-prior.seq)>0||
      (value.writes==prior.seq&&h.hash!=prior.hash))return RetryView::Changed;
  }else if(state==SlotState::Broken&&prior.slot<0){
   // O_CREAT can leave an empty file if the new handle goes stale
   // before the first byte. Allow only this job's own empty target.
   if(!empty||i!=update.openedEmpty)return RetryView::Changed;
  }
 }
 return busy?RetryView::Wait:RetryView::Same;
}
constexpr unsigned autoDelay[]={200,400,800};
static SaveIssue storeVerified(const string& path,const char* slot,const Save& candidate,
                               const Header& h,bool background,PrimaryWrite* primary){
 constexpr unsigned quick=unsigned(std::size(retryDelay)),last=quick+unsigned(std::size(autoDelay));
 bool wrote=false,checkOrigin=false;
 int firstCode=0;
 auto context=[&](){
  if(primary&&background)log("Autosave seq=%u challenge=%d checkpoint=%d round=%d first=0x%08x",
    candidate.writes,candidate.current.run.challenge,candidate.current.checkpoint,
    candidate.current.run.round,u32(firstCode));
 };
 auto failure=[&](SaveIssue issue,const FileFault& fault,unsigned attempts){
  if(primary)primary->failure={slot,fault.stage,fault.code,attempts};
  context();
  journalFailure(slot,issue,fault,candidate.writes,attempts);
  return issue;
 };
 for(unsigned i=0;;++i){
  if(i)retryWait(i<=quick?retryDelay[i-1]:autoDelay[i-quick-1]);
  if(checkOrigin){
   int rc=0;
   const RetryView view=retryView(*primary,rc);
   if(view!=RetryView::Same){
    if(view!=RetryView::Changed&&i<last)continue;
    const bool lost=view!=RetryView::Wait;
    return failure(lost?SaveIssue::Changed:saveio::classify(rc),
                   {lost?"changed":"recheck",rc?rc:firstCode,0},i+1);
   }
   checkOrigin=false;
  }
  FileFault fault;
  if(!wrote)wrote=writeRecord(path,h,candidate,&fault);
  auto issue=SaveIssue::Write;
  bool transient=false;
  if(wrote){
   // A busy reader is retried without opening the written file for
   // another update. No extra flash write can mask a readback mismatch.
   Save verify;
   int rc=0;
   const auto state=inspectJournal(path,verify,nullptr,&rc);
   if(state==SlotState::Valid&&!memcmp(&verify,&candidate,sizeof(Save))){
    if(i){
     context();
     log("Journal retry succeeded slot=%s seq=%u attempts=%u",slot,candidate.writes,i+1);
    }
    return SaveIssue::None;
   }
   if(primary&&(state==SlotState::Newer||state==SlotState::Valid))
    return failure(SaveIssue::Changed,{"changed",0,u32(sizeof(h)+sizeof(Save))},i+1);
   issue=SaveIssue::Verify;
   fault={"verify",rc,u32(sizeof(h)+sizeof(Save))};
   transient=(state==SlotState::Unavailable||state==SlotState::Missing)&&saveio::transient(rc);
  }else{
   issue=saveio::classify(fault.code);
   const bool opening=!strcmp(fault.stage,"open");
   // A suspend can invalidate the descriptor between open and write.
   // Reopen only after checking the original record. Never extend the
   // write window for a partial write or a failed flush/close.
   transient=!fault.bytes&&saveio::transient(fault.code)&&
     (opening||!strcmp(fault.stage,"length")||!strcmp(fault.stage,"seek")||!strcmp(fault.stage,"write"));
   checkOrigin=primary&&transient;
   if(checkOrigin&&!opening)primary->openedEmpty=slot[0]=='b'?1:0;
  }
  if(!i)firstCode=fault.code;
  // A full medium and a bad checkpoint never lead to a delayed write.
  // Reserve the longer retry window for the primary background job.
  const unsigned limit=primary&&transient?last:quick;
  if(!background||issue==SaveIssue::Full||i>=limit)
   return failure(issue,fault,i+1);
 }
}
static bool commitJournal(Storage& disk,Save& s,SaveIssue& issue,SaveTrace& failure,bool background){
 failure={};
 if(!disk.enabled)return true;
 if(disk.blocked()){issue=SaveIssue::Access;return false;}
 if(auto reason=s.invalidGroup())return rejectState(issue,failure,s.writes+1,reason);
 Save candidate=s;++candidate.writes;
 // An imported save may not have its original filename. Never touch
 // the only slot we could actually read, even when parity is reversed.
 int slot=disk.lastGood>=0?1-disk.lastGood:int(candidate.writes&1);
 const Header h{saveMagic,saveVersion,sizeof(Save),checksum(&candidate,sizeof(Save))};
 PrimaryWrite update{disk,failure};
 issue=storeVerified(disk.filename(slot),slot?"b":"a",candidate,h,background,&update);
 if(issue!=SaveIssue::None)return false;
 disk.lastGood=slot;s.writes=candidate.writes;
 disk.origin={slot,s.writes,h.hash};
 // Only refresh the rescue file after the new primary passed readback.
 // A full card must not roll the cursor back over a committed primary.
 if(update.skipMirror)
  log("Journal recovery copy skipped, unavailable during retry, primary verified seq=%u",s.writes);
 else if(storeVerified(disk.recoveryPath(),"rescue",candidate,h,background,nullptr)!=SaveIssue::None)
  log("Journal recovery copy failed, primary verified seq=%u",s.writes);
 return true;
}
// File I/O is serialized on one worker. A producer publishes immutable
// snapshots. Only a successful write AND readback advance the durable slot.
// A failed slot stops the queue until the game has seen the error, so the
// last good journal is never overwritten by the next pending request.
struct SaveWriter{
 static constexpr u32 slots=8;
 Storage& disk;
 Save pending[slots];
 std::atomic<u32> issued{0},done{0};
 std::atomic<bool> failed{false},stop{false};
 u32 committed=0,peak=0,worst=0;
 SaveIssue issue=SaveIssue::None;
 SaveTrace failure;
 bool started=false;
 explicit SaveWriter(Storage& sink,u32 first):disk(sink),committed(first){}
#ifdef __vita__
 SceUID wake=-1,thread=-1;
 static int run(SceSize,void* arg){
  SaveWriter& self=**static_cast<SaveWriter**>(arg);
  while(sceKernelWaitSema(self.wake,1,nullptr)>=0){
   if(self.stop.load(std::memory_order_acquire))break;
   self.one();
  }
  return 0;
 }
 bool init(){
  wake=sceKernelCreateSema("PGST.save",0,0,slots+1,nullptr);
  if(wake<0)return false;
  thread=sceKernelCreateThread("PGST.writer",run,0x10000112,0x10000,0,0,nullptr);
  SaveWriter* self=this;
  return started=thread>=0&&sceKernelStartThread(thread,sizeof(self),&self)>=0;
 }
 bool signal(){return sceKernelSignalSema(wake,1)>=0;}
 void yield(){sceKernelDelayThread(500);}
 ~SaveWriter(){
  if(started){
   stop.store(true,std::memory_order_release);signal();
   sceKernelWaitThreadEnd(thread,nullptr,nullptr);
  }
  if(thread>=0)sceKernelDeleteThread(thread);
  if(wake>=0)sceKernelDeleteSema(wake);
 }
#else
 std::thread thread;
 std::mutex mutex;
 std::condition_variable ready;
 bool init(){
  try{
   thread=std::thread([this]{
    for(;;){
     std::unique_lock<std::mutex> guard(mutex);
     ready.wait(guard,[this]{return stop.load()||busy();});
     if(stop.load())return;
     guard.unlock();one();
    }
   });
   return started=true;
  }catch(...){return false;}
 }
 bool signal(){std::lock_guard<std::mutex> guard(mutex);ready.notify_one();return true;}
 void yield(){std::this_thread::sleep_for(std::chrono::microseconds(300));}
 ~SaveWriter(){if(started){stop.store(true);signal();thread.join();}}
#endif
 bool busy()const{return issued.load(std::memory_order_acquire)!=done.load(std::memory_order_acquire);}
 void one(){
  u32 n=done.load(std::memory_order_relaxed);
  if(n==issued.load(std::memory_order_acquire))return;
  if(!failed.load(std::memory_order_acquire)){
#if defined(PGST_ENDURANCE) || defined(PGST_STRESS) || defined(PGST_TRANSITIONS)
   u64 before=micros();
#endif
   Save item=pending[n%slots];
   if(item.writes!=committed){
    rejectState(issue,failure,item.writes+1,"queue");failed.store(true,std::memory_order_release);
   }else if(!commitJournal(disk,item,issue,failure,true))failed.store(true,std::memory_order_release);
   else committed=item.writes;
#if defined(PGST_ENDURANCE) || defined(PGST_STRESS) || defined(PGST_TRANSITIONS)
   worst=max(worst,u32(micros()-before));
#endif
  }
  done.store(n+1,std::memory_order_release);
 }
 void wait(){while(busy())yield();}
 bool push(Save&s){
  const u32 n=issued.load(std::memory_order_relaxed);
  while(n-done.load(std::memory_order_acquire)>=slots)yield();
  if(failed.load(std::memory_order_acquire))return false;
  pending[n%slots]=s;
  peak=max(peak,1+n-done.load(std::memory_order_acquire));
  issued.store(n+1,std::memory_order_release);
  if(!signal()){
   // The Vita semaphore has a reserved stop slot. A failed signal
   // cannot have been consumed. Withdraw just this unpublished wake.
   issued.store(n,std::memory_order_release);return false;
  }
  ++s.writes;return true;
 }
};
Storage::~Storage(){close();}
bool Storage::request(Save&s){
 if(!enabled)return true;
 if(blocked()){issue=SaveIssue::Access;return false;}
 if(auto reason=s.invalidGroup())return rejectState(issue,failure,s.writes+1,reason);
 if(!writer){
  auto* job=new(std::nothrow) SaveWriter(*this,s.writes);
  if(!job||!job->init()){
   delete job;return write(s);
  }
  writer=job;
 }
 if(writer->push(s)){issue=SaveIssue::None;failure={};return true;}
 // Preserve the newest snapshot on an I/O failure. Check the same
 // alternating slot synchronously before reporting a failed save.
 writer->wait();s.writes=writer->committed;close();
 if(blocked())return false;
 return write(s);
}
bool Storage::poll(Save&s){
 if(!writer||!writer->failed.load(std::memory_order_acquire)||writer->busy())return true;
 s.writes=writer->committed;close();
 return false;
}
bool Storage::pending()const{return writer&&writer->busy();}
bool Storage::confirmed()const{
 return issue==SaveIssue::None&&(!writer||(!writer->busy()&&!writer->failed.load(std::memory_order_acquire)));
}
bool Storage::finish(Save& s){
 if(writer)writer->wait();
 return poll(s)&&close();
}
bool Storage::close(){
 if(!writer)return true;
 writer->wait();bool ok=!writer->failed.load(std::memory_order_acquire);
#if defined(PGST_ENDURANCE) || defined(PGST_STRESS) || defined(PGST_TRANSITIONS)
 log("Journal worker writes=%u peak_queue=%u worst_io=%.2f ms error=%d",writer->done.load(),writer->peak,writer->worst*.001f,int(!ok));
#endif
 if(!ok){
  issue=writer->issue;failure=writer->failure;
  if(issue==SaveIssue::Changed)status=JournalStatus::Protected;
 }
 delete writer;writer=nullptr;
 return ok;
}
// The optional display preference is independent of either campaign.
 // A missing or interrupted preference write always shows the controls.
bool Storage::readHints()const{
 if(!enabled)return true;
 FileReader file;char code;
 return !file.open(directory+"pad-hints.cfg")||file.size()!=1||!file.read(0,&code,1)||code!='0';
}
bool Storage::saveHints(bool on)const{
 if(!enabled)return true;
 return writeFileExact(directory+"pad-hints.cfg",on?"1":"0",1);
}
// The first read can race a short-lived access lock. Never treat a file
// that disappeared during retries as a fresh profile. Newer formats and
// unreadable files still protect every slot, including on an explicit reset.
static SlotState loadSlot(const string& path,const char* slot,Save& s,Header& h){
 int rc=0;
 auto state=inspectJournal(path,s,&h,&rc);
 if(state!=SlotState::Unavailable)return state;
 unsigned attempts=1;
 for(unsigned ms:retryDelay){
  retryWait(ms);++attempts;
  state=inspectJournal(path,s,&h,&rc);
  if(state==SlotState::Newer)return state;
  if(state==SlotState::Valid){
   log("Journal read retry succeeded slot=%s attempts=%u",slot,attempts);return state;
  }
 }
 log("Journal read unavailable slot=%s code=0x%08x attempts=%u",slot,u32(rc),attempts);
 return SlotState::Unavailable;
}
bool Storage::read(Save&s){
 if(!enabled)return false;
 if(writer){writer->wait();if(writer->failed.load(std::memory_order_acquire))return false;}
 using State=SlotState;
 Save pair[2],rescue;Header headers[3]{};
 State a=loadSlot(filename(0),"a",pair[0],headers[0]);
 State b=loadSlot(filename(1),"b",pair[1],headers[1]);
 const bool first=a==State::Valid,second=b==State::Valid;
 const bool normal=first||second;
 lastGood=normal?(first&&(!second||int32_t(pair[0].writes-pair[1].writes)>0)?0:1):-1;
 // Never select a sidecar by sequence alone. When the newest primary
 // was damaged after commit, its complete header (including checksum)
 // can still identify the exact verified mirror. Keep lastGood on the
 // healthy sibling so the next write replaces the damaged file first.
 // A different or missing header can mean a manual restore.
 const State c=loadSlot(recoveryPath(),"rescue",rescue,headers[2]);
 bool recovered=c==State::Valid&&!normal;
 if(c==State::Valid&&normal&&(a==State::Broken||b==State::Broken)){
  const auto& bad=headers[1-lastGood];
  recovered=!memcmp(&bad,&headers[2],sizeof(Header))&&int32_t(rescue.writes-pair[lastGood].writes)>0;
 }
 const bool present=normal||recovered;
 auto unsafe=[](State v){return v==State::Unavailable||v==State::Newer;};
 status=JournalStatus::Normal;
 if(unsafe(a)||unsafe(b)||unsafe(c))status=JournalStatus::Protected;
 else if(!present&&(a!=State::Missing||b!=State::Missing||c!=State::Missing))status=JournalStatus::Damaged;
 else if(recovered||a==State::Broken||b==State::Broken)status=JournalStatus::Recovered;
 if(recovered)s=rescue;
 else if(normal)s=pair[lastGood];
 const int src=recovered?2:lastGood;
 origin=present?Origin{src,s.writes,headers[src].hash}:Origin{};
 return present;
}
bool Storage::write(Save&s){
 bool ok=commitJournal(*this,s,issue,failure,false);
 if(!ok&&issue==SaveIssue::Changed)status=JournalStatus::Protected;
 return ok;
}
bool Storage::eraseProgress(Save&s){
 // The reset prompt is an explicit, synchronous operation. Don't clear
 // the live game or acknowledge success while an old save is outstanding.
 if(status==JournalStatus::Protected)return false;
 if(!finish(s))return false;
 Save empty{};empty.settings=s.settings;empty.writes=s.writes;
 if(!enabled){s=empty;return true;}
 const auto prior=status;status=JournalStatus::Normal;
 if(!write(empty)){if(status!=JournalStatus::Protected)status=prior;return false;}
 s=empty;
 if(!write(s))return false;
 Save verify;
 int code=0;
 if(inspectJournal(recoveryPath(),verify,nullptr,&code)==SlotState::Valid&&
    !memcmp(&s,&verify,sizeof(Save)))return true;
 issue=SaveIssue::Verify;
 failure={"reset","verify",code,1};
 journalFailure("reset",issue,{"verify",code,0},s.writes,1);
 return false;
}
bool Texts::load(Language locale){
 Bank langs;Bytes block;
 if(locale>=Language::Count||!langs.open("strings")||!langs.bytes(tag(languageCode(locale)),block)||block.size()<12)return false;
 const u8* b=block.data();size_t size=block.size();
 u32 count=get32(b),port=get32(b+4);
 if(count<100||count>9999||port>1024||checksum(b+12,size-12)!=get32(b+8))return false;
 data.clear();keys.clear();data.reserve(count+port);keys.reserve(count);
 size_t off=12;
 for(u32 i=0;i<count+port;++i){
  if(off+4>size)return false;
  size_t n=get16(b+off),m=get16(b+off+2);off+=4;
  if(!n||n>128||!m||m>8192||off+n+m>size)return false;
  string k(reinterpret_cast<const char*>(b+off),n),v(reinterpret_cast<const char*>(b+off+n),m);off+=n+m;
  if(i<count)keys.push_back(k); // never include port labels in seeded voice choices
  if(!data.emplace(std::move(k),std::move(v)).second)return false;
 }
 std::sort(keys.begin(),keys.end());return off==size;
}
const string& Texts::get(const string&key){
 static const string empty="";
 auto it=data.find(key);if(it!=data.end())return it->second;
 if(!key.empty()&&misses++<10)log("Unknown text %s",key.c_str());
 return empty;
}
vector<string> Texts::matching(const string&prefix)const{
 vector<string> result;
 for(auto i=std::lower_bound(keys.begin(),keys.end(),prefix);i!=keys.end()&&i->compare(0,prefix.size(),prefix)==0;++i)result.push_back(*i);
 return result;
}
string Texts::randomLine(const string&prefix,Random&r)const{
 auto lines=matching(prefix);
 return lines.empty()?string():lines[r.pick(int(lines.size()))];
}
}
