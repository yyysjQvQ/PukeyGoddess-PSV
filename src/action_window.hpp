#pragma once
#include "base.hpp"
#include <new>
namespace pg {
// One decoder owns the compressed bytes. Positions refer to the original
// clip throughout. Only the storage index wraps at the end of the array.
struct ActionWindow {
 static constexpr u32 capacity=3u*1024u*1024u,chunk=128u*1024u;
 std::unique_ptr<u8[]> data;
 u32 base=0,first=0,end=0;
 bool disabled=false;
 bool reserve(){
  if(!data&&!disabled){
   data.reset(new(std::nothrow)u8[capacity]);
   disabled=!data;
  }
  return bool(data);
 }
 bool start(u32 clip,u32 begin){
  if(!clip||begin>=capacity||!reserve())return false;
  // Restart on rewind if any of the original prefix has been replaced.
  if(clip!=base||begin<first||end>capacity){
   base=clip;first=end=begin;
  }
  return true;
 }
 template<class Source>
 bool extend(Source& file,u32 length,u32 consumed){
  if(!data||consumed<first||consumed>end||end>=length)return false;
  const u32 at=end%capacity,n=min(chunk,min(capacity-at,length-end));
  if(n>capacity-(end-consumed)||length>0xffffffffu-base)return false;
  // A short transfer may overwrite the start of the old window. Retire
  // those bytes before I/O, but only publish the new end on success.
  if(end+n>capacity)first=max(first,end+n-capacity);
  if(!file.read(base+end,data.get()+at,n))return false;
  end+=n;return true;
 }
 // A quick press can bypass the initial preload. Start from the next
 // picture, even on a seek past the old window. Keep this speculative
 // lead under 640 KiB. A longer primed prefix is simply allowed to drain.
 template<class Source>
 bool follow(Source& file,u32 clip,u32 length,u32 consumed){
  if(!clip||consumed>=length||length>0xffffffffu-clip||!reserve())return false;
  if(clip!=base||consumed<first||consumed>end){
   base=clip;first=end=consumed;
  }
  if(end-consumed>=4*chunk)return false;
  return extend(file,length,consumed);
 }
 const u8* get(u32 clip,u32 offset,u32 bytes,Bytes& scratch)const{
  if(!bytes||base!=clip||offset<first||offset>=end||bytes>end-offset)return nullptr;
  const u32 at=offset%capacity,tail=capacity-at;
  if(bytes<=tail)return data.get()+at;
  // Only a JPEG + alpha record spanning the wrap needs a contiguous copy.
  scratch.resize(bytes);
  memcpy(scratch.data(),data.get()+at,tail);
  memcpy(scratch.data()+tail,data.get(),bytes-tail);
  return scratch.data();
 }
};
}
