#pragma once
#include "walk.hpp"
namespace pg {
// Test all regular interaction positions from their room's entry. The search
// only reads the navigation raster. The avatar always moves via the same two
// sticks as in the released game. Each rabbit is a separate spawn condition.
struct Roam{
 Game&g;
 static constexpr int cols=1220,rows=570;
 static float x(int i){return (i%cols)*2-1599;}
 static float y(int i){return (i/cols)*2-899;}
 static int index(float a,float b){return int((b+900)*.5f)*cols+int((a+1600)*.5f);}
 bool straight(float ax,float ay,float bx,float by,float margin){
  int steps=1+int(hypotf(bx-ax,by-ay));
  for(int q=0;q<=steps;q++){
   float w=float(q)/steps;
   float u=mix(ax,bx,w),v=mix(ay,by,w);
   if(!g.allowed(u,v)||!g.allowed(u+margin,v)||!g.allowed(u-margin,v)||!g.allowed(u,v+margin)||!g.allowed(u,v-margin))return false;
  }
  return true;
 }
 int reach(int i,int number){
  WalkAudit pad{g};Sticks<WalkAudit> s{pad,g};
  const auto point=g.points[i];
  vector<int> links(cols*rows,-1),fifo;int root=index(g.visit.x,g.visit.y);
  links[root]=root;fifo.push_back(root);
  int dest=root;float closest=1e6;
  for(size_t j=0;j<fifo.size();j++){
   int c=fifo[j];
   float dist=hypotf(point.x-x(c),point.y-y(c));
   if(dist<closest){closest=dist;dest=c;}
   for(int d:{1,-1,cols,-cols}){
    int z=c+d;
    if(z<0||z>=cols*rows||links[z]>=0||!g.allowed(x(z),y(z))||fabsf(x(z)-x(c))>2)continue;
    links[z]=c;fifo.push_back(z);
   }
  }
  pad.check(closest<56,"unreachable inspection spot");
  if(g.visit.room==1)pad.check(links[index(-1280,-460)]<0,"bathroom door must separate stair landing");
  vector<int> path;
  for(int c=dest;c!=root;c=links[c])path.push_back(c);
  while(!path.empty()&&!pad.failed){
   int next=int(path.size())-1;
   for(float padding:{2.2f,.25f,0.f}){
    for(int q=0;q<next;q++)if(straight(g.visit.x,g.visit.y,x(path[q]),y(path[q]),padding)){next=q;break;}
    if(next<int(path.size())-2)break;
   }
   int c=path[next];s.go(x(c),y(c));path.resize(next);
  }
  s.aim(i);
  if(!pad.failed){
   pad.capture(fmt("target%02d",number).c_str());
   pad.check(g.near==i,"steady aim did not keep target");
  }
  if(point.kind==Place::Notebook&&!pad.failed){
   pad.frame(Ok);pad.check(g.layer==Layer::Book&&g.tab==1,"book pile opens the notebook");
   pad.capture("notebook");pad.frame(Back);pad.check(g.layer==Layer::None&&g.screen==Screen::Explore,"book closes at pile");
  }
  if(point.kind==Place::Rabbit&&!pad.failed){
   auto coins=g.profile.coins;
   pad.frame(Ok);
   pad.check(g.screen==Screen::Memo&&!g.visit.rabbit&&g.profile.coins==coins+50,"rabbit reward");
   if(number==23){pad.capture("smoke");pad.capture("found");}
   pad.frame(Back);pad.check(g.screen==Screen::Explore,"close rabbit memo");
  }
  log("Target %02d room=%d kind=%d slot=%d %s at %.1f,%.1f,%.1f walked=%.1f cm frames=%d maxStep=%.2f cm %s",
    number,g.visit.room,int(point.kind),point.slot,point.name.c_str(),point.world.x,point.world.y,point.world.z,
    s.distance,s.frames,s.peakStep,pad.failed?"FAILED":"PASS");
  totalDistance+=s.distance;totalFrames+=s.frames;
  return int(pad.failed);
 }
 float totalDistance=0;int totalFrames=0;
 int run(){
  if(!g.p.world.load())return 9;
  int tested=0,failures=0;
  auto enter=[&](int room,int rabbit){
   g.live=Record{};g.opts=Options{};g.profile.coins=100;
   g.introBattle=0;g.run.firstWin=1;g.run.wins=4;g.run.paintings=2;
   g.run.barDrinks=1;g.run.candles=2;
   g.visit.room=room;g.visit.rest=room==2?1:0;g.visit.key=Silver;g.visit.rabbit=rabbit;
   for(int a=0;a<6;a++)g.visit.offers[a]=a;
   static const float starts[][2]={{0,40},{-1417,-567},{-320,-355}};
   g.visit.x=starts[room][0];g.visit.y=starts[room][1];
   g.visit.yaw=-90;g.visit.pitch=0;g.openBar();
  };
  enter(0,0);
  // The pile can appear in the centre of the projection from the far side
  // of a brick pillar. It must not be possible to read through that wall.
  for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::Notebook){
   g.visit.x=340;g.visit.y=-274;
   Vec v=g.points[i].world-Vec{340,-274,entry::eyeHeight};
   g.visit.yaw=atan2f(v.y,v.x)/Deg;g.visit.pitch=atan2f(v.z,hypotf(v.x,v.y))/Deg;
   g.locate();
   if(g.near==i||g.points[i].zoom>0){log("FAIL book visible through brick wall");failures++;}
  }
  for(int r=0;r<3;r++){
   enter(r,0);int n=int(g.points.size());
   for(int i=0;i<n;i++){enter(r,0);failures+=reach(i,++tested);}
  }
  enter(0,0);g.visit.used|=1;g.refreshPoints();g.locate();
  for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::Gramophone)failures+=reach(i,++tested);
  for(int k=1;k<=8;k++){
   enter(k==6?1:k==7?2:0,k);
   if(g.points.empty()||g.points.back().kind!=Place::Rabbit)return 25;
   failures+=reach(int(g.points.size())-1,++tested);
  }
  log("Roam %d targets including 8 rabbit locations: walked=%.1f cm frames=%d errors=%d",tested,totalDistance,totalFrames,failures);
  return tested!=30||failures||g.p.art.missing?25:0;
 }
};
}
