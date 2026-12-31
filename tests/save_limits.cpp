// Deterministic write faults. No disk volume is filled or reformatted.
#include "save_io.hpp"
#include <cassert>
#include <cstdio>
using namespace pg;
namespace {
constexpr int full=int(0x8001001cu),denied=int(0x8001000du),io=int(0x80010005u);
struct Medium{
 u64 freeBytes=0;
 Bytes data;
 size_t pos=0,chunk=83;
 int opens=0,truncations=0,closes=0,openError=0,flushError=0,closeError=0;
 int failAfter=-1,seekError=0,zeroAfter=-1;
 bool live=false;
 int open(bool truncate){
  ++opens;if(openError)return openError;
  assert(!live);live=true;pos=0;
  if(truncate){freeBytes+=data.size();data.clear();++truncations;}
  return 0;
 }
 int64_t seekEnd(){
  assert(live);if(seekError)return seekError;
  return pos=data.size();
 }
 int seekStart(){assert(live);pos=0;return 0;}
 int put(const u8* p,u32 n){
  assert(live);
  if(failAfter>=0&&pos>=size_t(failAfter))return io;
  if(zeroAfter>=0&&pos>=size_t(zeroAfter))return 0;
  size_t take=size_t(std::min<u64>(std::min<size_t>(n,chunk),data.size()-pos+freeBytes));
  if(!take)return full;
  if(pos+take>data.size()){freeBytes-=pos+take-data.size();data.resize(pos+take);}
  memcpy(data.data()+pos,p,take);pos+=take;
  return int(take);
 }
 int flush(){assert(live);return flushError;}
 int close(){assert(live);++closes;live=false;return closeError;}
};
}
int main(){
 const u64 gb=1024ull*1024*1024;
 const Bytes payload(832,0xa7);
 FileFault f;
 auto save=[&](Medium& card){return saveio::writeExact(card,payload.data(),u32(payload.size()),true,f);};
 int tests=0;
 char info[100];
 for(u64 left:{u64(0),u64(2000000000),2*gb-1,2*gb,2*gb+1,4*gb-1,4*gb,4*gb+1,128*gb,~u64(0)}){
  saveio::describeSpace(info,0,~u64(0),left);
  assert(string(info)=="free="+std::to_string(left)+" total=18446744073709551615");
 }
 saveio::describeSpace(info,io,4*gb,0);assert(string(info)=="free=? total=? query=0x80010005");
 saveio::describeSpace(info,0,gb,2*gb);assert(string(info)=="free=? total=? query=0x00000000");
 saveio::describeSpace(info,0,0,0);assert(string(info)=="free=? total=? query=0x00000000");
 printf("Capacity log PASS 10 exact uint64 counts, 3 unavailable results.\n");
 for(u64 left:{u64(832),u64(8192),u64(2000000000),2*gb-1,2*gb,2*gb+1,4*gb-1,4*gb,4*gb+1,128*gb}){
  Medium card;card.freeBytes=left;
  assert(save(card)&&card.data==payload&&card.freeBytes==left-832&&!f.stage);
  assert(!card.live&&!card.truncations&&card.closes==1);
  card.data[831]=0;
  assert(save(card)&&card.data==payload&&card.freeBytes==left-832&&!f.stage);
  assert(!card.live&&!card.truncations&&card.closes==2);
  tests+=2;
 }
 for(u64 left:{u64(0),u64(1),u64(831)}){
  Medium card;card.freeBytes=left;
  assert(!save(card)&&f.code==full&&f.bytes==left&&!card.live);
  assert(!strcmp(f.stage,"write")&&saveio::classify(f.code)==SaveIssue::Full);
  card.freeBytes=832-left;
  assert(save(card)&&card.data==payload&&!card.live&&card.freeBytes==0);
  assert(save(card)&&!card.truncations&&card.freeBytes==0&&card.data==payload);
  tests+=3;
 }
 {
  Medium card;card.freeBytes=2*gb;card.openError=denied;
  assert(!save(card)&&!card.live&&!card.closes&&!strcmp(f.stage,"open")&&saveio::classify(f.code)==SaveIssue::Access);
  card.openError=io;
  assert(!save(card)&&saveio::classify(f.code)==SaveIssue::Write);
  card.openError=int(0x8001000cu); // Low RAM and full storage are different errors.
  assert(!save(card)&&saveio::classify(f.code)==SaveIssue::Write);
  card.openError=int(0x80010018u);
  assert(!save(card)&&saveio::classify(f.code)==SaveIssue::Write);
  card.openError=0;card.zeroAfter=166;
  assert(!save(card)&&f.bytes==166&&!f.code&&!card.live&&saveio::classify(f.code)==SaveIssue::Write);
  card.zeroAfter=-1;card.failAfter=249;
  assert(!save(card)&&f.code==io&&f.bytes==249&&!card.live&&saveio::classify(f.code)==SaveIssue::Write);
  card.failAfter=-1;card.flushError=full;
  assert(!save(card)&&f.code==full&&!strcmp(f.stage,"flush")&&!card.live);
  card.flushError=0;card.closeError=io;
  assert(!save(card)&&f.code==io&&!strcmp(f.stage,"close")&&!card.live);
  card.closeError=0;card.data.resize(950);card.seekError=io;
  assert(!save(card)&&!card.live&&card.data.size()==950&&card.truncations==0&&!strcmp(f.stage,"length"));
  card.seekError=0;
  assert(save(card)&&card.truncations==1&&card.data==payload&&!card.live&&!f.stage);
  card.failAfter=0;card.closeError=full;
  assert(!save(card)&&!strcmp(f.stage,"write")&&f.bytes==0&&f.code==io&&!card.live&&card.data==payload);
  tests+=11;
 }
 printf("Virtual media PASS cases=%d writes tested across 2 GB, 2 and 4 GiB boundaries, up to 128 GiB. ENOSPC, access, memory, handles, short writes, seek, flush and close.\n",tests);
}
