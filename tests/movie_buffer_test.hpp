// Same byte protocol used by the opening decoder. No game files involved.
#pragma once
#include "movie_buffer.hpp"
#include <atomic>
#include <thread>
#include <cassert>
namespace pg {
static void testMovieBuffer(){
 struct Reader{
  bool fail=false;
  static u8 at(u32 p){return u8((p*71u)^(p>>3)^(p>>16));}
  bool read(u32 p,void* out,u32 n){
   auto* q=static_cast<u8*>(out);
   for(u32 j=0;j<n;++j)q[j]=at(p+j);
   return !fail;
  }
 } file;
 const u32 base=0x1875016,size=478395;
 auto matches=[&](const u8* p,u32 at,u32 n){
  if(!p)return false;
  for(u32 i=0;i<n;++i)if(p[i]!=file.at(base+at+i))return false;
  return true;
 };
 {
  MovieBuffer empty;
  Bytes dst;
  assert(!empty.begin(base,size)&&!empty.copy(base,0,3,dst));
  assert(empty.retire()&&!empty.keep(file,base,0,100));
 }
 {
  MovieBuffer ring;Bytes mem(320),dst;ring.attach(mem.data(),u32(mem.size()));
  assert(!ring.begin(0,0)&&!ring.begin(0xffffffffu,5));
  assert(ring.begin(base,size));
  assert(!ring.keep(file,base,0,20));
  assert(ring.pump(file)==1&&ring.pump(file)==0);
  assert(!ring.copy(base+1,0,123,dst));
  assert(!ring.copy(base,0,0,dst));
  assert(!ring.copy(base,size-1,2,dst));
  assert(ring.copy(base,0,233,dst)&&matches(dst.data(),0,233));
  assert(ring.pump(file)==1);
  assert(ring.copy(base,233,312,dst)&&matches(dst.data(),233,312));
  assert(!ring.copy(base,100,30,dst)); // A rewind is served by the regular reader.
  assert(!ring.copy(base,9080,5,dst)); // The fallback advances the read head.
  assert(ring.pump(file)==1&&ring.pump(file)==1);
  assert(ring.copy(base,9085,306,dst)&&matches(dst.data(),9085,306));
  file.fail=true;
  assert(ring.pump(file)==-1&&!ring.copy(base,9391,48,dst));
  assert(ring.retire()&&!ring.copy(base,0,20,dst));
  assert(!ring.keep(file,base,31,104)&&!ring.get(base,31,104));
  file.fail=false;
  assert(ring.keep(file,base,31,104));
  assert(ring.pump(file)==0); // Active prefixes must never be refilled as a ring.
  assert(ring.until(base)==135&&matches(ring.get(base,48,22),48,22));
  assert(!ring.get(base,30,1)&&!ring.get(base,131,5)&&!ring.get(base,0xffffffffu,99));
  assert(!ring.keep(file,base,0,50)&&!ring.keep(file,base+1,0,217));
  assert(!ring.keep(file,0xffffff00u,245,20));
  assert(ring.keep(file,base+1024,65,216));
  assert(matches(ring.get(base+1024,65,216),1024+65,216));
  assert(matches(ring.get(base,31,104),31,104));
 }
 {
  MovieBuffer ring;Bytes mem(12283),dst;
  ring.attach(mem.data(),u32(mem.size()));assert(ring.begin(base,size));
  u32 at=0;int packets=0;
  while(at<size){
   while(ring.pump(file)>0){}
   u32 n=min(1+(at*173u+673u)%2593u,size-at);
   assert(ring.copy(base,at,n,dst)&&matches(dst.data(),at,n));
   ++packets;at+=n;
  }
  assert(ring.pump(file)==0&&ring.retire());
  assert(packets>300);
 }
 // Coalesce short requests and cross the real 256 KiB chunk boundary.
 {
  MovieBuffer ring;Bytes mem(524288),dst;
  ring.attach(mem.data(),u32(mem.size()));assert(ring.begin(base,1600000));
  assert(ring.pump(file)==1&&ring.pump(file)==1);
  assert(ring.copy(base,0,500,dst)&&ring.pump(file)==0);
  assert(ring.copy(base,500,299500,dst)&&matches(dst.data(),500,299500));
  assert(ring.pump(file)==1);
  assert(ring.copy(base,300000,450000,dst)&&matches(dst.data(),300000,450000));
  assert(ring.retire());
 }
 int verified=0;
 for(unsigned trial=0;trial<40;trial++){
  MovieBuffer ring;Bytes mem(4096+trial*7),dst;
  ring.attach(mem.data(),u32(mem.size()));assert(ring.begin(base,size));
  std::atomic<bool> end{false},began{false};
  std::thread consumer([&]{
   u32 at=0;
   while(at<size&&!end.load()){
    u32 n=min(127u+((at+trial*73u)%1221u),size-at);
    if(ring.copy(base,at,n,dst)){assert(matches(dst.data(),at,n));++verified;}
    at+=n;began.store(true);
    if((at&1)==0)std::this_thread::yield();
   }
   end.store(true);
  });
  assert(ring.pump(file)>=0);
  while(!began.load())std::this_thread::yield();
  for(int j=0;j<175&&!end.load();++j){assert(ring.pump(file)>=0);std::this_thread::yield();}
  while(!ring.retire())std::this_thread::yield();
  assert(ring.keep(file,base,31,u32(mem.size())));
  end.store(true);consumer.join();
  assert(!ring.copy(base,31,25,dst));
  assert(matches(ring.get(base,31,32),31,32));
 }
 printf("Opening ring: 478395-byte sequence, rewind, seek, failed IO, capacity, 40 concurrent retirements, %d racing matches\n",verified);
}
}
