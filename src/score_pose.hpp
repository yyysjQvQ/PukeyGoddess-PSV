#pragma once
#include "render.hpp"
#include "flipbooks.inc"
namespace pg {namespace scorePose {
// Every projected tile belongs to a specific pair of authored sheets.
// Keep their exact frame clocks. Only the fixed score camera is eligible.
struct Pose{u32 original,key;int x,y;};
#include "score_poses.inc"
struct Set {
 const flips::Sheet& back;
 const flips::Sheet& front;
 const Pose* poses;int count;
 const Pose* at(float time)const{
  const u32 id=tag(back.at(time,true));
  for(int j=0;j<count;j++)if(poses[j].original==id)return poses+j;
  return nullptr;
 }
 bool draw(Art& art,float time,u32 tint)const{
  const auto* part=at(time);
  if(!part)return false;
  auto* base=art.get(poses->key);
  auto* tile=part==poses?nullptr:art.get(part->key);
  if(!base||(!tile&&part!=poses))return false;
  gpu::quad(*base,poses->x,poses->y,base->w,base->h,tint,0,0,0,base->w,base->h);
  if(tile)gpu::quad(*tile,part->x,part->y,tile->w,tile->h,tint,0,0,0,tile->w,tile->h);
  return true;
 }
 void warm(Art& art,int light)const{
  for(int j=0;j<count;j++)art.anticipate(poses[j].key,light);
 }
 void handoff(Art& art,int light,float time)const{
  // The next camera moves as the hand is dealt. It needs the two
  // separate layers again, with the original room light.
  for(float t:{time,time+.055f}){
   art.anticipate(tag(back.at(t,true)),light);
   art.anticipate(tag(front.at(t,true)),light);
  }
 }
};
inline const Set* lookup(const string& clip,const Art& art){
 using namespace flips;
 static constexpr Set a{FAM_RESULT_A_TYPEA_01_BACK,FAM_RESULT_A_TYPEA_01_FRONT,posesA,3};
 static constexpr Set b{FAM_RESULT_A_TYPEB_01_BACK,FAM_RESULT_A_TYPEB_01_FRONT,posesB,3};
 static constexpr Set c{FAM_RESULT_A_TYPEC_01_BACK,FAM_RESULT_A_TYPEC_01_FRONT,posesC,4};
 const Set* s=clip=="pair:judgeB"?&b:clip=="pair:judgeA"?&a:clip=="pair:judgeC"?&c:nullptr;
 // Older art packs contain the original layers alone.
 return s&&art.bank.find(s->poses->key)?s:nullptr;
}
}}
