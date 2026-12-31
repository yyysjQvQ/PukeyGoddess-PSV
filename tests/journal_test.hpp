// Real files under build/testsave only. Simulate a kill at byte boundaries,
// a temporarily locked slot and a damaged pair on the next launch.
#pragma once
#include <fstream>
#include <chrono>
#ifdef _WIN32
#include <share.h>
#endif
namespace journalTest{
namespace fs=std::filesystem;
static void torn(const string&name,const string&data){
 std::ofstream out(name,std::ios::binary|std::ios::trunc);
 out.write(data.data(),data.size());out.close();assert(out.good());
}
static string bytes(const string&name){
 std::ifstream f(name,std::ios::binary);
 return string(std::istreambuf_iterator<char>(f),{});
}
static string original(int seq,int balance){
 Save s;
 s.current.checkpoint=InBar;s.current.profile.coins=balance;s.writes=seq;
 s.other.checkpoint=BeforeDuel;s.other.run.challenge=1;s.other.run.round=37;
 s.other.profile.award(17);s.shareUnlocks();
 u32 head[]={0x53554750u,5,sizeof(s),checksum(&s,sizeof(s))};
 return string(reinterpret_cast<const char*>(head),sizeof(head))+string(reinterpret_cast<const char*>(&s),sizeof(s));
}
static int cases(){
 int failures=0;
 const string root="build/testsave/protection-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"/";
 assert(fs::create_directories(root.substr(0,root.size()-1)));
 auto check=[&](bool ok,const char*what){
  printf("Journal %s: %s\n",ok?"PASS":"FAIL",what);failures+=!ok;
 };
 string first=original(21,508),last=original(22,624);
 {
  Storage db;db.directory=root+"partial-";
  auto a=db.filename(0),b=db.filename(1);
  torn(a,last.substr(0,395));torn(b,first.substr(0,42));
  Save s;bool loaded=db.read(s);
  s.settings.music=55;
  bool accepted=db.request(s);db.close();
  check(!loaded&&!accepted&&!s.writes&&bytes(a)==last.substr(0,395)&&bytes(b)==first.substr(0,42),
        "leaving settings after two bad reads cannot replace either progress file");
 }
 {
  Storage db;db.directory=root+"next-";
  auto a=db.filename(0),b=db.filename(1);
  auto future=last;future[4]=6;
  torn(a,future);torn(b,first);
  Save s;db.read(s);bool accepted=db.write(s);
  check(!accepted&&bytes(a)==future&&bytes(b)==first,"a later format survives an older app opening it");
 }
#ifdef _WIN32
 {
  Storage db;db.directory=root+"locked-";
  auto a=db.filename(0),b=db.filename(1);
  torn(a,last);torn(b,first);
  FILE *lock=_fsopen(a.c_str(),"rb",_SH_DENYRW);assert(lock);
  Save s;db.read(s);fclose(lock);
  s.settings.fx=33;bool accepted=db.request(s);db.close();
  Storage retry;retry.directory=db.directory;
  check(!accepted&&bytes(a)==last&&retry.read(s)&&s.current.profile.coins==624,
        "an I/O failure cannot let an old snapshot overwrite the inaccessible newest slot");
 }
#endif
 {
  Storage db;db.directory=root+"length-";
  torn(db.filename(0),last+"stale-tail");torn(db.filename(1),first);
  Save s;
  check(db.read(s)&&s.writes==21&&s.current.profile.coins==508,"reject trailing bytes and load the healthy slot");
 }
 {
  Storage db;db.directory=root+"swapped-";
  torn(db.filename(0),first);
  Save s;assert(db.read(s)&&s.writes==21);
  s.current.profile.coins=419;
  assert(db.write(s));
  check(bytes(db.filename(0))==first&&db.read(s)&&s.current.profile.coins==419,
        "a file restored under the other name is never the next write target");
 }
 {
  Storage db;db.directory=root+"double-";
  torn(db.filename(0),last);torn(db.filename(1),first);
  Save s;assert(db.read(s));s.current.profile.coins=737;
  assert(db.request(s)&&db.close());
  torn(db.filename(0),last.substr(0,35));torn(db.filename(1),"");
  Storage retry;retry.directory=db.directory;Save got;
  check(retry.read(got)&&got.current.profile.coins==737&&got.other.run.round==37&&got.current.profile.trophy(17),
        "verified recovery copy keeps both campaigns and achievements when both slots fail");
 }
 {
  // A copied or restored primary wins over a stale sidecar unless the
  // damaged slot itself carries the exact newer snapshot header.
  Storage db;db.directory=root+"restore-";
  const auto a=db.filename(0),b=db.filename(1),c=db.recoveryPath();
  torn(a,last);torn(b,first);torn(c,original(29,942));
  Save s;bool ok=db.read(s)&&s.writes==22;
  torn(a,last.substr(0,440));
  ok=ok&&db.read(s)&&s.writes==21&&s.current.profile.coins==508;
  torn(c,original(22,721));
  ok=ok&&db.read(s)&&s.writes==21;
  torn(a,"");
  ok=ok&&db.read(s)&&s.writes==21;
  check(ok,"a stale or unrelated recovery file never overrides a manual restore");
 }
 {
  Storage db;db.directory=root+"flip-";
  const auto a=db.filename(0),b=db.filename(1),c=db.recoveryPath();
  torn(b,first);torn(c,last);
  // Flip every payload bit in the newest file. The sibling is healthy
  // but older. The intact header proves which sidecar to use.
  int exact=0;
  for(size_t n=16;n<last.size();++n)for(int bit=0;bit<8;++bit){
   string sample=last;sample[n]^=char(1u<<bit);torn(a,sample);
   Save s;
   if(db.read(s)&&s.writes==22&&s.current.profile.coins==624&&s.hasRun(true)&&
      s.other.run.round==37&&s.current.profile.trophy(17))++exact;
  }
  printf("Journal mirrored payload bits recovered: %d / %u\n",exact,unsigned((last.size()-16)*8));
  check(exact==int((last.size()-16)*8)&&bytes(b)==first&&bytes(c)==last,
        "an exact recovery copy avoids losing the most recent checkpoint");
  torn(a,last.substr(0,81));
  Save s;
  bool restored=db.read(s)&&s.writes==22; s.current.profile.coins=428;
  bool rotated=db.write(s)&&bytes(b)==first&&s.writes==23;
  check(restored&&rotated&&db.read(s)&&s.current.profile.coins==428,"repair the damaged physical slot first");
 }
 {
  Storage db;db.directory=root+"sidecar-newer-";
  const auto a=db.filename(0),b=db.filename(1),c=db.recoveryPath();
  auto future=last;future[4]=6;
  torn(a,last);torn(b,first);torn(c,future);
  Save s;db.read(s);
  check(!db.write(s)&&!db.eraseProgress(s)&&bytes(a)==last&&bytes(b)==first&&bytes(c)==future,
        "an older build cannot replace a newer-format recovery copy");
 }
 {
  Storage db;db.directory=root+"truncated-";Save s;
  torn(db.filename(1),first);
  bool ok=true;
  for(size_t n=0;n<last.size();++n){
   torn(db.filename(0),last.substr(0,n));
   if(!db.read(s)||s.writes!=21||s.current.profile.coins!=508||!s.hasRun(true))ok=false;
  }
  check(ok&&bytes(db.filename(1))==first,"all 832 interrupted writes fall back without touching the old slot");
 }
 // A reused 832-byte file can contain both an older record and the beginning
 // of a new one. Test cuts in either order, including a 512-byte sector cut.
 // Repeat across counter rollover, swapping the physical A/B roles.
 for(u32 seed:{20u,0xfffffffdu}){
  Storage db;db.directory=root+"reuse-"+std::to_string(seed)+"-";
  Save s;s.writes=seed;s.current.checkpoint=InBar;
  s.other.checkpoint=PostDuel;s.other.run.challenge=1;s.other.run.round=37;
  s.otherLast.result=Victory;s.otherLast.round=37;s.otherLast.life=2;
  s.otherLast.fcap=12;s.otherLast.cap=18;s.otherLast.deltaF=2;
  s.current.profile.coins=101;s.other.profile.coins=202;
  if(!db.write(s)){check(false,"prepare previous file");continue;}
  int target=db.lastGood;
  auto path=db.filename(target),good=db.filename(1-target),rescue=db.recoveryPath();
  const string old=bytes(path);
  s.current.profile.coins=303;s.other.profile.coins=404;
  s.current.profile.award(17);s.shareUnlocks();
  if(!db.write(s)){check(false,"prepare verified checkpoint");continue;}
  const string stable=bytes(good);
  s.current.profile.coins=505;s.other.profile.coins=606;s.otherLast.deltaF=-1;
  s.current.profile.award(35);s.shareUnlocks();
  if(!db.write(s)){check(false,"prepare next snapshot");continue;}
  const string next=bytes(path);
  assert(old.size()==832&&stable.size()==832&&next.size()==832&&next.back()!=old.back());
  constexpr size_t retryAt[]={0,1,4,12,15,16,128,249,16+offsetof(Save,writes),
                               16+offsetof(Save,other),512,16+offsetof(Save,otherLast),831,832};
  int cases=0,continued=0;
  bool ok=true;
  for(bool mirror:{false,true}){
   // During a mirror update the new primary is already verified. During a
   // standby update the other primary and the mirror are still intact.
   torn(path,next);torn(rescue,stable);
   const auto& input=mirror?stable:old;
   for(bool reverse:{false,true})for(size_t n=0;n<=next.size();++n){
    string mix=reverse?input.substr(0,n)+next.substr(n):next.substr(0,n)+input.substr(n);
    torn(mirror?rescue:path,mix);
    bool complete=mirror||mix==next;
    const auto& expected=complete?next:stable;
    const int slot=complete?target:1-target;
    Storage reader;reader.directory=db.directory;Save loaded;
    if(!reader.read(loaded)||reader.blocked()||reader.lastGood!=slot||
       memcmp(&loaded,expected.data()+16,sizeof(loaded))!=0){ok=false;continue;}
    ++cases;
    if(std::find(std::begin(retryAt),std::end(retryAt),n)!=std::end(retryAt)){
     loaded.current.profile.coins=707;
     Save verify;
     if(!reader.write(loaded)||bytes(reader.filename(slot))!=expected||
        !reader.read(verify)||memcmp(&loaded,&verify,sizeof(loaded))!=0)ok=false;
     else ++continued;
     torn(good,stable);torn(path,next);torn(rescue,stable);
    }
   }
  }
  printf("Journal reuse seed=%u full-length cuts=%d continued=%d\n",seed,cases,continued);
  check(ok&&cases==3332&&continued==int(4*std::size(retryAt)),
        "mixed old/new bytes in a reused primary or mirror never load a partial checkpoint");
 }
 // Only remove the files this test created.
 for(const auto& item:fs::directory_iterator(root))if(item.is_regular_file())fs::remove(item.path());
 fs::remove(root);
 return failures;
}
}
