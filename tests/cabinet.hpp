#pragma once
#include "game.hpp"
namespace pg {
static int cabinetChecks(Game& g){
 if(!g.p.world.load())return 9;
 g.live=Record{};g.opts=Options{};g.profile.seenHelp=7;g.profile.hasIntro=1;
 g.device.quality=Quality::Fast;g.run.firstWin=1;g.profile.level=6;
 g.run.candles=g.profile.stats().lives;g.run.prepareVisit(g.rng,g.profile,false,false);
 g.openBar(true);g.transition=g.tipTime=g.saveInd=0;g.t=12.f;g.time=12.f;g.walked=370;
 g.run.paintings=2;
 const float spots[][4]={{0,35,-90,0},{0,95,-90,0},{0,-14,-90,-8},{-112,10,-70,0},{205,-6,-120,0},{350,-164,-162,4},{-312,-49,-45,0},{0,32,90,0},{420,-149,180,0},{-180,-250,0,0},{-268,-15,45,0},{0,33,-90,19}};
 auto& w=g.p.world;
 int faults=0;
 auto check=[&](bool ok,const char* why){if(!ok&&++faults<15)log("FAIL cabinet %s",why);};
 auto visit=[&](int i){
  const auto& spot=spots[i];
  auto& v=g.visit;v.x=spot[0];v.y=spot[1];v.room=0;v.yaw=spot[2];v.pitch=spot[3];
  g.refreshPoints();g.locate();
  g.render();gpu::present();
 };
 visit(0);
 log("Cabinet forward calls=%d triangles=%d",w.calls,w.tris);
 check(w.calls<=182,"at least 48 fewer submissions at the bar");
 check(w.tris==27633,"no change to visible meshes");
 auto& a=w.cabinet;
 check(a.used==192&&a.vertices&&a.image.handle,"all 36 cutouts in immutable room arena");
 int filled=0;for(bool v:a.loaded)filled+=int(v);
 check(filled==Cabinet::count&&Cabinet::slot(tag("flat"))<0,"only known panels");
 u8 pixel[4]={};
 check(!gpu::uploadRegion(a.image,nullptr,0,0,1,1)&&
       !gpu::uploadRegion(a.image,pixel,a.image.w-1,0,2,1)&&
       !gpu::uploadRegion(a.image,pixel,0,-1,1,1)&&
       !gpu::uploadRegion(a.image,pixel,0,0,1,a.image.h+1),"reject invalid regions");
 const int n=int(sizeof(spots)/sizeof(spots[0]));
 vector<Bytes> photos(n*4);
 vector<int> counts(n*4);
 Bytes image;
 auto capture=[&](int i,Bytes& b){
  g.run.look=i/n;visit(i%n);
  g.render();gpu::framePixels(b);gpu::present();
  check(!b.empty(),"capture");
 };
 int removed=0;
 for(int i=0;i<4*n;i++){
  w.joinCabinet=true;w.holdRims=true;capture(i,photos[i]);counts[i]=w.tris;
  int batched=w.calls;
  w.joinCabinet=false;w.holdRims=false;capture(i,image);
  check(image==photos[i],"back-to-front order, lighting and rim");
  check(w.tris==counts[i]&&w.calls>=batched,"no dropped triangles");
  removed+=w.calls-batched;
 }
 // Force the individual-texture fallback and compare the unscaled
 // source at three distances, at the edges, and on all four looks.
 w.close();w.packCabinet=false;
 if(!w.load())return 9;
 check(!w.cabinet.image.handle,"separate texture path");
 u64 total=0,samples=0;int peak=0;
 for(int i=0;i<4*n;i++){
  capture(i,image);
  check(w.tris==counts[i]&&image.size()==photos[i].size(),"fallback geometry");
  if(image.size()!=photos[i].size())return 37;
  u64 delta=0;int high=0;
  for(size_t j=0;j<image.size();j++){
   int diff=abs(int(image[j])-int(photos[i][j]));
   delta+=diff;high=max(diff,high);
  }
  total+=delta;samples+=image.size();peak=max(peak,high);
  if(delta>image.size()/100||high>4)log("Cabinet diff view=%d delta=%u peak=%d",i,unsigned(delta),high);
  check(delta<=image.size()/100&&high<=4,"only subtexel rounding");
 }
 log("Cabinet views=%d submissions saved=%d mean delta=%.7f largest=%d faults=%d",4*n,removed,double(total)/max(1.0,double(samples)),peak,faults);
 return faults?37:0;
}
}
