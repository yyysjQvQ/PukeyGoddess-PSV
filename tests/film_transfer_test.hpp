#pragma once
#include "film_transfer.hpp"
// The slow reference marks every 16-texel write lane touched by a
// padded drawing rectangle. Reject holes, duplicate writes and any
// source that could address a pixel outside this frame.
static void testFilmTransfer(){
 using namespace pg;
 FilmTransfer plan;
 FilmMask bad{};
 assert(!plan.plan(bad));
 bad=filmMasks[0];bad.begin=65535;assert(!plan.plan(bad));
 bad=filmMasks[0];bad.n=21;assert(!plan.plan(bad));
 bad=filmMasks[0];bad.h=545;assert(!plan.plan(bad));
 // A verified decoded border is insufficient if a sparse draw leaves
 // a hole. Compare coverage of real 4x4 tiles with the area shortcut.
 assert(!FilmTransfer::spansInset(bad));
 assert(!FilmTransfer::spansInset(filmMasks[0],0)&&!FilmTransfer::spansInset(filmMasks[0],48));
 bool withFrame=false,withoutFrame=false;
 Bytes filled(192*108);
 for(const auto& mask:filmMasks){
  bool expected=mask.w==768&&mask.h==432;
  if(expected){
   std::fill(filled.begin(),filled.end(),0);
   for(int j=0;j<mask.n;++j){
    const auto& r=filmPieces[mask.begin+j];
    for(int y=r.top;y<r.bottom;++y)for(int x=r.left;x<r.right;++x)
     filled[y*192+x]=1;
   }
   for(int y=0;y<108;++y)for(int x=0;x<192;++x)
    if((x<14||y<14||x>=178||y>=94)&&!filled[y*192+x])expected=false;
   withFrame|=expected;withoutFrame|=!expected;
  }
  assert(FilmTransfer::spansInset(mask)==expected);
  bool smaller=mask.w==768&&mask.h==432;
  if(smaller)for(int y=0;y<108;++y)for(int x=0;x<192;++x)
   if((x<7||y<7||x>=185||y>=101)&&!filled[y*192+x])smaller=false;
  assert(FilmTransfer::spansInset(mask,32)==smaller);
 }
 assert(withFrame&&withoutFrame);
 int eligible=0,partial=0,overlap=0;
 u64 transferred=0,before=0;
 Bytes tiles(gpu::filmSurfaceH*48);
 for(const auto& mask:filmMasks){
  std::fill(tiles.begin(),tiles.end(),0);
  int w=mask.w,h=mask.h;
  assert(w>0&&w<=768&&h>0&&h<=gpu::filmSurfaceH);
  int original=0;
  for(int i=0;i<mask.n;++i){
   auto p=filmPieces[mask.begin+i];
   const int x0=max(0,p.left*4-3)/16,x1=min((w+15)/16,(p.right*4+18)/16);
   const int y0=max(0,p.top*4-3),y1=min(h,p.bottom*4+3);
   for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
    tiles[48*y+x]=1;original+=min(16,w-16*x);
   }
  }
  if(original*100<w*h*85)++eligible;
  before+=original*100<w*h*85?original:w*h;
  if(!plan.plan(mask)){transferred+=w*h;continue;}
  ++partial;int total=0;
  assert(plan.count>0&&plan.count<=FilmTransfer::limit);
  for(int i=0;i<plan.count;++i){
   auto b=plan.boxes[i];
   assert(b.x0>=0&&b.x1<=w&&b.x0<b.x1&&b.y0>=0&&b.y1<=h&&b.y0<b.y1);
   assert(b.x0%16==0&&(b.x1==w||b.x1%16==0));
   for(int y=b.y0;y<b.y1;++y)for(int x=b.x0;x<b.x1;x+=16){
    auto& t=tiles[y*48+x/16];
    assert(t!=0);if(t==2)++overlap;t=2;
   }
   total+=(b.x1-b.x0)*(b.y1-b.y0);
  }
  assert(total==plan.pixels&&std::find(tiles.begin(),tiles.end(),1)==tiles.end());
  transferred+=total;
 }
 printf("Film rows %d -> %d of %zu, %d repeated lanes, %llu -> %llu pixels\n",eligible,partial,std::size(filmMasks),
   overlap,(unsigned long long)before,(unsigned long long)transferred);
 fflush(stdout);
 assert(!overlap&&partial>=eligible&&transferred<before);
}
