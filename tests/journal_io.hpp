#pragma once
#include "store.hpp"
#include <cstddef>
#ifdef __vita__
#include <vitasdk.h>
namespace pg {
// Exercise the transition where main opens the materials archive while
// the journal thread creates, closes and re-opens a save. Only test data
// below the named subdirectory is used. Keep the two real slots untouched.
static bool concurrentJournal(){
 Storage disk;
 const string path=string(userdir)+"io-test";
 sceIoMkdir(path.c_str(),0777);
 disk.directory=path+"/";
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
 // Truncate only the disposable test file. An incomplete header or body
 // and an invalid checksum must all leave the older slot readable.
 u8 full[16+sizeof(Save)]{};
 FileReader file;
 if(!file.open(disk.filename(0))||file.size()!=sizeof(full)||!file.read(0,full,sizeof(full))||
    file.read(sizeof(full),copy,1)||file.read(sizeof(full)-1,copy,2))return false;
 file.close();
 if(file.read(0,copy,1))return false;
 auto recover=[&](size_t n){
  return writeFileExact(disk.filename(0),full,n)&&!disk.readOne(last,0)&&
    disk.read(last)&&last.writes==rounds-1&&last.current.profile.coins==37+int(rounds)-1;
 };
 for(u32 n:{1u,15u,16u,17u,u32(sizeof(full)-1)})if(!recover(n))return false;
 full[23]^=1;
 if(!recover(sizeof(full)))return false;
 full[23]^=1;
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
