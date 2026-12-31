#pragma once
#include "base.hpp"
#include <atomic>
namespace pg {
// One file reader writes a forward-only ring, and the decoder copies
// whole records out of it. A miss always uses the normal file reader.
// After the opening ends the owner retires the ring, then publishes
// immutable compressed prefixes in the same bytes. No GPU references.
class MovieBuffer{
 enum Phase:unsigned{Idle,Ready,Copying,Retired};
 std::atomic<unsigned> phase{Idle};
 std::atomic<u32> consumed{0},published{0};
 u32 base=0,length=0;
 u8* data=nullptr;
 u32 capacity=0,used=0;
 struct Range{u32 clip,first,end,index;};
 Range entries[24]{};
 std::atomic<unsigned> count{0};
public:
 void attach(u8* p,u32 bytes){data=p;capacity=bytes;}
 bool begin(u32 clip,u32 bytes){
  if(!data||!capacity||!clip||!bytes||bytes>0xffffffffu-clip||phase.load()!=Idle)return false;
  base=clip;length=bytes;
  phase.store(Ready,std::memory_order_release);return true;
 }
 // Only the producer calls pump. A speculative read may be in flight
 // when the consumer seeks ahead. Never expose a failed or partial read.
 template<class Reader> int pump(Reader& input){
  const auto state=phase.load(std::memory_order_relaxed);
  if(state==Idle||state==Retired)return 0;
  const u32 head=consumed.load(std::memory_order_acquire);
  const u32 next=max(head,published.load(std::memory_order_relaxed));
  if(!capacity||next>=length||next-head>=capacity)return 0;
  // Stay a chunk behind a full ring. Tiny reads here would defeat
  // the benefit of reading several pictures per transfer.
  if(capacity>=512u*1024u&&capacity-(next-head)<min(256u*1024u,length-next))return 0;
  const u32 at=next%capacity;
  const u32 bytes=min(256u*1024u,min(length-next,min(capacity-at,capacity-(next-head))));
  if(!input.read(base+next,data+at,bytes))return -1;
  published.store(next+bytes,std::memory_order_release);
  return 1;
 }
 bool drained()const{return consumed.load(std::memory_order_acquire)>=length;}
 // No waiting on the consumer. While the bytes are being copied, the
 // writer cannot reuse them or change the purpose of the buffer.
 bool copy(u32 clip,u32 offset,u32 bytes,Bytes& out){
  if(phase.load(std::memory_order_acquire)!=Ready||clip!=base||!bytes||
     offset>=length||bytes>length-offset||bytes>capacity)return false;
  unsigned prior=Ready;
  if(!phase.compare_exchange_strong(prior,Copying,std::memory_order_acquire))return false;
  bool ok=false;
  if(offset>=consumed.load(std::memory_order_relaxed)){
   u32 end=offset+bytes;
   if(end<=published.load(std::memory_order_acquire)){
    out.resize(bytes);
    u32 start=offset%capacity,n=min(bytes,capacity-start);
    memcpy(out.data(),data+start,n);
    if(bytes>n)memcpy(out.data()+n,data,bytes-n);
    ok=true;
   }
   consumed.store(end,std::memory_order_release);
  }
  phase.store(Ready,std::memory_order_release);return ok;
 }
 // The producer retries if a consumer is still copying the last packet.
 bool retire(){
  unsigned prior=phase.load(std::memory_order_acquire);
  if(prior==Copying)return false;
  return prior==Retired||phase.compare_exchange_strong(prior,Retired,std::memory_order_acq_rel);
 }
 const Range* find(u32 clip)const{
  const auto total=count.load(std::memory_order_acquire);
  for(unsigned i=0;i<total;++i)if(entries[i].clip==clip)return &entries[i];
  return nullptr;
 }
 template<class Reader> bool keep(Reader& input,u32 clip,u32 first,u32 bytes){
  const auto n=count.load(std::memory_order_relaxed);
  if(!data||!clip||!bytes||first>0xffffffffu-clip||bytes>0xffffffffu-clip-first||
     phase.load()!=Retired||n>=sizeof(entries)/sizeof(entries[0])||bytes>capacity-used||find(clip))return false;
  if(!input.read(clip+first,data+used,bytes))return false;
  entries[n]={clip,first,first+bytes,used};used+=bytes;
  count.store(n+1,std::memory_order_release);return true;
 }
 u32 until(u32 clip)const{
  const auto* r=find(clip);return r?r->end:0;
 }
 const u8* get(u32 clip,u32 offset,u32 bytes)const{
  const auto* r=find(clip);
  if(!r||!bytes||offset<r->first||offset>=r->end||bytes>r->end-offset)return nullptr;
  return data+r->index+(offset-r->first);
 }
 u32 size()const{return used;}
 unsigned records()const{return count.load();}
};
}
