#pragma once
#include "action_window.hpp"
// Compare against an independent byte stream. Deliberately corrupt the first
// part of an unsuccessful transfer to exercise eviction on a failed wrap.
namespace pg::windowTest {
struct Source{
 Bytes data;u32 base=293;bool fault=false;
 int calls=0;
 bool read(u32 at,void*out,u32 n){
  assert(at>=base&&n&&n<=ActionWindow::chunk);
  at-=base;assert(at<=data.size()&&n<=data.size()-at);
  ++calls;
  memcpy(out,data.data()+at,fault?(n+1)/2:n);
  return !fault;
 }
};
inline void run(){
 constexpr u32 cap=ActionWindow::capacity,chunk=ActionWindow::chunk;
 constexpr u32 prefix=27351,size=4*cap+150037;
 Source source;source.data.resize(size);
 u32 seed=503833;
 for(auto& c:source.data){seed=seed*1664525u+1013904223u;c=u8(seed>>24);}
 ActionWindow cache;
 Bytes temp;
 auto match=[&](u32 at,u32 n){
  const u8* p=cache.get(source.base,at,n,temp);
  assert(p&&!memcmp(p,source.data.data()+at,n));
 };
 assert(!cache.get(source.base,0,1,temp));
 assert(!cache.start(0,prefix)&&!cache.start(source.base,cap));
 assert(cache.start(source.base,prefix));
 while(cache.end<cap)assert(cache.extend(source,cap,prefix));
 match(prefix,cap-prefix);
 assert(!cache.get(source.base,prefix-1,2,temp)&&!cache.get(source.base,cap-1,2,temp));
 assert(!cache.get(source.base+1,prefix,10,temp)&&!cache.get(source.base,prefix,0,temp));
 assert(!cache.get(source.base,prefix,0xffffffffu,temp)&&!cache.get(source.base,0xffffffffu,3,temp));
 int calls=source.calls;
 assert(!cache.extend(source,size,chunk-1)&&!cache.extend(source,size,cap+1));
 assert(source.calls==calls);
 source.fault=true;
 assert(!cache.extend(source,size,chunk));
 assert(!cache.get(source.base,prefix,1,temp)&&cache.end==cap);
 match(chunk,cap-chunk);
 source.fault=false;
 assert(cache.extend(source,size,chunk));
 match(cap-1299,66211);
 int checks=0;
 for(u32 at=chunk;at<size;){
  seed=seed*1664525u+1013904223u;
  u32 n=min(size-at,1435u+(seed%92437u));
  match(at,n);++checks;at+=n;
  cache.extend(source,size,at);
 }
 assert(cache.end==size&&cache.first==size-cap);
 assert(!cache.get(source.base,size-cap-1,1,temp));
 match(size-cap,cap);match(size-1,1);
 assert(cache.start(source.base,prefix)&&cache.first==prefix&&cache.end==prefix);
 assert(!cache.get(source.base,size-1,1,temp));
 assert(cache.extend(source,cap,prefix));
 match(prefix,chunk);
 source.base+=20000000;
 assert(cache.start(source.base,prefix)&&!cache.get(source.base,prefix,1,temp));
 assert(cache.extend(source,cap,prefix));
 match(prefix,chunk);
 assert(!cache.get(source.base-20000000,prefix,3,temp));
 printf("Action cache: %d reads checked, four wraps, interrupted transfer, replay and clip change passed\n",checks);
 // A clip may start without a primed prefix or jump past the end of one.
 // Keep at most four full chunks plus a final partial lead when following.
 // Begin again behind the just-consumed picture on a seek or short read.
 ActionWindow live;
 auto valid=[&](u32 offset,u32 length){
  auto* p=live.get(source.base,offset,length,temp);
  assert(p&&!memcmp(p,source.data.data()+offset,length));
 };
 const u32 first=cap*2+37;
 calls=source.calls;
 assert(!live.follow(source,0,size,first)&&!live.follow(source,source.base,size,size));
 assert(!live.follow(source,source.base,0xffffffffu,first)&&source.calls==calls);
 assert(live.follow(source,source.base,size,first));
 valid(first,chunk);
 for(int i=1;i<4;i++)assert(live.follow(source,source.base,size,first));
 assert(!live.follow(source,source.base,size,first)&&source.calls==calls+4);
 valid(first,4*chunk);
 assert(live.follow(source,source.base,size,first+1));
 valid(first+1,5*chunk-1);
 assert(live.follow(source,source.base,size,first+6*chunk));
 assert(!live.get(source.base,first,1,temp));
 valid(first+6*chunk,chunk);
 assert(live.follow(source,source.base,size,first+2*chunk));
 valid(first+2*chunk,chunk);
 const u32 nearWrap=3*cap-17;
 assert(live.follow(source,source.base,size,nearWrap));
 valid(nearWrap,17);
 assert(!live.get(source.base,nearWrap,18,temp));
 assert(live.follow(source,source.base,size,nearWrap));
 valid(nearWrap,chunk+17);
 source.fault=true;
 assert(!live.follow(source,source.base,size,nearWrap+13));
 assert(!live.get(source.base,nearWrap,chunk+18,temp));
 source.fault=false;
 assert(live.follow(source,source.base,size,nearWrap+13));
 valid(nearWrap,2*chunk+17);
 source.base+=20000000;
 assert(live.follow(source,source.base,size,size-17));
 valid(size-17,17);
 assert(!live.get(source.base-20000000,nearWrap,12,temp));
 printf("Quick cache: bounded reads, wrap, partial read, seeks and clip change passed\n");

}
}
