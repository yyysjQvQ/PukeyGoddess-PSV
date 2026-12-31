#pragma once
#include "gpu.hpp"
namespace pg {
// Bottle cutouts on the far wall. All source texels that can be sampled
// are retained, including the neighbours used by bilinear filtering.
// No mipmaps or rescaling. The texture is filled only during room load.
struct Cabinet {
 static constexpr int side=256,columns=6,count=36,width=side*columns;
 static constexpr int height=224+112+136*4;
 static constexpr u32 maxVertices=192,maxIndices=324;
 struct Tile {int x,y,first,rows;};
 static constexpr Tile tile(int i){
  return {(i%columns)*side,i<6?0:i<12?224:336+(i/6-2)*136,
          i<6?16:i<12?76:60,i<6?224:i<12?112:136};
 }
 static int slot(u32 id){
  static constexpr u32 ids[count]={
   tag("T_CenterLowBottle_Front01"),tag("T_CenterLowBottle_Front02"),tag("T_CenterLowBottle_Rear01"),
   tag("T_CenterLowBottle_Rear02"),tag("T_CenterLowGlass_Front"),tag("T_CenterLowGlass_Rear"),
   tag("T_CenterTopBottle_Front01"),tag("T_CenterTopBottle_Front02"),tag("T_CenterTopBottle_Front03"),
   tag("T_CenterTopBottle_Rear01"),tag("T_CenterTopBottle_Rear02"),tag("T_CenterTopBottle_Rear03"),
   tag("T_SideBottle_Front01"),tag("T_SideBottle_Front02"),tag("T_SideBottle_Front03"),
   tag("T_SideBottle_Front04"),tag("T_SideBottle_Front05"),tag("T_SideBottle_Front06"),
   tag("T_SideBottle_Front07"),tag("T_SideBottle_Front08"),tag("T_SideBottle_Front09"),
   tag("T_SideBottle_Front10"),tag("T_SideBottle_Front11"),tag("T_SideBottle_Front12"),
   tag("T_SideBottle_Rear01"),tag("T_SideBottle_Rear02"),tag("T_SideBottle_Rear03"),
   tag("T_SideBottle_Rear04"),tag("T_SideBottle_Rear05"),tag("T_SideBottle_Rear06"),
   tag("T_SideBottle_Rear07"),tag("T_SideBottle_Rear08"),tag("T_SideBottle_Rear09"),
   tag("T_SideBottle_Rear10"),tag("T_SideBottle_Rear11"),tag("T_SideBottle_Rear12"),
  };
  for(int i=0;i<count;++i)if(ids[i]==id)return i;
  return -1;
 }
 Tex image;
 bool failed=false,loaded[count]{};
 // Rebased indices are small and stay in CPU memory. The vertices live
 // in the optional immutable tail of the geometry arena.
 struct Piece{u16 index[24]={};u32 length=0;};
 Piece pieces[count]{};
 Vtx* vertices=nullptr;
 u32 used=0;
 bool store(int i,const u8* pixels,int w,int h,float& mb){
  if(i<0||i>=count||!pixels||w!=side||h!=side||failed||loaded[i])return false;
  if(!image.handle){
   if(!gpu::create(image,width,height,false,true)){failed=true;return false;}
   mb+=width*height*4.f/1048576;
  }
  auto t=tile(i);
  if(!gpu::uploadRegion(image,pixels+4*side*t.first,t.x,t.y,side,t.rows)){
   failed=true;return false;
  }
  loaded[i]=true;return true;
 }
 bool remap(int i,Vtx* v,const Chunk& c)const{
  if(i<0||i>=count||!loaded[i]||!v||c.flags!=1||c.nv>12||c.ni>24)return false;
  const auto t=tile(i);
  for(u32 j=0;j<c.nv;++j){
   const float u=v[j].u*side,y=v[j].v*side-t.first;
   if(!(u>=.5f&&u<=side-.5f&&y>=.5f&&y<=t.rows-.5f))return false;
  }
  for(u32 j=0;j<c.nv;++j){
   v[j].u=(v[j].u*side+t.x)/width;
   v[j].v=(v[j].v*side-t.first+t.y)/height;
  }
  return true;
 }
 void add(int i,const Chunk& c,const Vtx* v,const u16* indices){
  if(!vertices||i<0||i>=count||pieces[i].length||c.nv>maxVertices-used||c.ni>24)return;
  auto& p=pieces[i];
  memcpy(vertices+used,v,c.nv*sizeof(Vtx));
  for(u32 j=0;j<c.ni;++j)p.index[j]=u16(used+indices[j]);
  p.length=c.ni;used+=c.nv;
 }
};
}
