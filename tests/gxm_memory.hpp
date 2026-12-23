#pragma once
#include <cstdint>
#include <map>
namespace gpucheck {
// A mapping must still be the same allocation at the time of a draw.
// Keep counts in completed GXM scenes, not CPU ticks or scanout frames.
class Memory {
 struct Region{uint64_t end; unsigned rights,id,until;};
 std::map<uint32_t,Region> live;
 unsigned next=0;
 Region* find(uint32_t p){
  auto it=live.upper_bound(p);
  if(it==live.begin())return nullptr;
  --it;
  return p<it->second.end?&it->second:nullptr;
 }
public:
 bool map(uint32_t p,uint32_t bytes,unsigned rights){
  const uint64_t end=uint64_t(p)+bytes;
  if(!p||!bytes||end>(uint64_t(1)<<32))return false;
  auto it=live.lower_bound(p);
  if(it!=live.end()&&it->first<end)return false;
  if(it!=live.begin()&&std::prev(it)->second.end>p)return false;
  live.emplace_hint(it,p,Region{end,rights,++next,0});
  return true;
 }
 unsigned binding(uint32_t p){auto*r=find(p);return r?r->id:0;}
 bool read(uint32_t p,uint32_t bytes,unsigned completed,unsigned bindingId=0){
  auto*r=find(p);
  if(!r||!bytes||bytes>r->end-p||!(r->rights&1u)||(bindingId&&bindingId!=r->id))return false;
  r->until=completed+1;
  return true;
 }
 bool unmap(uint32_t p,unsigned completed){
  auto it=live.find(p);
  if(it==live.end()||it->second.until>completed)return false;
  live.erase(it);return true;
 }
 unsigned size()const{return unsigned(live.size());}
};
}
