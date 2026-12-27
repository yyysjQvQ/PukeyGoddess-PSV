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
 // Dust and moving smoke change on each direct frame. Never freeze
 // either layer to obtain a cache hit.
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
  g.time+=1.f/30;sample(false);
  g.time+=1.f/60;sample(true);
  d.player=d.cap;sample(false);sample(false);
  d.player=0;sample(false);
  g.run.look=look==3?1:look+1;sample(false);
  sample(true);
 }
 log("Ambient layers: %d draws compared with reference, %d cache hits",checks,hits);
 r.check(checks==54&&hits==18,"live ambient grade checks");
 // A changing candle tick rules out a cache hit. On a low frame rate,
 // a miss must not impose an extra full-panel pass.
 g.p.cachedScene=nullptr;g.run.look=0;g.opts.fpsLimit=60;g.dt=1.f/23;
 for(int i=0;i<12;++i){
  g.time+=g.dt;g.pt+=g.dt;
  sample(false);
  r.check(!g.p.cachedScene,"skip backdrop copy when the next candle tick must change");
 }
 g.dt=1.f/60;g.opts.fpsLimit=30;
 g.time=5.024f;sample(false);r.check(!g.p.cachedScene,"respect the lower frame cap");
 g.opts.fpsLimit=60;g.time=6.f;sample(false);
 g.time+=g.dt;sample(true);
 log("Slow frames: verified live images and direct rendering on guaranteed misses");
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
 return r.failures?43:0;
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
    auto c=shot(shorter,true);
    r.check(before==shorter&&c.draws==b.draws,"screen-space occlusion retains every visible pixel");
    log("Table mask %s light=%d geometry=%u -> %u identical=%d",name.c_str(),light,b.triangles,c.triangles,int(before==shorter));
    if(name=="glass")r.check(c.triangles==b.triangles,"full index range after close camera");
    else r.check(c.triangles+500<=b.triangles,"shorten opaque draw from a fixed table camera");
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
  g.pt=Game::burnStart+Game::burnSpan+.0001f;r.render();
  unsigned left=gpu::work().draws;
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
