#pragma once
#include "movie_runs.hpp"
#include <cassert>
namespace pg {
static void testMovieRuns(){
 // A cache miss or a full slot may fall back to the original JPEG.
 // Only store exact RGBA. Alpha and hidden RGB are both significant.
 constexpr u32 unit=32,maxGroups=65535;
 auto check=[](const Bytes& data){
  const u32 n=u32(data.size());
  for(u32 shift:{0u,1u,2u,3u}){
   Bytes scratch(n+8,17),decoded(n+8,91),source(n+8,47);
   memcpy(source.data()+shift,data.data(),n);
   u8* a=scratch.data()+shift;u8* b=decoded.data()+shift;
   auto wrote=MovieRuns::store(a,n,source.data()+shift,n);
   if(!wrote||wrote>=n)return false;
   if(!MovieRuns::load(b,n,a,wrote)||memcmp(b,data.data(),n))return false;
   if((shift&&decoded[shift-1]!=91)||decoded[n+shift]!=91)return false;
   if(MovieRuns::load(b,n,a,wrote-1)||MovieRuns::load(b,n,a,wrote+1)||
      MovieRuns::load(b,n-unit,a,wrote)||MovieRuns::load(b,n+unit,a,wrote))return false;
   if(shift&&scratch[shift-1]!=17)return false;
   if(scratch[n+shift]!=17||MovieRuns::store(a,wrote-1,source.data()+shift,n))return false;
   if(shift&&scratch[shift-1]!=17)return false;
   if(scratch[wrote+shift]!=17)return false;
   if(MovieRuns::store(a,wrote,source.data()+shift,n)!=wrote)return false;
   if(wrote<640)for(u32 t=0;t<wrote;t++)if(MovieRuns::load(b,n,a,t))return false;
  }
  return true;
 };
 assert(check(Bytes(32,100)));
 unsigned mixed=0;
 for(unsigned len:{2u,3u,4u,15u,32u,69u,130u,641u,maxGroups}){
  Bytes f(len*unit);
  for(unsigned i=0;i<len;i++)for(unsigned j=0;j<unit;j++)
   f[unit*i+j]=u8((i%5==1||i%5==4)?(29*j+i):(i/3+j%4*63));
  assert(check(f));++mixed;
  if(len<=641)for(u32 sample=0;sample<32;sample++){
   Bytes varied(len*unit,0x83);
   varied[32+sample]=0x84;
   assert(check(varied));++mixed;
  }
 }
 Bytes noisy(32*23),scratch(noisy.size()+8,0);
 for(u32 i=0;i<noisy.size();i++)noisy[i]=u8(i);
 assert(!MovieRuns::store(scratch.data(),noisy.size(),noisy.data(),noisy.size()));
 assert(!MovieRuns::store(scratch.data(),32,noisy.data(),31));
 assert(!MovieRuns::store(scratch.data(),32,noisy.data(),(maxGroups+1)*32));
 assert(!MovieRuns::load(noisy.data(),32,scratch.data(),4));
 scratch[0]=255;scratch[1]=255;
 assert(!MovieRuns::load(noisy.data(),32,scratch.data(),16));
 scratch[3]=255;
 assert(!MovieRuns::load(noisy.data(),32,scratch.data(),16));
 printf("RGBA runs: %u mixtures, exact 4 alignments, bounded fallback and truncations passed\n",mixed);
}
}
