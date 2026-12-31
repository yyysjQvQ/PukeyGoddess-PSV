#pragma once
#include "base.hpp"
#include <atomic>
namespace pg {
// The entrance repeats these 28 brushes twice. The illustration worker
// reads them once, in file order, between higher priority requests. A
// reader can only see complete, immutable records. GPU textures still
// follow the usual upload and eviction rules.
class WaveCache{
 std::array<Bank::Entry,28> order{};
 std::array<Bytes,28> data{};
 std::atomic<unsigned> published{0};
 unsigned count=0;
public:
 void plan(const Bank& input){
  if(count)return;
  unsigned left=384u*1024u;
  for(unsigned i=0;i<order.size();++i){
   const auto* entry=input.find(tag(fmt("wave%u",i)));
   if(!entry||entry->sz<=8||entry->sz>left)continue;
   left-=entry->sz;
   order[count++]=*entry;
  }
  std::sort(order.begin(),order.begin()+count,[](const auto& a,const auto& b){return a.off<b.off;});
 }
 // Only the producer calls plan, pending and readNext.
 bool pending()const{return published.load(std::memory_order_relaxed)<count;}
 void readNext(Bank& input){
  const unsigned n=published.load(std::memory_order_relaxed);
  if(n>=count)return;
  const auto& item=order[n];
  data[n].resize(item.sz);
  if(!input.read(item.off,data[n].data(),item.sz))data[n].clear();
  published.store(n+1,std::memory_order_release);
 }
 const Bytes* find(u32 id)const{
  const auto end=published.load(std::memory_order_acquire);
  for(unsigned i=0;i<end;++i)
   if(order[i].id==id&&!data[i].empty())return &data[i];
  return nullptr;
 }
};
}
