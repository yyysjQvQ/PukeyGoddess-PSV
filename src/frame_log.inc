// Start-to-start intervals include the limiter and display pacing. Time
// spent inside a completion call is not a GPU hardware counter.
struct FrameLog {
 struct Sample {
  u32 screen=0,layer=0,phase=0,lens=0,draws=0,pool=0,main=0,gfx=0,flip=0,ambient=0;
 };
 Sample last{},worst{};
 struct Selection{
  u64 elapsed=0,main=0,gfx=0;
  unsigned frames=0,late=0,sync=0,compact=0;
  void sample(const Sample& s,u32 us,bool slow){
   elapsed+=us;main+=s.main;gfx+=s.gfx;
   ++frames;late+=slow;sync+=s.ambient!=0;compact+=s.ambient==2;
  }
  double fps()const{return elapsed?frames*1.e6/double(elapsed):0.;}
  double ms(u64 time)const{return frames?time*.001/frames:0.;}
 } bottle,hand,skill;
 u64 first=0,previous=0,work=0,wait=0,queue=0;
 unsigned count=0,tardy=0,peakUs=0,peakDraws=0,peakPool=0,intervals[201]{};
 int prevCap=0,prevQuality=-1;
 u32 firstReused=0;
 void add(u64 begin,u64 end,int cap,const volatile gpu::FrameTrace& state,int level,u32 reused,unsigned ambient=0){
  const auto cost=gpu::frameCost();
  if(cap!=prevCap||level!=prevQuality||begin<previous){
   *this={};first=begin;prevCap=cap;prevQuality=level;firstReused=reused;
   log("Limit %d fps, quality=%d screen=%u",cap,level,state.screen);
  }else{
   // Record the preceding frame including its wait for the next input.
   // Keep the sample at a window boundary as the next window's first.
   const u32 us=u32(min<u64>(begin-previous,0xffffffffu));
   ++count;++intervals[min(200u,us/1000+unsigned(us%1000!=0))];
   const bool slow=us>(cap==60?25000u:50000u);
   tardy+=slow;
   if(last.screen==u32(Screen::Battle)&&last.layer==u32(Layer::None)){
    switch(Phase(last.phase)){
    case Phase::Bottle:bottle.sample(last,us,slow);break;
    case Phase::Hand:hand.sample(last,us,slow);break;
    case Phase::Skill:case Phase::SkillEffect:case Phase::Target:
    case Phase::FlipCoin:case Phase::CoinResult:skill.sample(last,us,slow);break;
    default:break;
    }
   }
   if(us>peakUs){peakUs=us;worst=last;}
   work+=last.main;wait+=last.gfx;queue+=last.flip;
   peakDraws=max(peakDraws,last.draws);peakPool=max(peakPool,last.pool);
   if(begin-first>=10000000ull&&count>=2){
    unsigned p95=0,n=0;
    while(p95<200&&(n+=intervals[p95])*100<count*95)++p95;
    const double unit=.001/count;
    // The existing ten-second report is the only write. Mixed windows
    // retain the choice and action costs even if the worst stall was elsewhere.
    char focus[512]{};
    if(bottle.frames||hand.frames||skill.frames)
     snprintf(focus,sizeof(focus)," bottle_n=%u bottle_fps=%.2f bottle_late=%u bottle_main_ms=%.2f bottle_gfx_ms=%.2f"
       " hand_n=%u hand_fps=%.2f hand_late=%u hand_main_ms=%.2f hand_gfx_ms=%.2f bottle_sync=%u hand_sync=%u"
       " skill_n=%u skill_fps=%.2f skill_late=%u skill_main_ms=%.2f skill_gfx_ms=%.2f skill_sync=%u"
       " bottle_compact=%u hand_compact=%u skill_compact=%u",
       bottle.frames,bottle.fps(),bottle.late,bottle.ms(bottle.main),bottle.ms(bottle.gfx),
       hand.frames,hand.fps(),hand.late,hand.ms(hand.main),hand.ms(hand.gfx),bottle.sync,hand.sync,
       skill.frames,skill.fps(),skill.late,skill.ms(skill.main),skill.ms(skill.gfx),skill.sync,
       bottle.compact,hand.compact,skill.compact);
    log("Perf cap=%d fps=%.2f frames=%u p95_ms=%u max_ms=%.1f late=%u main_ms=%.2f gfx_wait_ms=%.2f flip_wait_ms=%.2f drawMax=%u poolMax=%u skips=%u screen=%u phase=%u gpuMHz=%d slow_screen=%u slow_layer=%u slow_phase=%u slow_lens=%u slow_main_ms=%.2f slow_gfx_ms=%.2f slow_flip_ms=%.2f quality=%d sceneW=%d sceneH=%d reused=%u%s",
        cap,count*1000000./double(begin-first),count,p95,peakUs*.001,tardy,
        work*unit,wait*unit,queue*unit,peakDraws,peakPool,cost.skips,last.screen,last.phase,scePowerGetGpuClockFrequency(),
        worst.screen,worst.layer,worst.phase,worst.lens,worst.main*.001,worst.gfx*.001,worst.flip*.001,level,
        level==DevicePrefs::directPreset?W:gpu::targetSize().w,level==DevicePrefs::directPreset?H:gpu::targetSize().h,reused-firstReused,focus);
    *this={};first=begin;prevCap=cap;prevQuality=level;firstReused=reused;
   }
  }
  previous=begin;
  const u64 waited=u64(cost.renderWait)+cost.displayWait;
  const u32 main=end>=begin&&end-begin>=waited?u32(min<u64>(end-begin-waited,0xffffffffu)):0;
  last={state.screen,state.layer,state.phase,state.lens,cost.draws,state.used,main,cost.renderWait,cost.displayWait,ambient};
 }
};
