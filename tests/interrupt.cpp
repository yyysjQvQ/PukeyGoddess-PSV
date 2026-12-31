// Standalone desktop test. Only use in the private directory made by
// tools/check_interruptions.ps1. The child exits without draining SaveWriter.
// The verifier starts from the actual files and uses the shipping reader.
#include "store.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
using namespace pg;

static constexpr unsigned seed=2;
static constexpr int busyExit=73,drainedExit=74;
static bool same(const Save&a,const Save&b){return std::memcmp(&a,&b,sizeof(Save))==0;}
static string folder(unsigned n){return "pgst-cut-"+std::to_string(n)+"/";}
static unsigned lastIssued(unsigned n){return seed+(n%16)+1;}
static Save snapshot(unsigned n,unsigned seq){
 Save s{};
 s.writes=seq;
 s.settings.fpsLimit=30+30*(seq%2);
 s.current.checkpoint=InBar;
 s.current.rng.value=0xb881f57au+n*100+seq;
 s.current.profile.coins=120000+int(n*100+seq);
 s.current.profile.award(1);
 s.current.run.round=11;
 s.other=s.current;
 s.other.run.challenge=1;
 s.other.run.round=24;
 s.other.checkpoint=BeforeDuel;
 s.other.rng.value+=71;
 s.other.profile.coins+=9200;
 s.other.profile.award(35);
 s.selectRun((n+seq)%2!=0);
 return s;
}
static int cut(unsigned n){
 Storage db;db.directory=folder(n);
 if(!std::filesystem::create_directory(db.directory))return 2;
 Save live;
 if(db.read(live)||db.blocked())return 3;
 // Force two fully read-back checkpoints before allowing interruption.
 for(unsigned seq=1;seq<=lastIssued(n);++seq){
  live=snapshot(n,seq);--live.writes;
  if(!(seq<=seed?db.write(live):db.request(live))||live.writes!=seq)return 4;
 }
 // No Storage::close, thread join, stack unwinding or caller-side flush.
 std::_Exit(db.pending()?busyExit:drainedExit);
}
static int verify(unsigned count){
 unsigned queued=0,partial=0,incomplete=0,recovered=0,edited=0;
 for(unsigned n=0;n<count;++n){
  Storage db;db.directory=folder(n);
  Save live;
  if(!db.read(live)||db.blocked())return 5;
  const unsigned seq=live.writes;
  if(seq<seed||seq>lastIssued(n)||!same(live,snapshot(n,seq)))return 6;
  if(!live.hasRun(false)||!live.hasRun(true))return 7;
  if(seq<lastIssued(n))++queued;
  if(db.status==JournalStatus::Recovered)++recovered;
  // Independently check all readable primaries, including the other mode.
  bool exact=false;
  for(int slot=0;slot<2;++slot){
   Save s;
   if(!db.readOne(s,slot)){++incomplete;continue;}
   if(s.writes<1||s.writes>seq||!same(s,snapshot(n,s.writes)))return 8;
   if(s.writes==seq)exact=true;
  }
  if(!exact)return 9;
  for(auto path:{db.filename(0),db.filename(1),db.recoveryPath()}){
   if(std::filesystem::file_size(path)!=16+sizeof(Save))++partial;
  }
  // Resume, save one new checkpoint, then open both files again.
  Save next=snapshot(n,seq+1);--next.writes;
  if(!db.request(next)||!db.close())return 10;
  Storage after;after.directory=db.directory;
  Save s;
  if(!after.read(s)||after.status!=JournalStatus::Normal||!same(s,snapshot(n,seq+1)))return 11;
  if(!after.readOne(s,1-after.lastGood)||!same(s,live))return 12;
  ++edited;
 }
 std::printf("Abrupt exit: cases=%u queued_tail_not_committed=%u short_files=%u unreadable_primaries=%u recovery_notice=%u\n",count,queued,partial,incomplete,recovered);
 std::printf("Complete dual campaign snapshots=%u post_restart_updates=%u preserved_siblings=%u\n",edited,edited,edited);
 return queued?0:13;
}
int main(int argc,char**argv){
 if(argc!=3)return 1;
 char*end=nullptr;
 auto n=std::strtoul(argv[2],&end,10);
 if(*end||end==argv[2]||n>1024)return 1;
 if(!std::strcmp(argv[1],"--cut"))return cut(n);
 if(!std::strcmp(argv[1],"--verify")&&n>0)return verify(n);
 return 1;
}
