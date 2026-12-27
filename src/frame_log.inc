// Start-to-start intervals include the limiter and display pacing. Time
// spent inside a completion call is not a GPU hardware counter.
struct FrameLog {
 struct Sample {
  u32 screen=0,layer=0,phase=0,lens=0,draws=0,pool=0,main=0,gfx=0,flip=0;
 };
 Sample last{},worst{};
 u64 first=0,previous=0,work=0,wait=0,queue=0;
 unsigned count=0,tardy=0,peakUs=0,peakDraws=0,peakPool=0,intervals[201]{};
 int prevCap=0,prevQuality=-1;
 u32 firstReused=0;
 void add(u64 begin,u64 end,int cap,const volatile gpu::FrameTrace& state,int level,u32 reused){
  const auto cost=gpu::frameCost();
  if(cap!=prevCap||level!=prevQuality||begin<previous){
   *this={};first=begin;prevCap=cap;prevQuality=level;firstReused=reused;
   log("Limit %d fps, quality=%d screen=%u",cap,level,state.screen);
  }else{
   // Record the preceding frame including its wait for the next input.
   // Keep the sample at a window boundary as the next window's first.
   const u32 us=u32(min<u64>(begin-previous,0xffffffffu));
   ++count;++intervals[min(200u,us/1000+unsigned(us%1000!=0))];
   tardy+=us>(cap==60?25000u:50000u);
   if(us>peakUs){peakUs=us;worst=last;}
   work+=last.main;wait+=last.gfx;queue+=last.flip;
   peakDraws=max(peakDraws,last.draws);peakPool=max(peakPool,last.pool);
   if(begin-first>=10000000ull&&count>=2){
    unsigned p95=0,n=0;
    while(p95<200&&(n+=intervals[p95])*100<count*95)++p95;
    const double unit=.001/count;
    log("Perf cap=%d fps=%.2f frames=%u p95_ms=%u max_ms=%.1f late=%u main_ms=%.2f gfx_wait_ms=%.2f flip_wait_ms=%.2f drawMax=%u poolMax=%u skips=%u screen=%u phase=%u gpuMHz=%d slow_screen=%u slow_layer=%u slow_phase=%u slow_lens=%u slow_main_ms=%.2f slow_gfx_ms=%.2f slow_flip_ms=%.2f quality=%d sceneW=%d sceneH=%d reused=%u",
        cap,count*1000000./double(begin-first),count,p95,peakUs*.001,tardy,
        work*unit,wait*unit,queue*unit,peakDraws,peakPool,cost.skips,last.screen,last.phase,scePowerGetGpuClockFrequency(),
        worst.screen,worst.layer,worst.phase,worst.lens,worst.main*.001,worst.gfx*.001,worst.flip*.001,level,
        level==DevicePrefs::directPreset?W:gpu::targetSize().w,level==DevicePrefs::directPreset?H:gpu::targetSize().h,reused-firstReused);
    *this={};first=begin;prevCap=cap;prevQuality=level;firstReused=reused;
   }
  }
  previous=begin;
  const u64 waited=u64(cost.renderWait)+cost.displayWait;
  const u32 main=end>=begin&&end-begin>=waited?u32(min<u64>(end-begin-waited,0xffffffffu)):0;
  last={state.screen,state.layer,state.phase,state.lens,cost.draws,state.used,main,cost.renderWait,cost.displayWait};
 }
};
