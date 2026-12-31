#pragma once
#include "base.hpp"
namespace pg {
// Runtime only. A 60 Hz frame has 16.67 ms for simulation, rendering
// and queueing. Measure through the render fence, before the vblank
// wait. Also look at the next start, to catch a steady missed deadline
// when the rest of the game consumes some of the budget.
struct BattleLoad{
 u64 began=0,ended=0;
 unsigned pressure=0,clearFrames=0;
 bool reduced=false,compact=false;
 void start(u64 now,bool watch){
  if(!watch){*this={};return;}
  if(!ended||now<=began||now<ended||now-began>=100000){
   *this={};began=now;return;
  }
  const u64 span=now-began,cost=ended-began;
  const bool late=cost>=16700||(cost>=9200&&span>=21000);
  // One heavy frame decays away in eight good frames. Three in a
  // row or a recurring miss every 3-6 frames enables the first step.
  if(late)pressure=min(48u,pressure+8);
  else if(pressure)--pressure;
  if(!reduced){
   if(pressure>=18){reduced=true;pressure=clearFrames=0;}
  }else{
   // Leave the original wine-red grain and pulsing edges intact
   // unless deadlines are still being missed after synchronising.
   if(pressure>=48)compact=true;
   if(cost>=12300||span>=19600)clearFrames=0;
   else if(++clearFrames>=180){
    compact=reduced=false;pressure=clearFrames=0;
   }else if(clearFrames>=90)compact=false;
  }
  began=now;ended=0;
 }
 void finish(u64 now){if(began)ended=now;}
};
}
