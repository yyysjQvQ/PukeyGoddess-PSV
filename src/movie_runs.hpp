#pragma once
#include "base.hpp"
#ifdef __vita__
#include <arm_neon.h>
#endif
namespace pg {
// Lossless storage for the optional predecoded cel pool. No on-disk
// format changes. Each token gives the number of literal 8-pixel groups
// followed by groups of a single RGBA colour. Groups can span rows.
// A description is published only after it fits and saves memory.
struct MovieRuns{
 static constexpr u32 unit=32,maxBytes=65535u*unit;
 static u32 word(const u8* p){u32 x;memcpy(&x,p,4);return x;}
 static void put(u8* p,u32 x){memcpy(p,&x,4);}
 static bool flat(const u8* p,u32 c){
  return word(p+28)==c&&word(p)==c&&word(p+4)==c&&word(p+8)==c&&
         word(p+12)==c&&word(p+16)==c&&word(p+20)==c&&word(p+24)==c;
 }
 static u32 store(u8* target,u32 cap,const u8* source,u32 bytes){
  if(!bytes||bytes>maxBytes||bytes%unit)return 0;
  if(cap>=bytes)cap=bytes-1;
  u32 used=0,from=0;
  while(from<bytes){
   u32 j=from,c=0;
   while(j<bytes){
    c=word(source+j);
    if(flat(source+j,c))break;
    j+=unit;
   }
   const u32 n=j-from;
   const u32 first=j;
   if(j<bytes){
    j+=unit;
    while(j<bytes&&flat(source+j,c))j+=unit;
   }
   const u32 repeat=(j-first)/unit;
   const u32 size=4+n+(repeat?4:0);
   if(size>cap-used)return 0;
   put(target+used,n/unit|(repeat<<16));
   if(n)memcpy(target+used+4,source+from,n);
   if(repeat)put(target+used+4+n,c);
   used+=size;from=j;
  }
  return used;
 }
 static bool load(u8* target,u32 bytes,const u8* source,u32 length){
  if(!bytes||bytes>maxBytes||bytes%unit||length>=bytes||length%4)return false;
  while(bytes){
   if(length<4)return false;
   u32 token=word(source);length-=4;source+=4;
   if(!token)return false;
   u32 n=(token&65535u)*unit,span=(token>>16)*unit;
   if(n+span>bytes||n+(span?4:0)>length)return false;
   bytes-=n+span;
   if(n){
    memcpy(target,source,n);
    source+=n;target+=n;length-=n;
   }
   if(span){
    u32 c=word(source);length-=4;source+=4;
#ifdef __vita__
    const auto v=vreinterpretq_u8_u32(vdupq_n_u32(c));
    for(;span;span-=unit,target+=unit){
     vst1q_u8(target,v);vst1q_u8(target+16,v);
    }
#else
    for(;span;span-=4,target+=4)put(target,c);
#endif
   }
  }
  return length==0;
 }
};
}
