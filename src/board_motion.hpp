#pragma once
#include "base.hpp"
#include "board_motion.inc"
namespace pg {namespace boardMotion {
struct Pose{float angle,liftZ;};
// The PC timeline restarts once per point. Evaluate against elapsed
// time so animation speed does not depend on VBlank or missed frames.
inline Pose impact(float elapsed,int points,float interval){
 if(points<=0||elapsed<0.f||interval<=0.f)return {};
 // An ordinary point arrives on the thirteenth 60 Hz tick. Retain the
 // shortened counter interval for very large changes in one turn.
 const float step=points<=5?13.f/60.f:interval;
 if(elapsed>=(points-1)*step+duration)return {};
 const int last=min(points-1,int((elapsed+.00001f)/step));
 const float age=max(0.f,elapsed-last*step);
 float z=0.f;
 if(age<time[3]){
  int i=age<time[1]?0:age<time[2]?1:2;
  z=mix(lift[i],lift[i+1],(age-time[i])/(time[i+1]-time[i]));
 }
 return {clockwise*Deg*max(0.f,sinf(frequency*age)),z};
}
}}
