#include "store.hpp"
#include <type_traits>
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
template<class T> static bool writeRecord(const string& path,const Header& h,const T& data){
 static_assert(std::is_trivially_copyable<T>::value,"Binary journal type");
 u8 record[sizeof(h)+sizeof(data)];
 memcpy(record,&h,sizeof(h));memcpy(record+sizeof(h),&data,sizeof(data));
 return writeFileExact(path,record,sizeof(record));
}
#include "device.inc"
static_assert(std::is_trivially_copyable<Save>::value,"The journal requires fixed-sized data.");
static_assert(sizeof(int)==4&&sizeof(float)==4,"Unexpected platform type layout");
static_assert(offsetof(Save,other)==440,"v4 journal prefix");
static_assert(sizeof(Save)==816&&offsetof(Run,coolLoss)==148,"v5 journal layout");
static_assert(offsetof(Run,lastKiss)==160 && offsetof(Run,boardEyes)==161 &&
              offsetof(Run,boardRules)==162 && offsetof(Run,wonWithKiss)==164,"journal board slots");
static bool validRun(const Record&c,const Settlement&last){
 const Profile&p=c.profile;
 const Run&r=c.run;
 if(c.checkpoint<Empty||c.checkpoint>PostDuel||p.level<1||p.level>20||p.coins<0||p.coins>9999999||p.xp<0)return false;
 const int remainderLimit=p.level==20&&!r.hard&&!r.challenge?Profile::threshold(20,true)-Profile::threshold(20,false):200;
 if(p.xp>remainderLimit)return false;
 if(c.checkpoint==PostDuel&&(last.result<Victory||last.result>Draw||last.round<1||last.round>100000||last.life<0||last.life>3||last.turn<1||last.cap<0||last.fcap<=0||last.startLv<1||last.startLv>20))return false;
 if(r.coolLoss<0||r.coolLoss>512)return false;
 if(r.boardEyes>3||r.boardRules[0]>Tax||r.boardRules[1]>Tax)return false;
 if(r.round<1||r.round>100000||r.tier<1||r.tier>4||r.candles<0||r.candles>3||r.paintings<0||r.paintings>3||r.ice<0||r.ice>3||r.visit.room<0||r.visit.room>2||r.keys<0||r.keys>7)return false;
 if(!std::isfinite(r.visit.x+r.visit.y+r.visit.yaw+r.visit.pitch)||fabsf(r.visit.x)>3000||fabsf(r.visit.y)>3000||fabsf(r.visit.pitch)>90||fabsf(r.visit.yaw)>3600)return false;
 for(int k:r.soul)if(k<0||k>4)return false;
 for(int k:r.visit.offers)if(k<-1||k>=SoulCount)return false;
 if(r.visit.key!=-1&&r.visit.key!=Silver&&r.visit.key!=Gold)return false;
 return (r.hard==0||r.hard==1)&&(r.challenge==0||r.challenge==1);
}
bool Save::valid()const{
 if(!validRun(current,last)||!validRun(other,otherLast))return false;
 if(current.checkpoint!=Empty&&other.checkpoint!=Empty&&current.run.challenge==other.run.challenge)return false;
 for(int v:{settings.master,settings.music,settings.speech,settings.fx})if(v<0||v>100)return false;
 if(settings.effects<0||settings.effects>2)return false;
 for(int v:{settings.invert,settings.swap,settings.autoText,settings.animation,settings.showFps})if(v!=0&&v!=1)return false;
 if(settings.pace<1||settings.pace>10||settings.fov<62||settings.fov>92)return false;
 return settings.speed>=0&&settings.speed<=3&&settings.sensitivity>=1&&settings.sensitivity<=10&&(settings.fpsLimit==30||settings.fpsLimit==60);
}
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
bool Storage::readOne(Save&s,int slot){
 FileReader file;if(!file.open(filename(slot)))return false;
 Header h{};Save candidate;
 bool ok=file.read(0,&h,sizeof(h))&&h.magic==saveMagic
  &&((h.version==saveVersion&&h.size==sizeof(Save))||(h.version==4&&h.size==offsetof(Save,other))
     ||(h.version==3&&h.size==offsetof(Save,last)))
  &&file.read(sizeof(h),&candidate,h.size)&&checksum(&candidate,h.size)==h.hash&&candidate.valid();
 if(ok)s=candidate;
 return ok;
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
   if(item.writes!=committed||(!disk.write(item)&&!disk.write(item)))failed.store(true,std::memory_order_release);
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
 if(!s.valid())return false;
 if(!writer){
  auto* job=new(std::nothrow) SaveWriter(*this,s.writes);
  if(!job||!job->init()){
   delete job;return write(s);
  }
  writer=job;
 }
 if(writer->push(s))return true;
 // Preserve the newest snapshot on an I/O failure. Check the same
 // alternating slot synchronously before reporting a failed save.
 writer->wait();s.writes=writer->committed;close();
 return write(s);
}
bool Storage::poll(Save&s){
 if(!writer||!writer->failed.load(std::memory_order_acquire)||writer->busy())return true;
 s.writes=writer->committed;close();
 return false;
}
bool Storage::pending()const{return writer&&writer->busy();}
bool Storage::close(){
 if(!writer)return true;
 writer->wait();bool ok=!writer->failed.load(std::memory_order_acquire);
#if defined(PGST_ENDURANCE) || defined(PGST_STRESS) || defined(PGST_TRANSITIONS)
 log("Journal worker writes=%u peak_queue=%u worst_io=%.2f ms error=%d",writer->done.load(),writer->peak,writer->worst*.001f,int(!ok));
#endif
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
bool Storage::read(Save&s){
 if(!enabled)return false;
 if(writer){writer->wait();if(writer->failed.load(std::memory_order_acquire))return false;}
 Save a,b;
 bool first=readOne(a,0),second=readOne(b,1);
 if(!first&&!second)return false;
 s=first&&(!second||int32_t(a.writes-b.writes)>0)?a:b;
 return true;
}
bool Storage::write(Save&s){
 if(!enabled)return true;
 if(!s.valid()){log("Refusing invalid save state");return false;}
 u32 seq=s.writes+1;int slot=seq&1;
 Save candidate=s;candidate.writes=seq;
 Header h{saveMagic,saveVersion,sizeof(Save),checksum(&candidate,sizeof(Save))};
 bool ok=writeRecord(filename(slot),h,candidate);
 Save verify;
 if(!ok||!readOne(verify,slot)||verify.writes!=seq)return false;
 s.writes=seq;
 return true;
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
