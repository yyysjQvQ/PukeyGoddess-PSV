#pragma once
#include "battle_load.hpp"
namespace loadTest {
static void run(){
 BattleLoad load;
 u64 clock=5800000000ull;
 auto tick=[&](u32 draw,u32 dt,bool watch=true){
  load.start(clock,watch);load.finish(clock+draw);clock+=dt;
  return load.reduced;
 };
 for(int i=0;i<800;++i)assert(!tick(13200,16683));
 assert(!tick(54000,54600));
 for(int i=0;i<100;++i)assert(!tick(12700,16683));
 // Waiting for display, a pause and an unrelated save stall have
 // no sustained render cost. A missed scanout alone is insufficient.
 for(int i=0;i<20;++i)assert(!tick(5200,33367));
 for(int i=0;i<10;++i)assert(!tick(120000,126000));
 for(int i=0;i<90;++i)assert(!tick(18000,33367,false));
 for(int i=0;i<180;++i)assert(!tick(i%12?13200:18200,i%12?16683:33367));
 for(int i=0;i<45;++i)tick(i%6?11500:18200,i%6?16683:33367);
 assert(load.reduced&&!load.compact);
 assert(!tick(10300,16683,false));
 // 45 fps at a capped screen, one late render out of three.
 for(int i=0;i<16;++i)tick(i%3==0?17900:11500,i%3==0?33367:16683);
 assert(load.reduced&&!load.compact);
 for(int i=0;i<26;++i)tick(i%3==0?17900:11500,i%3==0?33367:16683);
 assert(load.reduced&&load.compact);
 for(int i=0;i<60;++i)assert(tick(7000,16683));
 // Regular slow frames cancel recovery.
 for(int i=0;i<240;++i)assert(tick(i%12?7000:19100,i%12?16683:33367));
 for(int i=0;i<100;++i)tick(8100,16683);
 assert(load.reduced&&!load.compact);
 for(int i=0;i<140;++i)tick(8100,16683);
 assert(!load.reduced);
 // Deadlines can also slip because steady render work leaves
 // insufficient time for the rest of each frame.
 for(int i=0;i<12;++i)tick(14000,22300);
 assert(load.reduced);
 assert(!tick(11000,16683,false));
 for(int i=0;i<7;++i)tick(21700,22300);
 assert(load.reduced);
 clock+=3000000;
 assert(!tick(12500,16683));
 for(int i=0;i<7;++i)tick(21700,22300);
 clock-=40000;assert(!tick(12500,16683));
 printf("Battle load deadline, presentation, recovery and pause tests passed\n");
}
}
