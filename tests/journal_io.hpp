#pragma once
#include "store.hpp"
#include <cstddef>
#ifdef __vita__
#include <vitasdk.h>
#include "automatic_io.hpp"
namespace pg {
// Exercise the transition where main opens the materials archive while
// the journal thread creates, closes and re-opens a save. Only test data
// below the named subdirectory is used. Keep the two real slots untouched.
static bool concurrentJournal(){
 Storage disk;
 const string path=string(userdir)+"io-test";
 sceIoMkdir(path.c_str(),0777);
 disk.directory=path+"/";
#ifdef PGST_TRANSITIONS
 if(!auto_test::automaticIO(path))return false;
#endif
 // Use a private subdirectory to force a real Vita I/O error. Never
 // point fault tests at the game's two progress files or its mirror.
 const string faultDir=path+"/fault-"+std::to_string(micros());
 if(sceIoMkdir(faultDir.c_str(),0777)<0)return false;
 Storage fault;fault.directory=faultDir+"/";
 Save before,check;
 before.current.checkpoint=InBar;before.current.profile.coins=301;
 if(!fault.write(before)||before.writes!=1||fault.lastGood!=1)return false;
 const string denied=fault.filename(0);
 if(sceIoMkdir(denied.c_str(),0777)<0)return false;
 before.current.profile.coins=302;
 const bool failed=!fault.write(before)&&fault.lastGood==1&&before.writes==1&&
   (fault.issue==SaveIssue::Access||fault.issue==SaveIssue::Write)&&
   fault.readOne(check,1)&&check.writes==1&&check.current.profile.coins==301;
 if(sceIoRmdir(denied.c_str())<0||!failed)return false;
 if(!fault.request(before)||!fault.finish(before)||!fault.confirmed()||
    !fault.read(check)||check.writes!=2||check.current.profile.coins!=302)return false;
 before.current.run.visit.pitch=120;
 if(fault.request(before)||fault.issue!=SaveIssue::State||fault.pending())return false;
 if(!fault.read(check)||check.writes!=2||check.current.profile.coins!=302)return false;
 if(sceIoRemove(fault.filename(0).c_str())<0||sceIoRemove(fault.filename(1).c_str())<0||
    sceIoRemove(fault.recoveryPath().c_str())<0||sceIoRmdir(faultDir.c_str())<0)return false;
 log("Journal fault injection: expected directory error, retry, state rejection and preserved checkpoint passed");
 Save s,last;
 s.current.checkpoint=BeforeDuel;
 s.other.run.challenge=1;
 s.other.checkpoint=InBar;
 Bank original;
 if(!original.open("materials")||original.list.empty()||!s.valid())return false;
 constexpr unsigned rounds=512;
 log("Concurrent archives and journal begin, %u pairs",rounds);
 u8 ref[64],copy[64];unsigned overlapping=0;
 for(unsigned i=1;i<=rounds;i++){
  const auto& file=original.list[(i*11)%original.list.size()];
  const u32 n=min(file.sz,u32(sizeof(ref))),pos=file.off+(file.sz-n)/2;
  if(!n||!original.read(pos,ref,n))return false;
  s.current.profile.coins=37+i;
  s.other.profile.coins=5000-i;
  if(!disk.request(s)||!disk.writer||s.writes!=i)return false;
  if(disk.pending())++overlapping;
  Bank live;
  if(!live.open("materials")||live.list.size()!=original.list.size()||
     !live.find(file.id)||!live.read(pos,copy,n)||memcmp(ref,copy,n))return false;
  if(i%32==0&&(!disk.read(last)||last.writes!=i||last.current.profile.coins!=37+int(i)||
     last.other.profile.coins!=5000-int(i)))return false;
 }
 if(!overlapping||!disk.close())return false;
 for(int slot=0;slot<=1;slot++){
  int wanted=rounds-slot;
  if(!disk.readOne(last,slot)||last.writes!=u32(wanted)||last.current.profile.coins!=37+wanted||
     last.other.profile.coins!=5000-wanted)return false;
 }
 // Only mutate the disposable files. An incomplete header cannot
 // identify the mirror. A complete matching header can recover the
 // newest write even if the body disappeared or its checksum fails.
 u8 full[16+sizeof(Save)]{};
 FileReader file;
 if(!file.open(disk.filename(0))||file.size()!=sizeof(full)||!file.read(0,full,sizeof(full))||
    file.read(sizeof(full),copy,1)||file.read(sizeof(full)-1,copy,2))return false;
 file.close();
 if(file.read(0,copy,1))return false;
 auto recover=[&](size_t n,unsigned wanted){
  if(writeFileExact(disk.filename(0),full,n)&&!disk.readOne(last,0)&&
     disk.read(last)&&disk.status==JournalStatus::Recovered&&disk.lastGood==1&&
     last.writes==wanted&&last.current.profile.coins==37+int(wanted)&&
     last.other.profile.coins==5000-int(wanted))return true;
  log("Journal recovery failed: bytes=%u expected=%u got=%u status=%d sibling=%d",
      unsigned(n),wanted,last.writes,int(disk.status),disk.lastGood);
  return false;
 };
 for(u32 n:{1u,15u,16u,17u,u32(sizeof(full)-1)})if(!recover(n,n<16?rounds-1:rounds))return false;
 full[23]^=1;
 if(!recover(sizeof(full),rounds))return false;
 full[23]^=1;
 // A broken mirror must not hide a healthy previous checkpoint.
 if(!writeFileExact(disk.recoveryPath(),full,1)||!recover(16,rounds-1))return false;
 u8 sibling[sizeof(full)]{};
 if(!file.open(disk.filename(1))||!file.read(0,sibling,sizeof(sibling)))return false;
 file.close();
 if(!writeFileExact(disk.filename(1),sibling,1)||disk.read(last)||
    disk.status!=JournalStatus::Damaged||disk.write(s)||s.writes!=rounds)return false;
 if(!writeFileExact(disk.recoveryPath(),full,sizeof(full))||!disk.read(last)||
    disk.status!=JournalStatus::Recovered||disk.lastGood!=-1||last.writes!=rounds||
    last.current.profile.coins!=37+int(rounds)||last.other.profile.coins!=5000-int(rounds))return false;
 // A newer format blocks saving and erasure even with a usable mirror.
 full[4]=6;
 if(!writeFileExact(disk.filename(0),full,sizeof(full))||!disk.read(last)||
    disk.status!=JournalStatus::Protected||disk.write(s)||disk.eraseProgress(s)||
    s.writes!=rounds)return false;
 full[4]=5;
 if(!writeFileExact(disk.filename(1),sibling,sizeof(sibling)))return false;
 log("Journal mirror: 2 short headers, 3 matched truncations, corrupt body, broken mirror, damaged pair, rescue and future format passed");
 // Older saves have a shorter payload. Test both supported prefixes
 // through the same Vita reader, without displaying the device settings.
 for(u32 version:{3u,4u}){
  const u32 n=version==3?offsetof(Save,last):offsetof(Save,other);
  const u32 fields[]={0x53554750u,version,n,checksum(full+16,n)};
  memcpy(full,fields,16);
  if(!writeFileExact(disk.filename(0),full,n+16)||!disk.read(last)||last.writes!=rounds||
     last.current.profile.coins!=37+int(rounds)||last.other.checkpoint!=Empty)return false;
 }
 if(!disk.write(s)||s.writes!=rounds+1||!disk.read(last)||last.writes!=s.writes||
    last.other.profile.coins!=5000-int(rounds))return false;
 log("Journal recovery: 5 truncations, checksum, EOF, v3 and v4 migration, v5 rewrite passed");
 log("Concurrent archives and journal passed, %u pairs, %u pending, both slots read back",rounds,overlapping);
 return true;
}
}
#endif
