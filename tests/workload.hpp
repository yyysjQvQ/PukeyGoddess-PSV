#include "resident.hpp"
// Compare identical cameras and poses, not host FPS. 2D pixel totals
// are clipped axis-aligned quad areas, not measurements of GPU fill.
namespace pg {
// Exercise the diagonal wall from both sides, the two closed doors, the
// stairs, and the back room. Read back identical poses before and after
// culling. Colour changes widespread enough to reveal a hole fail this test.
static int portalSweep(Game&g){
 if(!g.p.world.load())return 9;
 g.live=Record{};g.opts=Options{};g.profile.seenHelp=7;g.profile.hasIntro=1;
 g.device.quality=Quality::Fast;g.run.firstWin=1;g.profile.level=6;
 g.run.candles=g.profile.stats().lives;g.run.prepareVisit(g.rng,g.profile,false,false);
 g.openBar(true);g.transition=g.tipTime=g.saveInd=0;g.t=4;
 const float spots[][3]={{-636,-457,2},{-411,-377,2},{-313,-349,2},{-480,-468,2},
  {-636,-380,2},{-392,-170,2},{-777,-443,2},{-574,-574,2},
  {-1417,-567,1},{-1280,-460,1},{-936,-261,1},{-608,-72,1},{-511,-17,1},
  {-156,-289,0},{-182,-267,0},{-390,29,0},{0,45,0},{128,-216,0},{625,-128,0}};
 Bytes ref,now;
 u32 all=0,lost=0,worst=0,worstView=0;double peakError=0;
 uint64_t before[3]{},after[3]{};
 for(auto& spot:spots)for(int yaw=-180;yaw<180;yaw+=30)for(int pitch:{-34,0,38}){
  auto& v=g.visit;v.x=spot[0];v.y=spot[1];v.room=int(spot[2]);v.yaw=float(yaw);v.pitch=float(pitch);
  g.refreshPoints();g.locate();
  auto shot=[&](Bytes& out,bool cull){
   g.p.world.roomMask=cull;
   g.render();gpu::framePixels(out);gpu::present();return gpu::work().draws;
  };
  auto normal=shot(ref,false);
  auto reduced=shot(now,true);
  before[v.room]+=normal;after[v.room]+=reduced;
  u32 changed=0,delta=0;
  for(size_t j=0;j<ref.size();j+=3){
   int peak=0;
   for(int c=0;c<3;c++){
    int d=abs(int(ref[j+c])-int(now[j+c]));delta+=d;peak=max(peak,d);
   }
   if(peak>12)++changed;
  }
  double mean=double(delta)/ref.size();
  peakError=max(peakError,mean);
  ++all;
  if(changed>worst){worst=changed;worstView=all;}
  if(changed>200||mean>.035){
   if(lost++<12){
    log("PORTAL %u changed=%u mean=%.4f at (%.0f %.0f) yaw %d pitch %d normal=%u saved=%u",all,changed,mean,v.x,v.y,yaw,pitch,normal,normal-reduced);
    Rig r{g};g.p.world.roomMask=false;r.render(fmt("wall%u-base",all).c_str());
    g.p.world.roomMask=true;r.render(fmt("wall%u-fast",all).c_str());
   }
  }
 }
 for(int i=0;i<3;i++)log("Room %d submissions %u -> %u",i,unsigned(before[i]),unsigned(after[i]));
 log("Portals %u cameras, peak RGB mean=%.4f, max pixels >12 = %u view %u, %u discrepancies",all,peakError,worst,worstView,lost);
 return lost||after[2]>=before[2]*.86?32:0;
}
// Compare each pose with a forced render, including changing movie frames,
// camera movement, dose effects, status overlays and transitions.
static int checkReuse(Game&g){
 using P=Phase;
 if(!g.p.world.load())return 9;
 Rig r{g};
 g.live=Record{};g.opts=Options{};g.opts.speed=3;g.profile.seenHelp=7;g.profile.hasIntro=1;
 g.profile.coins=216;g.run.firstWin=1;g.run.hard=1;g.profile.level=6;g.profile.xp=30;
 g.run.candles=g.profile.stats().lives;g.beginDuel();g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 g.t=g.time=g.stageTime=3.25f;g.focusTime=.31f;
 g.hand=0;g.sel=1;
 auto& d=g.d;d.bottles[0]=2;d.bottles[1]=2;d.bottles[2]=1;d.tallyBottles();
 int samples=0;unsigned refDraw=0,testDraw=0;
 Bytes ref,now;
 for(auto phase:{P::Bottle,P::Hand,P::Glass,P::Reveal,P::Judge}){
  g.setPhase(phase);g.pt=.64f;
  for(int n=0;n<49;n++){
   g.run.look=(n==20||n==23)?2:0;
   g.layer=(n==29||n==30)?Layer::Status:Layer::None;
   d.player=n==39||n==41?d.cap:0;
   g.opts.effects=n==26?0:1;g.run.paintings=n==15||n==16?2:0;
   g.t+=.016f;g.time+=.016f;g.pt+=.016f;g.stageTime+=n%8?.016f:.14f;
   // Check a possible hit against the previous pose, including invalidation.
   g.p.allowReuse=true;
   g.render();gpu::framePixels(now);gpu::present();testDraw+=gpu::work().draws;
   g.p.allowReuse=false;
   g.render();gpu::framePixels(ref);gpu::present();refDraw+=2*gpu::work().draws;
   if(now!=ref)log("MISMATCH phase=%d n=%d",int(phase),n);
   r.check(now==ref,"changing backdrop matches full redraw");
   // Warm the next lookup with a known state, then verify the exact repeat.
   g.p.allowReuse=true;r.render();
   g.render();gpu::framePixels(now);gpu::present();testDraw+=gpu::work().draws;
   r.check(now==ref,"held backdrop matches full redraw");samples+=2;
  }
 }
 log("Backdrop reuse: %d samples, %u hits, submissions %u -> %u",samples,g.p.reuseCount,refDraw,testDraw);
 r.check(g.p.reuseCount>160&&testDraw<refDraw,"repeated native table layers reused");
 // The 30 FPS path keeps the independent atmosphere clock. Sample
 // immediately after a candle tick so one following frame can use it.
 g.opts.fpsLimit=30;
 g.layer=Layer::None;g.setPhase(P::Bottle);
 g.pt=.65f;g.t=g.stageTime=6.125f;g.transition=g.tipTime=g.saveInd=0;
 int checks=0,hits=0;
 auto sample=[&](bool hit){
  ++g.frame;
  const auto before=g.p.reuseCount;
  g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();
  bool reused=g.p.reuseCount!=before;
  if(reused!=hit)log("Ambient check=%d look=%d effect=%d quality=%d dose=%d time=%.4f hit=%d expected=%d",checks,g.run.look,g.opts.effects,g.device.preset(),d.player,g.time,reused,hit);
  r.check(reused==hit,"ambient effect reuse only on a stable table");
  g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
  r.check(now==ref,"ambient layers match full rendering");
  g.p.allowReuse=true;r.render();++checks;hits+=reused;
 };
 for(int look=1;look<=3;++look)for(int effect=1;effect<=2;++effect){
  d.player=0;g.opts.effects=effect;g.run.look=look;g.time=6.0f;
  sample(false);g.time+=1.f/60;sample(true);
  g.time+=.026f;sample(false);
  g.time+=1.f/60;sample(true);
  d.player=d.cap;sample(false);sample(false);
  d.player=0;g.time=6.125f;sample(false);
  g.run.look=look==3?1:look+1;sample(false);
  sample(true);
 }
 log("Ambient layers: %d draws compared with reference, %d cache hits",checks,hits);
 r.check(checks==54&&hits==18,"live ambient grade checks");
 // The red edge starts at half the limit. The camera itself stays
 // perfectly still through 55%. Move the live edge after the cached
 // table only for that interval. Cross both boundaries and both lights.
 {
  const int cap=d.cap,player=d.player;
  d.cap=40;
  for(int look:{0,1,2})for(int level:{21,22,23}){
   g.run.look=look;d.player=level;g.time=6.f;g.p.cachedScene=nullptr;
   sample(false);g.time+=1.f/60;sample(level<=22);
  }
  d.cap=cap;d.player=player;
 }
 // A changing candle tick rules out a cache hit. On a low frame rate,
 // a miss must not impose an extra full-panel pass.
 g.p.cachedScene=nullptr;g.run.look=0;g.opts.fpsLimit=60;
 for(int hz:{23,11})for(int i=0;i<12;++i){
  g.dt=1.f/hz;g.time+=g.dt;
  g.pt=hz==23?0.f:.65f+i*g.dt;
  r.check(g.lampRate()>hz,"arrival and stationary slow frame limits");
  sample(false);
  r.check(!g.p.cachedScene,"skip backdrop copy when the next candle tick must change");
 }
 g.dt=1.f/60;g.opts.fpsLimit=30;
 g.time=5.024f;sample(false);r.check(!g.p.cachedScene,"respect the lower frame cap");
 g.opts.fpsLimit=60;g.time=6.f;sample(false);
 g.time+=g.dt;sample(true);
 log("Slow frames: verified live images and direct rendering on guaranteed misses");
 // The beginning of a long dissolve is completely opaque. Compare
 // every frame across its exact reveal boundary with a full redraw,
 // including short transitions that never become completely opaque.
 int poses=0,dark=0,unchanged=0;unsigned submitted=0,original=0;
 for(int hz:{23,30,60})for(float fade:{.4f,1.35f,47.f/30.f}){
  g.run.look=hz==23?0:hz==30?1:3;g.opts.effects=2;
  g.setScreen(Screen::Battle,fade);g.setPhase(P::Start,fade);
  g.opts.fpsLimit=hz==30?30:60;g.dt=1.f/hz;g.d.player=0;
  g.opts.showFps=hz==30;g.menuVoiceTime=g.saveInd=g.tipTime=0;
  for(int n=0;n<=int((max(0.f,fade-1.055f)+.14f)*hz);++n){
   ++g.frame;g.t=g.stageTime=g.pt=n*g.dt;g.transition=max(0.f,fade-g.t);g.time+=g.dt;
   if(n==3&&hz==23)g.notify("TEST",.1f);
   g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();unsigned a=gpu::work().draws;
   g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();unsigned b=gpu::work().draws;
   if(g.transition>=1.055f){submitted+=a;original+=b;++dark;}
   unchanged+=now==ref;++poses;
  }
 }
 log("Table fade: %d / %d identical frames including %d opaque, covered submissions %u -> %u",unchanged,poses,dark,original,submitted);
 r.check(unchanged==poses,"identical visible area through the entire fade");
 r.check(dark>0&&original>0&&submitted*2<original,"avoid drawing the covered table on every frame");
 g.p.allowReuse=true;g.opts.showFps=0;
 // The 24 Hz candle stays on the same cel in these samples. While
 // an authored camera is between endpoints a second full-panel pass
 // cannot carry over to the next tick. Still compare all live pixels.
 g.opts=Options{};g.opts.effects=g.opts.animation=1;g.opts.fpsLimit=60;
 g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 g.layer=Layer::None;g.run.look=0;g.dt=1.f/60;g.time=8.f;
 d.player=0;d.breakCup=false;g.hand=g.glass=0;g.actorFace=1;
 unsigned moving=0,copies=0;
 for(auto phase:{P::Hand,P::Glass,P::Reveal,P::DrawCards,P::Skill}){
  if(phase==P::DrawCards)d.drawn=1;
  g.setPhase(phase,phase==P::DrawCards?g.dealDuration():3.f);
  if(phase==P::Skill){g.used=Check;g.usedAt=0;g.usedLv=1;g.skillDuration=3.f;}
  for(int i=1;i<=5;++i){
   const float k=i*.15f;
   g.pt=phase==P::Reveal?.064f+.184f*k:phase==P::Skill?.30f+.70f*k:.06f+.40f*k;
   g.handEnter=g.pt;
   g.camTilt=phase==P::DrawCards?k:phase==P::Hand?g.seatTilt():0.f;
   g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();
   ++moving;copies+=g.p.cachedScene!=nullptr;
   g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
   r.check(ref==now,"moving camera retains the original panel pixels");
  }
 }
 log("Moving table: %u frames, %u copies",moving,copies);
 r.check(moving==25&&!copies,"no speculative surface on a moving camera");
 g.p.allowReuse=true;
 // A transparent texel can still neighbour the linear footprint.
 // Compare the panel pass to a full rectangle at actual pulse levels.
 for(const char* name:{"lookEdge","pcDrunkShade"}){
  auto id=tag(name);Tex* edge=g.p.art.get(id);
  if(!edge){r.check(false,"battle edge texture");continue;}
  double area=0;unsigned differences=0;
  for(int opacity:{1,42,58,67,92,255}){
   u32 tint=id==tag("lookEdge")?rgb(226,168,188,opacity):rgb(255,255,255,opacity);
   for(int pass=0;pass<2;pass++){
    gpu::begin();g.p.rect(0,0,W,H,rgb(130,61,87));
    auto initial=gpu::work();
    if(pass)g.p.img(name,0,0,W,H,tint);
    else gpu::quad(*edge,0,0,W,H,tint,0,0,0,edge->w,edge->h);
    gpu::finish();gpu::framePixels(pass?now:ref);gpu::present();
    auto work=gpu::work();
    r.check(work.draws==initial.draws+1,"one submission per edge");
    if(pass)area=max(area,(work.pixels-initial.pixels)/(W*H));
   }
   differences+=ref!=now;
  }
  log("Battle budget %s coverage %.3f changed %u",name,area,differences);
  r.check(!differences,"edge pixels match full filtering");
  r.check(area>0&&area<(id==tag("lookEdge")?.60:.86),"leave transparent centres unshaded");
 }
 // Once the three lights settle they have disjoint footprints.
 // Adding the other two should extend the same four layers, regardless
 // of the current gauge fills. The rotating mesh keeps its own order.
 g.setPhase(P::Glass);g.pt=1.6f;g.d.rules[0]=g.d.rules[1]=NoRule;
 g.visualP=g.visualF=7;g.d.cap=g.d.fcap=14;g.opts.effects=1;
 for(float scale:{.8f,1.1f,1.28f}){
  auto panel=[&](int count){
   g.d.drinks=count;
   gpu::begin();g.drawBoard(699,224,scale);gpu::finish();gpu::present();
   return gpu::work().draws;
  };
  auto dark=panel(0),one=panel(1),lit=panel(3);
  log("Board lights %.2f steps=%u/%u/%u",scale,dark,one,lit);
  r.check(one>dark&&one==lit&&one<=dark+4,"one draw per settled eye layer");
 }
 // Labels with the same text and origin can have different halos.
 // Keep both forms of two sizes, then request one more in this frame.
 // The extra request must leave previously submitted geometry intact.
 {
  const string value="37";
  Font::Run a{&value,487,189,29,100,1,0};
  auto numbers=[&](bool spill,Bytes& pixels){
   gpu::begin();
   for(int i=0;i<4+int(spill);++i){
    a.sz=29.f+4.f*(i/2);a.halo=i%2?.83f:0.f;
    g.p.score.drawRuns(&a,1,i%2?rgb(84,13,66,100):white);
   }
   gpu::finish();gpu::framePixels(pixels);gpu::present();
  };
  Bytes first,second,other;
  numbers(false,first);
  const u32 hits=gpu::streams.labelsHit,writes=gpu::streams.stores;
  numbers(true,other);
  numbers(false,second);
  log("Board text hits=%u rewrites=%u",gpu::streams.labelsHit-hits,gpu::streams.stores-writes);
  r.check(first==second&&first!=other,"scoreboard text position, size and halo are independent");
  r.check(gpu::streams.labelsHit-hits>=8,"base and glow forms of the score can both be reused");
 }
 // In hand view the opaque border can cover a pair of changing scores.
 // Fill a whole set with old sizes so both new runs must replace a page.
 {
  const string value="28";
  Font::Run a{&value,706,12,16,96,1,0};
  auto scoreboard=[&](bool hide,int height,int count,Bytes& pixels){
   gpu::begin();gpu::handWindow(hide);
   for(int i=0;i<count;++i){
    a.sz=height+3.f*(i/2);a.halo=i%2?.8f:0.f;
    g.p.score.drawRuns(&a,1,i%2?rgb(255,244,251,40):white);
   }
   gpu::handWindow(false);gpu::finish();gpu::framePixels(pixels);gpu::present();
  };
  Bytes first,second,old,hidden;
  scoreboard(false,16,2,first);scoreboard(false,21,4,old);
  scoreboard(true,16,2,hidden);
  const u32 hits=gpu::streams.labelsHit,writes=gpu::streams.stores;
  scoreboard(true,16,2,second);
  r.check(hidden==second&&hidden!=first,"occluded labels stay inside the hand window");
  scoreboard(false,16,2,second);
  log("Occluded text hits=%u rewrites=%u",gpu::streams.labelsHit-hits,gpu::streams.stores-writes);
  r.check(second==first&&first!=old,"reveal current score and glow after leaving the hand");
  r.check(gpu::streams.labelsHit-hits==4&&gpu::streams.stores==writes,"covered scoreboard shapes stay warm");
 }
 // Long card descriptions can have the same 64-byte prefix and
 // position. Five fit together, and a sixth must not displace a run
 // already referenced this frame. Also check the 96-glyph boundary.
 {
  auto describe=[&](int count,int last,Bytes& pixels,bool direct=false){
   auto* base=gpu::streams.base;
   if(direct)gpu::streams.base=nullptr;
   gpu::begin();
   for(int i=0;i<count;++i){
    const string a(i?42:16,'A'),b=string(i?53:12,'B')+char('0'+(i+last)%10);
    const Font::Run rows[]={{&a,76,377,14,570,1,0},{&b,76,396,14,570,1,0}};
    g.p.body.drawRuns(rows,2,rgb(100+20*i,140,188),0);
   }
   gpu::finish();gpu::framePixels(pixels);gpu::present();
   gpu::streams.base=base;
  };
  Bytes first,second,other,ref;
  describe(5,0,first);describe(6,0,ref,true);
  const u32 hits=gpu::streams.labelsHit,writes=gpu::streams.stores;
  describe(6,0,other);describe(5,0,second);
  log("Long card text hits=%u rewrites=%u",gpu::streams.labelsHit-hits,gpu::streams.stores-writes);
  r.check(first==second&&first!=other&&other==ref,"card text keys include the last byte");
  r.check(gpu::streams.labelsHit-hits==10&&gpu::streams.stores==writes,"reuse long descriptions without replacing live text");
 }
 // The front-facing rack reaches a repeatable, separated pose. While
 // turning it must still be legal to submit the lights one at a time.
 g.setPhase(P::Bottle);g.pt=1.6f;g.boardFlip=0;g.bottleFocus=-1;g.d.changes=1;
 g.d.bottles[0]=1;g.d.bottles[1]=6;g.d.bottles[2]=2;g.d.tallyBottles();
 auto rack=[&](int count,bool panel){
  g.d.drinks=count;gpu::begin();
  if(panel)g.drawBottleBack();else g.drawBottles();
  gpu::finish();gpu::present();return gpu::work().draws;
 };
 auto one=rack(1,true),all=rack(3,true),bars=rack(3,false);
 log("Board selection light=%u lit=%u bottles=%u",one,all,bars);
 r.check(one==all&&one>0,"settled 3D rack shares light layers");
 r.check(bars&&bars<=38,"plate rows and bonus use shared draws");
 // Check the combined table edge on an intentionally bright colour.
 g.p.art.prepareEdge();
 {
  bool valid=g.p.art.edgeCoverage;
  r.check(g.p.art.tableEdge.handle&&valid,"combined edge has a known source");
  if(g.p.art.tableEdge.handle){
   auto edge=[&](Bytes& out,bool reduced){
    g.p.art.edgeCoverage=reduced;gpu::begin();g.p.rect(0,0,W,H,rgb(218,139,96));
    g.p.drawTableEdge();gpu::finish();gpu::framePixels(out);gpu::present();
    return gpu::work().pixels/(W*H)-1;
   };
   double full=edge(ref,false),small=edge(now,valid);
   log("Board selection edge %.3f -> %.3f",full,small);
   r.check(ref==now&&small<.89&&full>.99,"transparent table edge preserves every sample");
  }
 }
 // The settled rules, round, and coin indicators share type and icons.
 g.d.rules[0]=Twice;g.d.rules[1]=NoRule;
 gpu::begin();g.drawHud();gpu::finish();gpu::present();
 const unsigned line=gpu::work().draws-all;
 log("Board selection heading=%u",line);
 r.check(line<=11,"stable headings share their type and help icons");
 g.d.rules[0]=NoRule;
 // Compare both fixed stops to the complete 3D mesh, along with turns.
 for(int i=0;i<2;++i)for(int j=0;j<=8;++j){
  g.bottleFocus=i?1:-1;g.boardFlip=j*.125f;g.boardIndex=1;
  auto shot=[&](Bytes& b,bool cull){
   g.p.world.maskTable=cull;
   gpu::begin();g.drawBottleBack();gpu::finish();gpu::framePixels(b);gpu::present();
   return gpu::work().triangles;
  };
  auto full=shot(ref,false),shown=shot(now,true);
  bool end=j==0||j==8;
  if(end)log("Board stop %d/%d triangles %u -> %u",i,j,full,shown);
  r.check(ref==now,"3D rack front, turn, and reverse match all faces");
  r.check(full>0&&(end?shown<full:shown==full),"only the two fixed poses may hide triangles");
 }
 g.setPhase(P::Hand);g.pt=g.handEnter=3.f;g.landing=false;
 for(auto& c:g.d.cups)c={1,1,0,0,1};
 gpu::begin();g.drawGlasses(false);gpu::finish();gpu::present();
 log("Board selection glasses=%u",gpu::work().draws);
 r.check(gpu::work().draws==5,"batch unobstructed hand shadows and labels");
 auto* frame=g.p.art.get(tag("cutin"));
 r.check(frame&&frame->handBorder,"native frame covers outer tiles");
 Bytes pixels(W*540*4,255);
 pixels[(64*W+65)*4+3]=254;
 r.check(!Tex::coversBorder(pixels.data(),W,540),"one translucent boundary sample disables scissor");
 pixels[(64*W+65)*4+3]=255;pixels[(65*W+65)*4+3]=1;
 r.check(Tex::coversBorder(pixels.data(),W,540)&&!Tex::coversBorder(pixels.data(),W,H),"allow aperture but reject wrong frame size");
 g.d.count=0;g.d.add(Check);g.d.add(Bell);
 g.firstHand=true;g.opts.effects=g.opts.animation=1;g.layer=Layer::None;
 g.time=4.f;g.stageTime=6.f;g.dt=1.f/60;g.camTilt=1;
 g.transition=g.tipTime=g.saveInd=0;
 int cropped=0;
 for(int k=0;k<8;++k){
  g.handEnter=k==0?.3f:k==4?.44f:1.f;
  g.layer=k==3?Layer::Status:Layer::None;g.previous=Layer::None;
  g.hand=k%2;g.run.look=k%3;g.d.player=k==7?g.d.cap:2;
  if(frame)frame->handBorder=k!=2;
  g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
  const auto full=gpu::work().pixels;
  g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();
  r.check(now==ref&&!gpu::inset&&!g.p.handInset,"hand border preserves every pixel and restores full viewport");
  if(k==1||k>=5){
   ++cropped;
   r.check(gpu::work().pixels<full,"covered table and HUD pixels omitted");
  }
  g.render();gpu::framePixels(now);gpu::present();
  r.check(now==ref&&!gpu::inset,"held hand and direct redraw match");
 }
 if(frame)frame->handBorder=true;
 log("Board selection windows=%d including fade, peek, full redraw and cache",cropped);
 // Hold each settled face while the fluid keeps moving. Force a new
 // direct render for comparison, then prime the next lookup. Change
 // every field independently, including while the clock is stationary.
 {
  int shown=0;unsigned rackTris=0,handDraws=0;
  g.screen=Screen::Battle;g.layer=Layer::None;g.previous=Layer::None;
  g.opts.animation=1;g.opts.effects=1;g.opts.fpsLimit=60;g.dt=1.f/60;
  g.run.look=0;g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
  g.time=4.f;g.t=g.stageTime=6.f;g.firstHand=false;g.hand=0;
  d.cap=d.fcap=125;d.femme=12;d.player=8;d.drinks=3;
  d.rules[0]=Twice;d.rules[1]=0;
  d.bottles[0]=1;d.bottles[1]=6;d.bottles[2]=2;d.tallyBottles();
  for(int mode=0;mode<3;++mode){
   g.setPhase(mode==2?P::Hand:P::Bottle);
   g.time=4.f; // leave a full candle tick for the warm lookup
   g.pt=g.handEnter=3.f;g.camTilt=mode==2?1.f:0.f;
   g.boardFlip=mode==1?1.f:0.f;g.boardIndex=0;g.bottleFocus=mode==1?0:-1;
   g.visualF=12;g.visualP=8;g.run.look=0;
   d.rules[0]=Twice;d.rules[1]=0;d.drinks=3;
   g.p.allowReuse=true;r.render();
   for(int i=0;i<28;++i){
    if(i==1)g.visualF=97;
    if(i==2)g.visualP=99;
    if(i==3)g.visualP=100;
    if(i==4)g.visualF=111;
    if(i==5)d.cap=103;
    if(i==6)d.fcap=120;
    if(i==7)d.rules[1]=Fog;
    if(i==8)d.rules[0]=Blind;
    if(i==9)d.drinks=0;
    if(i==10)d.drinks=1;
    if(i==11)d.drinks=2;
    if(i==12)g.boardIndex=1;
    if(i==13)d.bottles[1]=2;
    if(i==14)g.profile.coins+=17;
    if(i==15)d.turn++;
    if(i==16)g.run.tier=2;
    if(i==17)g.time+=.007f;
    if(i==18)g.opts.effects=0;
    if(i==19)g.opts.effects=1;
    if(i==20){g.visualF=0;g.visualP=0;}
    if(i==21){g.visualF=1;g.visualP=2;}
    if(i==22&&mode!=2)g.boardFlip=.23f;
    if(i==23&&mode!=2)g.boardFlip=mode==1?1.f:0.f;
    if(i>=24){g.time+=.002f;g.visualF=g.visualP=38;}
    g.p.allowReuse=true;
    const auto count=g.p.reuseCount;
    g.render();gpu::framePixels(now);gpu::present();
    if(i==0){
     r.check(g.p.reuseCount>count,"stable selection cache warm");
     if(mode==0)rackTris=gpu::work().triangles;
     if(mode==2)handDraws=gpu::work().draws;
    }
    g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
    if(now!=ref)log("MISMATCH cached board pose=%d state=%d",mode,i);
    r.check(now==ref,"live tube and label pixels match a direct render");
    g.p.allowReuse=true;r.render();++shown;
   }
  }
  log("Score surfaces tests=%d held rack triangles=%u hand draws=%u",shown,rackTris,handDraws);
  r.check(rackTris<200&&handDraws<62,"stationary score geometry shared with the table");
 }
 // Force both load responses at the same candle tick. Test every
 // lighting variant, a change to the actual score and the fallback
 // when the optional precomposed edge is unavailable.
 {
  int trials=0,hits=0;
  g.screen=Screen::Battle;g.layer=Layer::None;g.previous=Layer::None;
  g.opts.animation=1;g.opts.effects=2;g.opts.fpsLimit=60;g.dt=1.f/60;
  g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
  g.t=g.stageTime=6.f;g.firstHand=false;g.hand=0;
  d.cap=30;d.fcap=55;d.player=21;d.femme=12;d.drinks=3;
  d.rules[0]=Twice;d.rules[1]=0;
  d.bottles[0]=1;d.bottles[1]=6;d.bottles[2]=2;d.tallyBottles();
  r.check(g.p.art.redEdge.handle!=0,"wine mask ready");
  for(int mode=0;mode<2;++mode)for(int look=0;look<=3;++look)for(int level=1;level<=2;++level){
   g.setPhase(mode?P::Hand:P::Bottle);
   g.pt=g.handEnter=3.f;g.camTilt=mode?1.f:0.f;
   g.boardFlip=0.f;g.boardIndex=0;g.bottleFocus=-1;
   g.visualF=12;g.visualP=21;g.run.look=look;g.time=4.f;
   g.battleLoad.reduced=true;g.battleLoad.compact=level==2;
   r.check(g.syncAtmosphere(),"watch active hand or bottle");
   g.p.allowReuse=true;r.render();
   for(int i=0;i<5;++i){
    if(i==1)g.visualP+=1;
    if(i==2){g.visualF+=1;g.frame+=3;}
    if(i==3)g.time+=.05f;
    Tex spare;
    if(i==4)std::swap(spare,g.p.art.redEdge);
    g.time+=.001f;++g.frame;
    const auto count=g.p.reuseCount;
    g.render();gpu::framePixels(now);gpu::present();
    if(!i){hits+=g.p.reuseCount>count;}
    g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
    r.check(now==ref,"load response matches uncached pixels");
    if(i==4)std::swap(spare,g.p.art.redEdge);
    g.p.allowReuse=true;r.render();++trials;
   }
  }
  r.check(trials==80&&hits==16,"identical atmosphere samples reuse settled high-dose table");
  log("Pressure draws %d high-dose hits %d",trials,hits);
  // The number planes stay independent. A hovering bottle must still
  // bounce even when the previous rack was cached only a frame ago.
  g.setPhase(P::Bottle);g.run.look=2;g.camTilt=0.f;
  g.pt=3.f;g.boardFlip=0.f;g.boardIndex=0;g.bottleFocus=-1;g.saying.clear();
  const int oldChanges=d.changes;d.changes=1;
  int rackChecks=0;
  for(bool compact:{false,true}){
   g.battleLoad.reduced=true;g.battleLoad.compact=compact;
   g.p.cachedScene=nullptr;g.p.allowReuse=true;
   d.bottles[0]=1;d.bottles[1]=6;d.bottles[2]=2;d.tallyBottles();
   g.time=g.t=g.stageTime=6.001f;
   for(int i=0;i<3;i++)g.poppedAt[i]=g.time-1.f;
   r.render();
   for(int step=0;step<7;++step){
    if(step==0)g.time+=1/60.f;
    if(step==1)std::swap(d.bottles[0],d.bottles[2]);
    if(step==3)g.poppedAt[1]=g.time-.05f;
    if(step==4)g.poppedAt[1]=g.time-.1f;
    if(step==5)g.poppedAt[1]=g.time-1.f;
    if(step==6)g.opts.animation=0;
    const auto old=g.p.reuseCount;
    g.render();gpu::framePixels(now);gpu::present();
    const auto work=gpu::work();
    const bool hit=g.p.reuseCount!=old;
    if(step==0||step==4)log("Rack repeat compact=%d step=%d draws=%u area=%.2f",int(compact),step,work.draws,work.pixels/(W*H));
    if(step==0||step==2)r.check(hit,"share settled rack with synchronized table");
    if(step==1||step==3||step==5||step==6)r.check(!hit,"shelf key covers bottle order, live bounce and light clock");
    g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
    r.check(ref==now,"shelf, numbers, aura and moving bottles match uncached reference");
    g.p.allowReuse=true;r.render();++rackChecks;
   }
   g.opts.animation=1;
  }
  d.changes=oldChanges;d.bottles[0]=1;d.bottles[2]=2;d.tallyBottles();
  r.check(rackChecks==14,"measure both synchronized shelf rates");
  g.opts.fpsLimit=30;r.check(!g.syncAtmosphere(),"30 fps remains unchanged");
  g.opts.fpsLimit=60;g.layer=Layer::Pause;r.check(!g.syncAtmosphere(),"pause remains unchanged");
  g.layer=Layer::None;g.transition=.12f;r.check(!g.syncAtmosphere(),"keep fade clock");
  g.transition=0;g.setPhase(P::Judge);r.check(!g.syncAtmosphere(),"score clock unchanged");
  g.setPhase(P::Drink);r.check(!g.syncAtmosphere(),"drink clock unchanged");
  g.screen=Screen::Explore;r.check(!g.syncAtmosphere(),"roaming remains unchanged");
  g.battleLoad={};g.screen=Screen::Battle;g.setPhase(P::Hand);g.run.look=0;g.opts.effects=1;
 }
 // Test the arrival clock and each distinct settled candle cel. Both load
 // levels keep the same cadence but the red mask combines only at level 2.
 {
  const auto original=g.live;const auto initialDevice=g.device;const auto keepPhase=g.phase;
  g.screen=Screen::Battle;g.device.quality=Quality::Fast;g.layer=Layer::None;
  g.transition=0;g.opts.effects=2;g.opts.fpsLimit=60;g.run.look=0;g.d.player=0;
  g.opts.animation=1;g.handEnter=0;
  g.pt=0;unsigned cameras=0;
  for(P phase:{P::Bottle,P::Hand,P::Glass,P::Target,P::Discard,P::Skill,P::SkillEffect,P::FlipCoin,P::CoinResult}){
   g.phase=phase;g.battleLoad={};
   if(g.syncAtmosphere()&&g.lampRate()==24.f)++cameras;
   g.battleLoad.reduced=true;
   if(g.syncAtmosphere()&&g.lampRate()==12.f)++cameras;
   g.layer=Layer::Pause;
   if(!g.syncAtmosphere()&&g.lampRate()==24.f)++cameras;
   g.layer=Layer::None;g.opts.fpsLimit=30;
   if(!g.syncAtmosphere()&&g.lampRate()==24.f)++cameras;
   g.opts.fpsLimit=60;
  }
  // Once the hand arrives, the frame and the fan hide most of the
  // room. Layered smoke / grain on the rack also repeats a candle pair.
  // A camera move, a film and an arriving simple rack keep their full clock.
  g.battleLoad={};g.phase=P::Hand;g.handEnter=2.f;
  r.check(g.lampRate()==12.f,"settled hand uses distinct candle cels");
  g.phase=P::Bottle;g.pt=choice::travel-.001f;
  r.check(g.lampRate()==24.f,"full rate until the simple rack arrives");
  g.pt=choice::travel;
  r.check(g.lampRate()==12.f,"settled simple rack uses each distinct candle picture");
  g.pt=0;g.run.look=1;
  r.check(g.lampRate()==12.f,"layered rack uses distinct candle cels");
  g.run.look=0;g.d.player=25;g.d.cap=40;
  r.check(g.lampRate()==12.f,"dose rack uses distinct candle cels");
  g.phase=P::Skill;
  r.check(g.lampRate()==24.f,"full clock during an unpressured film");
  g.phase=P::Drink;
  r.check(!g.syncAtmosphere()&&g.lampRate()==24.f,"leave the drinking and score clock alone");
  log("Adaptive lighting: %u/36 cadence cases",cameras);
  r.check(cameras==36,"synchronise the selection room, reduce only under pressure");
  g.live=original;g.device=initialDevice;g.phase=keepPhase;g.battleLoad={};
 }
 // In the layered rooms even the first two 60 Hz samples are expensive.
 // Allow an exact repeat before there have been any missed deadlines.
 // Quantize the environmental layers only. The character, moving selection,
 // animation frame and score must still match a live redraw.
 {
  const auto initial=g.live;const auto initialDevice=g.device;
  const auto keepPhase=g.phase;
  g.screen=Screen::Battle;g.layer=Layer::None;g.previous=Layer::None;
  g.opts.animation=1;g.opts.effects=2;g.opts.fpsLimit=60;
  g.firstHand=false;g.hand=0;g.actorFace=1;g.used=Multiply;g.usedAt=0;g.usedLv=1;
  g.skillDuration=4.f;g.device.quality=g.p.world.quality=Quality::Fast;
  g.dt=1.f/60;g.d.cap=40;g.d.fcap=55;g.d.femme=12;g.d.tax=0;g.visualF=12;
  g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;g.battleLoad={};
  int stable=0,trials=0;
  for(P phase:{P::Bottle,P::Hand,P::Target,P::Skill,P::SkillEffect,P::FlipCoin,P::CoinResult}){
   for(int look:{0,1,2,3}){
    g.setPhase(phase,4.f);g.target=1;g.handEnter=3.f;g.camTilt=phase==P::Hand?1.f:0.f;
    g.boardFlip=0.f;g.boardIndex=0;g.bottleFocus=-1;g.saying.clear();
    g.run.look=look;g.d.player=look==1?10:29;g.visualP=float(g.d.player);
    g.p.cachedScene=nullptr;g.p.allowReuse=true;
    for(int i=0;i<4;i++){
     g.t=g.time=g.stageTime=6.001f+i/60.f+(i==3?1.f/24:0.f);g.pt=1.5f+i/60.f;g.focusTime=.35f+i/60.f;++g.frame;
     if(i==2){g.visualP+=1;g.d.player++;}
     const auto old=g.p.reuseCount;
     g.render();gpu::framePixels(now);gpu::present();
     if(i==1&&old!=g.p.reuseCount&&g.p.previous.panel.mode)++stable;
     if(i==2&&old!=g.p.reuseCount)r.check(!g.p.previous.panel.mode,"changed score invalidates the dial");
     if(i==3)r.check(old==g.p.reuseCount,"new candle picture updates before reuse");
     g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
     r.check(ref==now,"keep dynamic foreground at high dose");
     g.p.allowReuse=true;r.render();++trials;
    }
   }
  }
  log("Layered room: %d redraw comparisons, %d of 28 first-tick hits",trials,stable);
  r.check(stable==28,"avoid redrawing a stationary layered table before a pressure spike");
  g.live=initial;g.device=initialDevice;g.phase=keepPhase;g.battleLoad={};
 }
 // Under persistent pressure allow one complete cycle of the
 // two-cel candle sheet to span five panel frames. The character,
 // active trick and focus widgets must follow every simulation step.
 {
  const auto initial=g.live;const auto initialDevice=g.device;
  const auto keepPhase=g.phase;
  g.screen=Screen::Battle;g.layer=Layer::None;g.previous=Layer::None;
  g.opts.animation=1;g.opts.effects=2;g.opts.fpsLimit=60;
  g.firstHand=false;g.hand=0;g.actorFace=1;g.used=Check;g.usedAt=0;g.usedLv=1;
  g.skillDuration=3.f;g.device.quality=g.p.world.quality=Quality::Fast;
  g.dt=1.f/60;g.run.look=2;g.d.cap=30;g.d.fcap=55;
  g.d.player=21;g.d.femme=12;g.d.tax=0;g.visualP=21;g.visualF=12;
  g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
  g.d.bottles[0]=1;g.d.bottles[1]=6;g.d.bottles[2]=2;g.d.tallyBottles();
  unsigned trials=0,hits=0,transitions=0;
  for(P phase:{P::Bottle,P::Hand,P::Glass,P::Target,P::Skill,P::SkillEffect,P::FlipCoin,P::CoinResult}){
   g.setPhase(phase,3.f);g.target=1;g.handEnter=3.f;g.camTilt=phase==P::Hand?1.f:0.f;
   g.boardFlip=0.f;g.boardIndex=0;g.bottleFocus=-1;g.saying.clear();
   g.opts.fpsLimit=60;g.battleLoad.reduced=true;g.battleLoad.compact=true;
   g.p.cachedScene=nullptr;g.p.allowReuse=true;
   for(int step=0;step<7;++step){
    const float t=step/60.f;
    g.t=g.time=g.stageTime=6.001f+t;g.pt=1.48f+t;g.focusTime=.35f+t;
    if(step==5)g.battleLoad.compact=false;
    // Change to the independent clock by choosing the 30 Hz cap.
    if(step==6){g.battleLoad.reduced=false;g.opts.fpsLimit=30;}
    const auto old=g.p.reuseCount;
    g.render();gpu::framePixels(now);gpu::present();
    const bool hit=g.p.reuseCount!=old;
    if(step>=1&&step<=4)hits+=hit;
    if(step>=5)transitions+=!hit;
    g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
    if(ref!=now)log("Ambient comparison phase=%d step=%d",int(phase),step);
    r.check(ref==now,"keep live actors and prompts during sustained pressure");
    g.p.allowReuse=true;r.render();++trials;
   }
  }
  log("Pressure table: %u checks, %u of 32 repeat hits, %u mode changes",trials,hits,transitions);
  r.check(hits==32&&transitions==16,"stable choice and trick stops survive a complete candle cel");
  g.live=initial;g.device=initialDevice;g.phase=keepPhase;g.battleLoad={};
 }
 // The steady dial during tricks, glass selection and toasts can
 // share the table. The gauge flow, tax, tilt and impacts must stay live.
 {
  const auto initial=g.live;const auto initialDevice=g.device;
  const auto keepPhase=g.phase;
  g.screen=Screen::Battle;g.layer=Layer::None;g.previous=Layer::None;
  g.used=Check;g.usedAt=0;g.usedLv=1;g.skillDuration=3.f;g.checkLead=0;g.pickLead=0;
  g.visualF=7;g.visualP=9;g.d.cap=23;g.d.fcap=29;g.d.player=9;g.d.drinks=3;
  g.d.rules[0]=Twice;g.d.rules[1]=0;g.d.breakCup=false;g.duelLead=0;
  g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;g.camTilt=0;
  g.opts.animation=1;g.opts.effects=1;g.opts.fpsLimit=60;g.device.quality=Quality::Fast;
  g.p.world.quality=Quality::Fast;g.dt=1.f/60;g.actorFace=1;
  int trials=0,held=0;unsigned fresh=0,cheap=0;
  for(P phase:{P::Skill,P::SkillEffect,P::Target,P::FlipCoin,P::CoinResult,
               P::Cheers,P::Drink,P::Reveal,P::Glass,P::Start}){
   g.setPhase(phase,3.f);g.pt=phase==P::Drink?.48f:1.55f;
   g.d.tax=0;g.d.drinks=3;g.target=1;
   g.run.look=0;g.d.chosen=1;g.p.allowReuse=true;
   // Prime once, advance the liquid by part of one candle tick,
   // then change the visible score and the three eyes independently.
   g.t=g.time=g.stageTime=6.f;g.p.cachedScene=nullptr;
   g.visualP=phase==P::Glass?99.05f:9.05f;
   for(int step=0;step<5;++step){
    if(step==1){g.time+=.013f;g.visualP+=.35f;}
    if(step==2)g.visualP+=.15f;
    if(step==3)g.d.drinks=1;
    if(step==4){g.d.tax=7;g.profile.coins+=23;}
    const auto old=g.p.reuseCount;
    g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();
    const auto n=gpu::work().draws;
    const bool hit=g.p.reuseCount!=old;
    g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
    if(ref!=now)log("Use board mismatch phase=%d step=%d",int(phase),step);
    r.check(ref==now,"keep all trick and toast pixels including gauge tips and score updates");
    if(step==1){
     const bool panel=hit&&g.p.previous.panel.mode!=0;
     held+=panel;cheap+=n;fresh+=gpu::work().draws;
     log("Use board phase=%d retained=%d full=%u replay=%u",int(phase),panel,gpu::work().draws,n);
    }
    if(step==2||step==3)r.check(!hit,"changed score and changed rule eyes invalidate the old foreground");
    ++trials;g.p.allowReuse=true;r.render();
   }
  }
  // Leaving the hand can hold the camera for a second, while its
  // backlight still moves with camTilt on every simulation step.
  int exits=0;
  for(P phase:{P::Glass,P::Target,P::Skill,P::SkillEffect,P::Discard,P::Bottle}){
   g.setPhase(phase);g.d.tax=0;g.duelLead=phase==P::Glass?1.f:0.f;
   g.pt=phase==P::Glass?.125f:1.55f;
   g.t=g.time=g.stageTime=6.f;g.camTilt=.42f;g.p.cachedScene=nullptr;
   g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();
   if(g.p.cachedScene)log("Exit tilt redundant resolve phase=%d",int(phase));
   r.check(!g.p.cachedScene,"skip unrepeatable hand exit resolves");
   g.p.allowReuse=false;g.render();gpu::framePixels(ref);gpu::present();
   r.check(ref==now,"keep moving hand exit backlight");
   ++exits;
  }
  log("Exit tilt phases=%d",exits);
  g.p.allowReuse=true;g.camTilt=g.duelLead=0;
  log("Optim boards samples=%d held=%d draws=%u -> %u",trials,held,fresh,cheap);
  r.check(held==10&&cheap<fresh,"settled action boards share the table, moving liquid stays active");
  g.live=initial;g.device=initialDevice;g.phase=keepPhase;
 }
 // Check the table by itself so the character and selection prompts
 // cannot conceal a missing face. Include both extremes of camera sway.
 struct TableStop{Vec eye;float pitch,fov;World::Shot shot;unsigned ceiling;};
 const TableStop stops[]={
  {{0,40,170},0,70,World::Shot::Base,3500},
  {{0,20,165},-15,70,World::Shot::Hand,3300},
  {{0,65,170},0,71,World::Shot::Base,3900},
  {{0,0,165},0,70,World::Shot::Toast,3200},
  {{0,-20,145},0,71,World::Shot::Glass,2300}
 };
 for(const auto& stop:stops){
  bool hand=stop.shot==World::Shot::Hand;
  auto& world=g.p.world;
  const auto shot=stop.shot;
  int poses=0;unsigned low=10000,peak=0;
  for(float yaw:{-.51f,0.f,.51f})for(float pitch:{-.5f,0.f,.5f})for(int light=0;light<5;light++){
   Camera pose;pose.set(stop.eye,-90.f+yaw,stop.pitch+pitch,stop.fov);
   auto compare=[&](Bytes& b,bool cull){
    world.maskTable=cull;
    gpu::begin();if(hand)gpu::handWindow(true);
    world.drawTable(pose,3,light,shot);
    if(hand)gpu::handWindow(false);
    gpu::finish();gpu::framePixels(b);gpu::present();
    return gpu::work().triangles;
   };
   auto full=compare(ref,false),shown=compare(now,true);
   if(ref!=now)log("Choice table mismatch %d y=%.2f p=%.2f light=%d",hand,yaw,pitch,light);
   r.check(ref==now,"selection table isolated pixels with sway");
   low=min(low,shown);peak=max(peak,shown);++poses;
   r.check(full>shown,"selection table smaller than full set");
  }
  log("Board table y=%.0f checks=%d tris=%u..%u",stop.eye.y,poses,low,peak);
  r.check(peak<stop.ceiling,"settled cameras omit hidden textured surfaces");
 }

 return r.failures?33:0;
}
// Compare each distinct player film sample after bilinear filtering on a
// coloured background. The decoded source and playback clock are shared.
static int checkFilms(Game& g){
 auto& p=g.p;auto& m=p.overlay;
 Bytes expected,actual;
 int n=0,cropped=0,invalid=0,worst=0;double before=0,after=0,maximum=0;
 for(const char* key:{"T_PLAYER_BELL_A","T_PLAYER_BLOODVOMIT_A","T_PLAYER_COINTOSS_A_01","T_PLAYER_DOPING_A",
                     "T_PLAYER_HAMMER_A","T_PLAYER_ICEPICK_A","T_PLAYER_LIGHTER_A","T_PLAYER_PRAY_A",
                     "T_PLAYER_PRAY_SOUL_A","T_PLAYER_PUKEYKISS_A","T_PLAYER_RESETSHOT_A","T_PLAYER_TWOHAND_A"}){
  if(!m.open(p.movies,tag(key)))return 34;
  double a=0,b=0;
  for(u32 j=0;j<m.head.count;j++){
   if(j&&m.entries[j].offset==m.entries[j-1].offset)continue;
   auto shot=[&](Bytes& out,Quality q){
    p.world.quality=q;gpu::begin();
    gpu::rect(0,0,W,H,rgb(144,51,202));
    p.film(key,(j+.23f)*1000.f/m.head.rate);
    gpu::finish();gpu::framePixels(out);gpu::present();
    return gpu::work();
   };
   auto full=shot(expected,Quality::Native),fast=shot(actual,Quality::Fast);
   if(m.index!=int(j)||actual.size()!=expected.size()||actual.empty()||full.draws!=fast.draws)return 35;
   double pixels=0;int peak=0;
   if(actual!=expected)for(size_t k=0;k<actual.size();k++){
    int delta=abs(int(actual[k])-int(expected[k]));
    peak=max(peak,delta);pixels+=delta;
   }
   double mean=pixels/actual.size();
   maximum=max(maximum,mean);worst=max(worst,peak);
   if(mean>.01||peak>5){if(invalid++<10)log("FILM EDGE %s #%u mean=%.6f peak=%d",key,j,mean,peak);}
   a+=full.pixels-W*H;b+=fast.pixels-W*H;
   ++n;cropped+=fast.pixels<full.pixels*.99;
  }
  before+=a;after+=b;log("Film %s fragments %.1f%%",key,100*b/max(1.,a));
 }
 log("Films %d samples, %d trimmed, coverage %.2f%%, max mean=%.6f peak=%d, %d failures",n,cropped,100*after/before,maximum,worst,invalid);
 return n<730||cropped<400||after>before*.8||invalid?36:0;
}
// Every card, including interrupted play and rapid changes of action,
 // keeps the camera and hand at their authored sampling rates.
// Compare a complete redraw with the accelerated path on both sides
// of every transparency boundary. Sample the whole panel, including
// the subtitle shadow and last row, and keep the reveal clock running.
static int checkTransferCover(Game& g){
 if(!g.p.world.load())return 9;
 g.live=Record{};g.opts=Options{};g.profile.seenHelp=15;g.profile.hasIntro=1;
 g.run.firstWin=1;g.run.wins=1;g.run.tier=2;g.run.look=1;
 g.run.candles=g.profile.stats().lives;g.beginDuel();g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 g.used=Kiss;g.usedAt=0;g.usedLv=1;g.target=-1;g.d.kiss=true;
 g.d.player=8;g.d.cap=21;g.d.femme=43;g.d.fcap=63;g.visualF=43;g.visualP=8;
 g.kissVariant=0;g.saying.clear();g.speakTime=0;g.actorFace=1;g.camTilt=0;
 g.skillDuration=g.length(actionMovie(Kiss));
 g.setPhase(Phase::KissAction,g.skillDuration);
 g.p.allowReuse=true;g.opts.effects=2;g.opts.fpsLimit=60;
 int failed=0,pairs=0,hidden=0,eligible=0,wrong=0,badPixel=0,miss=0;
 Bytes ref,now;
 u32 before=0,after=0;
 auto sample=[&](int n,bool paused=false,bool crop=false){
  ++g.frame;g.dt=1.f/g.opts.fpsLimit;g.pt=(n+.25f)/24.f;g.t=g.stageTime=g.time=3.25f+g.pt;
  g.layer=paused?Layer::Pause:Layer::None;g.p.overlay.bottom=crop?H-3:H;
  bool expect=!paused&&!crop&&n>=37&&n<=255;
  bool skipped=false;
  for(int pass=0;pass<2;pass++){
   g.p.allowReuse=!pass;u32 reused=g.p.reuseCount;g.render();
   if(g.p.pendingTable||g.p.deferred||gpu::captureLayer)++failed;
   if(!paused&&(g.p.overlay.clip!=tag("T_PLAYER_PUKEYKISS_A")||g.p.overlay.index!=n||g.p.overlay.compact))++miss;
   if(!pass)skipped=!g.p.world.calls&&reused==g.p.reuseCount;
   else if(!g.p.world.calls)++failed;
   auto& pixels=pass?ref:now;
#ifdef __vita__
   u32 draws=gpu::frameCost().draws;
   gpu::present();gpu::wait();
   const auto* fb=static_cast<const u32*>(vita2d_get_current_fb());
   if(!fb){++failed;return;}
   pixels.resize(W*H*3);
   for(int i=0;i<W*H;i++){
    auto p=fb[i];pixels[i*3]=u8(p);pixels[i*3+1]=u8(p>>8);pixels[i*3+2]=u8(p>>16);
   }
#else
   u32 draws=gpu::work().draws;gpu::framePixels(pixels);gpu::present();
#endif
   if(expect)(pass?before:after)+=draws;
  }
  ++pairs;hidden+=skipped;eligible+=expect;
  if(skipped!=expect)++wrong;
  if(now!=ref){
   if(badPixel<5){
    size_t i=0;while(i<now.size()&&i<ref.size()&&now[i]==ref[i])++i;
    log("Transfer mismatch n=%d at byte %zu covered=%d cropped=%d pause=%d",n,i,skipped,crop,paused);
   }
   ++badPixel;
  }
 };
 for(int n=0;n<294;++n)sample(n);
 for(int variant=0;variant<4;variant++){
  g.kissVariant=variant;g.run.look=variant;g.d.player=variant==3?15:8;
  g.opts.effects=variant?2:0;g.opts.fpsLimit=variant%2?30:60;
  g.opts.showFps=variant==2;
  for(int n:{0,35,36,37,37,38,103,103,181,212,253,254,255,255,256,257,293})sample(n);
  sample(101,true);sample(101,false,true);sample(101);sample(255);sample(5);
 }
 g.layer=Layer::None;g.p.overlay.bottom=H;g.p.allowReuse=true;g.opts.showFps=0;
 log("COVER pairs=%d eligible=%d hidden=%d wrong=%d pixelDiff=%d misses=%d draws=%u->%u errors=%d",
      pairs,eligible,hidden,wrong,badPixel,miss,before,after,failed);
 return failed||wrong||miss||badPixel||hidden<219||!after||after*2>=before?32:0;
}
static int checkFocus(Game& g){
 if(!g.p.world.load())return 9;
 Rig r{g};
 g.live=Record{};g.opts=Options{};g.profile.seenHelp=7;g.profile.hasIntro=1;
 g.profile.coins=216;g.run.firstWin=1;g.run.hard=1;g.profile.level=6;g.profile.xp=30;
 g.run.candles=g.profile.stats().lives;g.beginDuel();g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 g.usedAt=0;g.usedLv=1;g.target=2;g.glass=2;g.d.cups[1].known=1;g.knownBefore=2;g.visualF=1;g.visualP=5;
 g.d.bottles[0]=g.d.bottles[1]=2;g.d.bottles[2]=1;g.d.tallyBottles();
 g.saying.clear();g.speakTime=0;g.actorFace=1;g.camTilt=0;
 constexpr int count=42;
 vector<Bytes> reference(count);Bytes now;int idx[count]{};
 double peak=0;int samples=0;unsigned hits=0,all[2]{},worst=0;
 for(int test=0;test<10;test++){
  const int rates[]={60,60,60,60,60,40,30,23,60,60};
  const int ids[]={Check,DoubleDrink,Cool,Multiply,Bell,Smash,Doping,Flip,Reset,Check};
  g.used=ids[test];g.skillDuration=g.length(actionMovie(g.used));g.run.look=test%4;
  g.target=(g.used==Check||g.used==Smash||g.used==Multiply)?2:-1;
  g.d.player=test==4?g.d.cap:0;
  unsigned a[2]{},kept=0;double err=0;
  for(int pass=0;pass<2;pass++){
   g.dt=1.f/rates[test];
   g.p.allowReuse=pass!=0;g.setPhase(Phase::Skill,g.skillDuration);
   for(int i=0;i<count;i++){
    float s=i/float(rates[test]);
    g.pt=(test==9?.23f:.71f)+s;g.t=g.time=g.stageTime=3.25f+s;
    g.layer=(test==1&&i==13)?Layer::Pause:Layer::None;
    if(i==27)g.setPhase(Phase::Skill,g.skillDuration),g.pt=.71f+s;
    unsigned old=g.p.reuseCount;
    g.render();gpu::framePixels(pass?now:reference[i]);gpu::present();
    auto work=gpu::work();
    r.check(work.width==W&&work.height==H&&!g.p.overlay.compact,"card at panel resolution");
    a[pass]+=work.draws;
    if(!pass){idx[i]=g.p.overlay.index;continue;}
    ++samples;
    bool same=g.p.reuseCount!=old;
    if(same){++hits;++kept;}
    if(i==27||(test==1&&(i==13||i==14)))r.check(!same,"new phase or pause must refresh");
    r.check(idx[i]==g.p.overlay.index,"preserve the current action frame");
    if(now==reference[i])continue;
    r.check(same,"fresh skill backgrounds match control");
    uint64_t delta=0;unsigned far=0;
    for(size_t p=0;p<now.size();++p){
     int x=abs(int(now[p])-int(reference[i][p]));delta+=unsigned(x);far+=x>24;
    }
    err=max(err,double(delta)/now.size());worst=max(worst,far);
   }
  }
  peak=max(peak,err);for(int k=0;k<2;k++)all[k]+=a[k];
  log("Focus id=%d rate=%d held=%u draws=%u -> %u worst mean=%.5f",g.used,rates[test],kept,a[0],a[1],err);
 }
 log("Focus %d frames, held %u, submissions %u -> %u, peak %.5f/255, channels over 24 at worst %u",samples,hits,all[0],all[1],peak,worst);
 r.check(samples==420&&hits>=25&&all[1]<all[0],"reuse at panel resolution without missing card frames");
 r.check(peak==0&&!worst,"background exactly matches a full redraw");
 // Identical table and unknown cups should leave only the live
 // foreground over the cached surface. A reveal, ring or multiplier
 // must change the shot immediately. Compare against direct rendering.
 g.layer=Layer::None;g.run.look=2;g.opts.effects=2;g.opts.fpsLimit=60;
 g.d.cap=40;g.d.player=27;g.camTilt=0;g.dt=1/60.f;g.d.tax=0;
 int sharedBase=0,comparisons=0;
 for(auto phase:{Phase::Skill,Phase::FlipCoin,Phase::CoinResult}){
  g.used=Flip;g.target=2;g.setPhase(phase,3.f);g.pt=.62f;
  g.p.cachedScene=nullptr;g.p.allowReuse=true;
  g.d.cups[0]={1,1,0,0,1};g.d.cups[1]={1,1,0,0,1};g.d.cups[2]={2,5,0,0,1};
  g.stageTime=g.time=6.001f;g.t=6.f;g.coinTime=.21f;
  r.render();
  for(int step=0;step<9;++step){
   if(step==1)g.d.cups[0].known=1;
   if(step==2)g.cupLitAt[0]=g.time-.4f;
   if(step==3)g.d.cups[0].known=0;
   if(step==4)g.d.cups[2].factor=2;
   if(step==5)g.d.cups[2].factor=1;
   if(step==6)g.d.cups[1].side=1;
   if(step==7)g.d.cups[1].side=0;
   if(step==8)g.time+=.125f;
   g.coinTime+=.02f;g.time+=.001f;g.pt+=.001f;
   const auto reused=g.p.reuseCount;
   g.render();gpu::framePixels(now);gpu::present();
   const auto load=gpu::work();
   if(step==0&&g.p.reuseCount>reused&&load.pixels<1.6*W*H)++sharedBase;
   g.p.allowReuse=false;g.render();gpu::framePixels(reference[0]);gpu::present();
   r.check(now==reference[0],"cup numbers, orbit, dimming and coin remain live");
   ++comparisons;g.p.allowReuse=true;r.render();
  }
 }
 log("Action bases: %d checks, %d shared",comparisons,sharedBase);
 r.check(sharedBase==3,"merge stationary cups and shade into the retained table");
 // With a moving camera a cache hit cannot account for less overdraw.
 // Check the real overlay, including a rewind and both translucent ends.
 g.layer=Layer::None;g.run.look=2;g.opts.effects=2;g.opts.animation=1;
 g.opts.fpsLimit=30;g.dt=1.f/30;g.d.cap=40;g.d.player=30;
 g.camTilt=.25f;g.firstHand=false;g.handEnter=1.f;g.battleLoad={};
 g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 int clips=0,saved=0,open=0,narrow=0;
 for(auto id:{Check,DoubleDrink,Cool,Multiply,Bell,Smash,Doping,Flip,Reset}){
  g.used=id;g.target=id==DoubleDrink?-1:1;
  g.skillDuration=g.length(actionMovie(id));g.setPhase(Phase::Skill,g.skillDuration);
  for(float progress:{.01f,.15f,.22f,.28f,.43f,.50f,.53f,.76f,.82f,.91f,.95f,.48f,.05f}){
   g.pt=g.skillDuration*progress;
   auto shot=[&](bool optimize,Bytes& pixels){
    g.p.allowReuse=optimize;g.p.cachedScene=nullptr;
    g.render();gpu::framePixels(pixels);gpu::present();
    r.check(!g.p.handInset&&!gpu::inset,"restore overlay clip before buttons");
    return gpu::work().pixels;
   };
   const double full=shot(false,reference[0]);
   const int index=g.p.overlay.index;
   const double fast=shot(true,now);
   r.check(now==reference[0]&&index==g.p.overlay.index,"keep movie and table pixels on seek");
   const auto& film=g.p.overlay;
   if(film.buffers[film.buf].handBorder==32){
    ++narrow;
    r.check(fast<full,"32-pixel action border should reduce work");
   }
   if(fast+W*H*.5<full)++saved;
   if(fast==full)++open;
   ++clips;
  }
 }
 log("Action frame limits %d covered, %d open of %d, %d narrow",saved,open,clips,narrow);
 r.check(narrow>=9,"use intermediate opaque edges on all nine hand moves");
 r.check(saved>=24&&open>=15,"omit hidden table tiles only inside an opaque action frame");
 for(auto phase:{Phase::Discard,Phase::Target,Phase::Skill}){
  g.setPhase(phase);g.pt=.1f;
  if(phase==Phase::Skill)g.checkLead=.4f;
  g.p.allowReuse=false;g.render();gpu::framePixels(reference[0]);gpu::present();
  const double full=gpu::work().pixels;
  g.p.allowReuse=true;g.render();gpu::framePixels(now);gpu::present();
  r.check(now==reference[0]&&gpu::work().pixels+W*H*.5<full&&!gpu::inset,"static frame covers target, discard and close");
 }
 g.camTilt=g.checkLead=0;g.opts.fpsLimit=60;g.p.allowReuse=true;
 return r.failures?43:checkTransferCover(g);
}
// WB_MainGame_SkillCard tints a print in linear light. The PC recording
// shows both the red requirement and the very same card once usable.
static int checkCardLight(Game& g){
 Rig r{g};g.live=Record{};g.opts=Options{};g.d=Duel{};
 g.profile.coins=0;g.d.cap=20;g.d.add(Check);g.hand=0;g.screen=Screen::Battle;
 auto draw=[&](int player,int tax,Phase p,bool back=false){
  g.d.player=player;g.d.tax=tax;g.setPhase(p);
  g.p.begin();g.p.rect(0,0,W,H,black);
  g.drawCard(0,480,272,276,0,false,back);
  g.p.finish();Bytes image;gpu::framePixels(image);gpu::present();return image;
 };
 auto light=draw(2,0,Phase::Hand);r.check(g.d.status(g.profile,g.run,0)==Usable,"card can be used");
 auto low=draw(0,0,Phase::Hand);r.check(g.d.status(g.profile,g.run,0)==NeedDrunk,"card needs alcohol");
 auto cost=draw(2,1,Phase::Hand);r.check(g.d.status(g.profile,g.run,0)==NoMoney,"card tax");
 auto check=[&](const Bytes& actual,float factor){
  int measured=0,large=0;double sum=0;
  for(int y=163;y<381;y++)for(int x=420;x<540;x++)for(int k=0;k<3;k++){
   int offset=3*(y*W+x)+k;
   float s=light[offset]/255.f;
   float l=(s<=.04045f?s/12.92f:powf((s+.055f)/1.055f,2.4f))*factor;
   float target=l<=.0031308f?l*12.92f:1.055f*powf(l,1/2.4f)-.055f;
   double delta=fabs(actual[offset]-target*255);
   ++measured;sum+=delta;if(delta>3)large++;
  }
  log("Card light factor=%.1f components=%d mean=%.3f above3=%d",factor,measured,sum/measured,large);
  r.check(sum/measured<.65&&large<500,"linear light, preserve card pigments");
 };
 check(low,.5f);check(cost,.2f);
 auto bytes=g.p.art.bytes;
 r.check(draw(0,0,Phase::Hand)==low&&draw(2,1,Phase::Hand)==cost&&g.p.art.bytes==bytes,"reuse cached print without new surfaces");
 r.check(draw(2,0,Phase::Hand)==light&&draw(0,0,Phase::Discard)==light,"restored and discard cards retain colour");
 r.check(draw(2,0,Phase::Hand,true)==draw(0,0,Phase::Hand,true),"blind cards reveal no status");
 // The deal overlay is only showing the hand. It must not darken an
 // inspection card just because the previous three glasses were revealed.
 for(auto& glass:g.d.cups)glass.known=true;
 r.check(draw(2,0,Phase::Hand)==cost&&g.d.status(g.profile,g.run,0)==AllChecked,"all revealed in ordinary selection");
 r.check(draw(2,0,Phase::DrawCards)==light,"dealt card ignores the previous glasses");
 r.check(draw(0,0,Phase::DrawCards)==light&&draw(2,1,Phase::DrawCards)==light,"deal overlay retains original colour");
 r.check(draw(2,0,Phase::Hand)==cost,"return to a disabled hand after deal");
 // The target loses its question mark, lights up, then shows its value.
 // Compare fixed poses, so this cannot depend on the mixer or wall time.
 g.phase=Phase::SkillEffect;g.layer=Layer::None;g.landing=false;
 g.d=Duel{};g.knownBefore=0;g.used=Check;g.target=1;g.opts.animation=1;
 for(auto& glass:g.d.cups){glass.power=5;glass.known=0;}
 auto cup=[&](float t,int mask,int fx=1,bool fire=false){
  g.pt=t;g.opts.effects=fx;
  for(int i=0;i<3;i++)g.d.cups[i].known=(mask>>i)&1;
  g.p.begin();g.p.rect(0,0,W,H,black);g.drawGlasses(fire);g.p.finish();
  Bytes image;gpu::framePixels(image);gpu::present();return image;
 };
 auto diff=[&](const Bytes&a,const Bytes&b,int x,int y,int w,int h){
  int n=0;
  for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++){
   int off=3*((H-1-j)*W+i);
   if(memcmp(&a[off],&b[off],3))n++;
  }
  return n;
 };
 auto strength=[&](const Bytes& img){
  int n=0;
  for(int y=451;y<=465;y++)for(int i=23;i<=41;i++)for(int sign:{-1,1}){
   int off=3*((H-1-y)*W+480+i*sign);
   n+=min(img[off],min(img[off+1],img[off+2]));
  }
  return n;
 };
 auto untested=cup(.7f,0),dark=cup(.24f,2);auto base=gpu::work();
 r.check(diff(dark,untested,440,312,80,82)>80,"hide the target question mark during check");
 r.check(diff(dark,untested,0,404,W,H-404)==0,"no light before the recorded onset");
 auto half=cup(.353f,2),lit=cup(.44f,2);auto costLit=gpu::work();
 r.check(strength(dark)<strength(half)&&strength(half)<strength(lit),"progressive check light");
 r.check(strength(lit)>32000&&strength(lit)<63000,"bright, unsaturated side bands");
 r.check(diff(cup(.55f,2),lit,440,312,80,82)==0&&diff(dark,lit,0,0,W,398)==0,"keep number hidden until fire opens");
 r.check(cup(.55f,2,0)==dark,"effects off suppresses the base glow");
 auto revealed=cup(.60f,2);
 r.check(diff(cup(.75f,2),revealed,440,312,80,82)==0,"both recorded digits are visible by 0.60 s");
 r.check(diff(lit,revealed,440,312,80,82)>80,"reveal label");
 r.check(diff(revealed,cup(1.05f,2),438,448,84,24)>280,"the projected magic circle turns");
 r.check(diff(dark,lit,0,0,425,H)+diff(dark,lit,535,0,W-535,H)==0,"neighbours unchanged");
 // The glass digit has a white centre without retinting the score widget.
 int ink=0;
 for(int y=337;y<387;y++)for(int x=460;x<500;x++){
  const u8* a=&revealed[3*((H-1-y)*W+x)];
  ink+=a[0]>238&&a[1]>238&&a[2]>236;
 }
 r.check(ink>220,"white glass number");
 auto behind=cup(.85f,2,1,true),front=cup(.85f,4,1,true);
 auto middle=cup(.85f,2),side=cup(.85f,4);
 auto covered=[&](const Bytes&a,const Bytes&b,int x){
  int n=0;
  for(int y=337;y<387;y++)for(int i=x-20;i<x+20;i++){
   int p=3*((H-1-y)*W+i);
   if(a[p]>240&&a[p+1]>240&&b[p]<215)++n;
  }
  return n;
 };
 r.check(covered(middle,behind,480)>18&&covered(side,front,579)==0,"fire in front of centre and behind side digit");
 g.knownBefore=2;
 auto known=cup(.1f,2),both=cup(.50f,6);
 r.check(diff(known,revealed,440,312,80,82)==0&&diff(both,known,420,310,105,185)==0,"already visible power and light stay on");
 g.knownBefore=0;
 r.check(costLit.draws==base.draws+1,"one submission for the combined light");
 auto* mat=g.p.art.get(tag("circleMat"));
 r.check(mat&&mat->w==80&&mat->h==80,"one compact ring texture");
 log("Glass white ink %d pixels, fire overlap %d/%d",ink,covered(middle,behind,480),covered(side,front,579));
 log("Cup check sampled intensity %d -> %d -> %d, draws %u -> %u",strength(dark),strength(half),strength(lit),base.draws,costLit.draws);
 return r.failures?46:0;
}
// The PC test has no background movie directory. A transient failure
// must allow a retry, and a valid duration must survive file detachment.
static bool verifyDurations(Game&g){
 constexpr const char* names[]={
  "T_EVENT_010_090","T_PLAYER_LIGHTER_A","T_PLAYER_TWOHAND_A","T_PLAYER_ICEPICK_A",
  "T_PLAYER_PRAY_A","T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A",
  "T_PLAYER_COINTOSS_A_01","T_PLAYER_PUKEYKISS_A","T_PLAYER_RESETSHOT_A",
  "T_FAM_DRINK_A_TYPEA_01","T_FAM_CHEERS_A_TYPEC_02"};
 auto& movies=g.p.movies;
 g.clipTimes.clear();
 FileReader source;source.swap(movies.file);
 bool ok=g.length(names[0])==0&&g.clipTimes.empty();
 source.swap(movies.file);
 float expected[sizeof(names)/sizeof(*names)]{};
 int i=0;
 for(auto name:names){
  auto* file=movies.find(tag(name));
  Movie::Header h{};
  if(!file||!movies.read(file->off,&h,sizeof(h))||!h.count||!h.rate)return false;
  expected[i]=1000.f*h.count/h.rate;
  if(g.length(name)!=expected[i++])return false;
 }
 source.swap(movies.file);
 int checks=0;
 for(int n=0;n<40;n++){
  i=0;
  for(auto name:names)checks+=g.length(name)==expected[i++];
 }
 source.swap(movies.file);
 ok=ok&&checks==520&&g.length("missing-movie")==0&&g.clipTimes.size()==13;
 log("Movie clocks: %d / 520 repeated durations with file detached, retry and missing check=%d",checks,int(ok));
 g.clipTimes.clear();
 return ok;
}
static int workload(Game&g){
 if(!verifyDurations(g))return 48;
 if(!verifyShortAudio(g.sound))return 49;
 if(!verifySmallArt())return 47;
 g.p.allowReuse=false; // Measure the cost of a new pose.
 using P=Phase;
 if(!g.p.world.load())return 9;
 Rig r{g};
 {
  // The border must retain the exact nine translucent rectangles and
  // painter order, including all four single-pixel rounded corners.
  const bool hints=g.keyHints;g.keyHints=false;
  for(float y:{441.f,437.25f}){
   const float x=690.f;
   Bytes control,current;
   gpu::begin();
   const u32 line=rgb(255,255,255,123);
   g.p.rect(x-54,y-13,108,27,rgb(0,0,0,216));
   g.p.rect(x-53,y-14,106,1,line);g.p.rect(x-53,y+14,106,1,line);
   g.p.rect(x-55,y-12,1,25,line);g.p.rect(x+54,y-12,1,25,line);
   g.p.rect(x-54,y-13,1,1,line);g.p.rect(x+53,y-13,1,1,line);
   g.p.rect(x-54,y+13,1,1,line);g.p.rect(x+53,y+13,1,1,line);
   gpu::finish();gpu::framePixels(control);gpu::present();
   gpu::begin();g.actionButton("",x,y);gpu::finish();gpu::framePixels(current);
   auto cost=gpu::work();gpu::present();
   r.check(current==control,"unchanged button border and opacity");
   r.check(cost.draws==1,"one submission for the action button");
  }
  g.keyHints=hints;
 }
 {
  // Match the individually blended card strips on two hand layouts.
  // The gold highlight must remain on top, including the shared edges.
  const auto opts=g.opts;
  const auto oldHand=g.d.count;
  const int oldUsed=g.used,oldAt=g.usedAt,oldLevel=g.usedLv;
  const float oldTime=g.pt;
  g.opts.animation=1;g.opts.effects=1;
  int poses=0;unsigned before=0,after=0;
  Bytes control,current;
  for(int layout:{2,6})for(int tick=0;tick<=26;tick++){
   g.d.count=layout;g.usedAt=(tick+1)%layout;g.used=1+(tick*7)%10;g.usedLv=1+tick%2;g.pt=tick/60.f;
   auto*t=g.p.art.get(tag(fmt("card%d_%d",g.used,g.usedLv)));
   if(!t)return 49;
   gpu::begin();
   if(g.pt<.43f){
    float progress=g.pt/.43f,f=1-progress,h=169.f,w=h*.565f,dx=w/16.f;
    float x=clamp(g.cardX(g.usedAt),113.f,830.f)-w*.5f,top=322-41*progress;
    g.p.center("soft",x+w*.5f,top+h*f,188,86,alpha(rgb(254,85,54),.58f*f));
    for(int i=0;i<16;++i){
     float n=g.p.art.fire[int(g.pt*24)%12][i]/255.f;
     float edge=sat(f*1.30f-.15f+(n-.5f)*.38f);if(edge<=0)continue;
     float l=x+w*i/16.f,thick=min(9.f,edge*h)*(.36f+n);
     gpu::quad(*t,l,top,dx+.5f,h*edge,alpha(white,sat(f*3)),0,t->w*i/16.f,0,t->w/16.f,t->h*edge);
     g.p.rect(l,top+h*edge-thick,dx+.3f,thick,alpha(rgb(249,84,45),sat(f*3)));
     g.p.rect(l,top+h*edge-2,dx+.3f,2,alpha(gold,sat(f*3)));
    }
   }
   gpu::finish();gpu::framePixels(control);before+=gpu::work().draws;gpu::present();
   gpu::begin();g.drawBurn();gpu::finish();gpu::framePixels(current);
   after+=gpu::work().draws;gpu::present();
   r.check(control==current,"identical hand burn particles");
   ++poses;
  }
  g.opts=opts;g.d.count=oldHand;g.used=oldUsed;g.usedAt=oldAt;g.usedLv=oldLevel;g.pt=oldTime;
  log("Action burn: %d poses, %u -> %u draws",poses,before,after);
  r.check(before>1000&&after*10<=before*7,"batch at least 30 percent of burn draws");
 }
 const auto& geometry=g.p.world.swatches;
 for(const auto& block:geometry.visible){
  const auto addr=reinterpret_cast<uintptr_t>(block.ptr);
  r.check(block.count&&block.count%3==0&&block.count<geometry.ni&&!(addr&3)&&
   addr>=reinterpret_cast<uintptr_t>(geometry.v+geometry.nv)&&
   addr+block.count*sizeof(u16)<=reinterpret_cast<uintptr_t>(geometry.ind),"aligned hidden-face indices in reserved space");
  unsigned j=0;
  for(unsigned i=0;i<geometry.ni&&j<block.count;i+=3)
   if(!memcmp(geometry.ind+i,block.ptr+j,3*sizeof(u16)))j+=3;
  r.check(j==block.count,"every retained triangle uses the original indices in order");
 }
 unsigned samples=0;uint64_t allTri=0,allDraws=0;
 auto view=[&](string name,bool roam=false){
  auto& world=g.p.world;
  g.p.allowReuse=false;
  r.render();
  r.render(("load-"+name+"-3").c_str());
  auto m=gpu::work();
  log("LOAD %s q=3 size=%dx%d triangles=%u draws=%u world=%d quads=%.2f",name.c_str(),m.width,m.height,m.triangles,m.draws,world.calls,m.pixels/(W*H));
  r.check(m.draws>0&&m.triangles>0&&g.device.directScene()&&world.quality==Quality::Fast,"direct performance meshes");
  r.check(m.width==W&&m.height==H,"panel resolution during play and transitions");
  if(roam){allTri+=m.triangles;allDraws+=m.draws;++samples;}
  if(name=="board")r.check(m.draws<=80,"one submission for each score halo and each board material");
  if(name=="hand"||name=="skill"||name=="glass"){
   const auto prior=g.run.look;
   Bytes before,after,shorter;
   for(int light=0;light<5;light++){
    g.run.look=light;
    auto shot=[&](Bytes& out,bool packed){
     world.packTable=packed;
     g.render();gpu::framePixels(out);gpu::present();return gpu::work();
    };
    world.maskTable=false;
    auto a=shot(before,false),b=shot(after,true);
    world.maskTable=true;
    // Without the optional textured ranges retain the original mask
    // guarantees, including the full fallback for a close glass shot.
    const bool ready=world.swatches.ready;
    world.swatches.ready=false;
    auto fallback=shot(shorter,true);
    world.swatches.ready=ready;
    r.check(before==shorter&&fallback.draws==b.draws,"screen-space occlusion retains every visible pixel");
    if(name=="glass")r.check(fallback.triangles==b.triangles,"full index range after close camera");
    else r.check(fallback.triangles+500<=b.triangles,"shorten opaque draw from a fixed table camera");
    auto c=shot(shorter,true);
    r.check(ready&&before==shorter&&c.draws<=fallback.draws,"material ranges keep every visible pixel");
    if(name!="hand")r.check(c.draws<fallback.draws,"omit fully hidden materials at a fixed camera");
    const unsigned saving=name=="glass"?1500:name=="skill"?950:600;
    r.check(c.triangles+saving<=b.triangles,"bound triangles at each selection stop");
    log("Table mask %s light=%d geometry=%u -> %u draws=%u -> %u identical=%d",name.c_str(),light,b.triangles,c.triangles,b.draws,c.draws,int(before==shorter));
    log("Table %s light=%d draws=%u -> %u identical=%d",name.c_str(),light,a.draws,b.draws,int(before==after));
    r.check(before==after&&a.triangles==b.triangles,"exact table colours and visible geometry");
    r.check(b.draws+10<=a.draws,"merge adjacent table surfaces");
   }
   g.run.look=prior;
  }
  g.p.allowReuse=true;
 };
 g.live=Record{};g.opts=Options{};g.opts.speed=3;g.profile.seenHelp=7;g.profile.hasIntro=1;
 g.profile.coins=216;g.run.firstWin=1;g.run.hard=1;g.profile.level=6;g.profile.xp=30;
 g.run.candles=g.profile.stats().lives;g.beginDuel();g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 g.t=g.time=g.stageTime=3.25f;g.focusTime=.31f;
 auto& d=g.d;g.hand=0;g.sel=1;
 d.bottles[0]=2;d.bottles[1]=2;d.bottles[2]=1;d.tallyBottles();
 auto frame=[&](P phase,float at,float tilt,const char* key){
  g.setPhase(phase);g.pt=at;g.camTilt=tilt;g.focusTime=.4f;view(key);
 };
 frame(P::Bottle,3.15f,0,"bottles");
 frame(P::Hand,1.3f,1,"hand");
 frame(P::Glass,1.5f,0,"glass");
 g.used=Check;g.usedAt=0;g.usedLv=1;g.target=2;
 g.glass=2;d.cups[1].known=1;g.knownBefore=2;g.visualF=1;g.visualP=5;
 g.skillDuration=g.length("T_PLAYER_LIGHTER_A");
 g.setPhase(P::Skill,g.skillDuration);g.pt=1.055f;g.camTilt=0;view("skill");
 d.cups[2].known=d.cups[1].known=0;g.visualF=g.visualP=0;g.glass=0;
 g.used=0;g.actorFace=1;d.cups[0]={2,5,0,1,1};d.cups[2]={1,1,0,2,1};d.chosen=1;g.late=false;
 g.setPhase(P::Reveal,2.75f);g.pickLead=.40f;g.glass=0;
 g.nextPhase();g.pt=1.27f;view("toast");
 g.nextPhase();g.pt=22.f/30;view("sip");
 g.pt=2.06f;g.nextPhase();g.pt=.11f;view("score");
 g.pt=.96f;view("board");
 {
  // A pair of different cards are destroyed on the same frame. The
  // surviving hand and its layout must be independent of that effect.
  auto old=d;
  g.setPhase(P::Discard,Game::burnEnd);g.camTilt=1;g.hand=2;
  d.handMax=2;d.count=0;d.add(Check);d.add(Check);d.add(DoubleDrink);d.add(Cool);
  g.discardMask=12;g.discardCount=2;g.duelReady=true;g.pt=1.21f;
  view("discard");
  unsigned hot=gpu::work().draws;
  // view() measures a direct draw and then restores reuse. Keep the
  // same path for the second count so the scissor and liquid cache
  // cannot be mistaken for particles. Compare both paths separately.
  g.p.allowReuse=false;
  g.pt=Game::burnStart+Game::burnSpan+.0001f;r.render();
  unsigned left=gpu::work().draws;
  for(float at:{1.21f,g.pt}){
   g.pt=at;Bytes full,replay;
   g.p.allowReuse=false;g.render();gpu::framePixels(full);gpu::present();
   g.p.allowReuse=true;
   for(int pass=0;pass<2;++pass){
    g.render();gpu::framePixels(replay);gpu::present();
    r.check(full==replay,"discard clipping preserves both burns and the surviving hand");
   }
  }
  log("Discard: two burns %u draws, finished %u",hot,left);
  r.check(hot>left&&hot<=left+4,"bounded discard draw calls");
  d=old;g.duelReady=false;g.hand=0;g.discardCount=0;g.discardMask=0;
 }
 g.run.prepareVisit(g.rng,g.profile,false,false);
 g.openBar(true);g.transition=g.tipTime=g.saveInd=0;g.t=4;
 const float spots[][5]={{0,45,-90,0,0},{0,45,-90,-24,0},{0,45,-30,0,0},
  {0,45,-160,2,0},{122,-105,-90,0,0},{228,-197,-86,4,0},{0,45,91,9,0},
  {-636,-457,15,0,2},{-1417,-567,-36,-5,1},{-1417,-567,160,1,1}};
 int index=0;
 for(auto& p:spots){
  auto& v=g.visit;v.x=p[0];v.y=p[1];v.yaw=p[2];v.pitch=p[3];v.room=int(p[4]);
  g.refreshPoints();g.locate();view(fmt("walk%02d",index++),true);
 }
 log("Walk sample mean %d views q=3 triangles=%.0f submissions=%.1f",samples,double(allTri)/samples,double(allDraws)/samples);
 r.check(samples==10&&allTri>0&&allDraws>0,"all ten walk views submitted");
 log("Workload %d frames, %d errors",r.count,r.failures);
 return r.failures?31:0;
}
}
