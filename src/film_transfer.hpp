#pragma once
#include "gpu.hpp"
namespace pg {
#include "film_coverage.inc"
struct FilmTransfer {
 // A fully opaque source border can only hide the table if the sparse
 // draw itself covers that border. FilmPieces are 4x4 tiles. Require a
 // non-overlapping cover of all 14 or 7 tiles at each edge (56
 // or 28 texels respectively), including the sampling neighbours.
 static bool spansInset(const FilmMask& m,int border=Tex::border){
  if(!Tex::scissor(border))return false;
  if(m.w!=768||m.h!=432||!m.n||m.n>20||
     m.begin+m.n>int(std::size(filmPieces)))return false;
  constexpr int width=192,height=108;
  const int pad=border==Tex::border?14:7;
  int area=0;
  for(int i=0;i<m.n;++i){
   const auto& a=filmPieces[m.begin+i];
   if(a.right>width||a.bottom>height||a.left>=a.right||a.top>=a.bottom)return false;
   for(int j=0;j<i;++j){
    const auto& b=filmPieces[m.begin+j];
    if(a.left<b.right&&a.right>b.left&&a.top<b.bottom&&a.bottom>b.top)return false;
   }
   const int innerW=max(0,min(width-pad,int(a.right))-max(pad,int(a.left)));
   const int innerH=max(0,min(height-pad,int(a.bottom))-max(pad,int(a.top)));
   area+=(a.right-a.left)*(a.bottom-a.top)-innerW*innerH;
  }
  return area==width*height-(width-2*pad)*(height-2*pad);
 }
 static constexpr int limit=gpu::filmCopyLimit;
 gpu::FilmRect boxes[limit];
 int count=0,pixels=0;
 bool plan(const FilmMask& m){
  count=pixels=0;
  if(!m.n||m.n>20||m.begin+m.n>int(std::size(filmPieces))||
     !m.w||!m.h||m.w>gpu::filmSurfaceW||m.h>gpu::filmSurfaceH)return false;
  // Split at vertical edges only. Each horizontal interval is an
  // exact union of the old padded copy rectangles. Sort once by left
  // edge, then fuse identical spans on adjacent bands. No allocation.
  gpu::FilmRect input[20];
  int y=m.h;
  for(int i=0;i<m.n;++i){
   const auto& r=filmPieces[m.begin+i];
   const gpu::FilmRect box={max(0,(4*r.left-3)&~15),max(0,4*r.top-3),
                           min(int(m.w),(4*r.right+18)&~15),min(int(m.h),4*r.bottom+3)};
   if(box.x0>=box.x1||box.y0>=box.y1)return false;
   int at=i;
   while(at&&input[at-1].x0>box.x0){input[at]=input[at-1];--at;}
   input[at]=box;y=min(y,box.y0);
  }
  while(y<m.h){
   int bottom=m.h;
   for(int i=0;i<m.n;++i){
    const auto& b=input[i];
    if(b.y0>y)bottom=min(bottom,b.y0);
    else if(b.y1>y)bottom=min(bottom,b.y1);
   }
   auto append=[&](int left,int right){
    pixels+=(right-left)*(bottom-y);
    for(int k=count-1;k>=0;--k){
     auto& b=boxes[k];
     if(b.y1==y&&b.x0==left&&b.x1==right){b.y1=bottom;return true;}
    }
    if(count==limit)return false;
    boxes[count++]={left,y,right,bottom};return true;
   };
   int left=0,right=0;
   for(int i=0;i<m.n;++i){
    const auto& b=input[i];
    if(b.y0>y||b.y1<=y)continue;
    if(b.x0>right){
     if(right&&!append(left,right))return false;
     left=b.x0;
    }
    right=max(right,b.x1);
   }
   if(right&&!append(left,right))return false;
   y=bottom;
  }
  return count>0&&pixels*100<m.w*m.h*85;
 }
};
}
