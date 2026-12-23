#pragma once
#include "game.hpp"
namespace pg {
// A controller path shared by the video and the regression suite. No writes
// to Visit: the only way forward is Game::step with a pair of analogue sticks.
template<class Driver> struct Sticks{
 Driver& pad;
 Game&g;
 float distance=0,turns=0,peakStep=0;
 int frames=0;
 static float angle(float d){while(d>180)d-=360;while(d< -180)d+=360;return d;}
 void step(float x,float y,float a,float b,bool crossing=false){
  auto v=g.visit;
  pad.frame(0,x,y,a,b);
  float unit=hypotf(v.x-g.visit.x,v.y-g.visit.y);
  distance+=unit;peakStep=max(peakStep,unit);turns+=fabsf(angle(g.visit.yaw-v.yaw));frames++;
  bool automatic=crossing&&g.screen==Screen::Script&&g.story==Story::Meet&&v.x>56&&
                 g.visit.x<=56&&fabsf(g.visit.y-2)<=50;
  pad.check((g.screen==Screen::Explore||automatic)&&g.layer==Layer::None&&g.allowed(g.visit.x,g.visit.y),"legal movement");
  pad.check(unit<=(74.f+g.opts.pace*15.f)/30+.02f,"movement speed bound");
  pad.check(fabsf(angle(g.visit.yaw-v.yaw))<=(50+15*g.opts.sensitivity)/30.f+.02f,"right stick yaw bound");
 }
 void look(float yaw,float pitch,float rate=.63f){
  for(int i=0;i<190&&!pad.failed;i++){
   float dx=angle(yaw-g.visit.yaw),dy=pitch-g.visit.pitch;
   if(fabsf(dx)<.1f&&fabsf(dy)<.1f)return;
   float s=30.f/(50.f+15.f*g.opts.sensitivity);
   float easeX=min(rate,sqrtf(fabsf(dx))*.19f),easeY=min(rate,sqrtf(fabsf(dy))*.19f);
   step(0,0,clamp(dx*s,-easeX,easeX),clamp(dy*s*(g.opts.invert?1:-1)/.79f,-easeY,easeY));
  }
  pad.check(false,"right stick did not reach heading");
 }
 void go(float x,float y,float speed=.76f){
  for(int i=0;i<560&&!pad.failed;i++){
   float dx=x-g.visit.x,dy=y-g.visit.y;
   float d=hypotf(dx,dy);if(d<=1.1f)return;
   float a=g.visit.yaw*Deg,c=cosf(a),s=sinf(a);
   float k=min(speed,min(.13f+sqrtf(d)*.11f,30.f*d/(74.f+15*g.opts.pace)))/d;
   step((dy*c-dx*s)*k,(dx*c+dy*s)*k,0,0);
  }
  log("Blocked walking to %.1f %.1f from %.1f %.1f",x,y,g.visit.x,g.visit.y);
  pad.check(false,"walk controller stalled");
 }
 int find(Place p,int slot=-1){
  for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==p&&(slot<0||g.points[i].slot==slot))return i;
  pad.check(false,"interaction missing");return -1;
 }
 void aim(int i){
  if(pad.failed||i<0||i>=int(g.points.size()))return;
  Vec target=g.points[i].world-g.camera.pos;
  look(atan2f(target.y,target.x)/Deg,clamp(atan2f(target.z,hypotf(target.x,target.y))/Deg,-59.f,65.f));
  pad.check(g.near==i,"centre target in reach");
 }
 void report(const char* stage){
  log("Sticks %s frames=%d distance=%.1f cm yaw=%.1f deg maxStep=%.2f cm pos=%.1f,%.1f,%.1f",stage,frames,distance,turns,peakStep,g.visit.x,g.visit.y,g.camera.pos.z);
 }
 void entrance(){
  look(-173.f,1.f);go(454,37);go(177,37);look(-138.f,1.f);go(85,18);
  aim(find(Place::Femme));
 }
 void crossThreshold(){
  // Cross x=56 using the left stick only. No button or direct state change.
  for(int n=0;n<40&&!pad.failed&&g.screen==Screen::Explore;++n){
   float a=g.visit.yaw*Deg;step(sinf(a)*.65f,-cosf(a)*.65f,0,0,true);
  }
  pad.check(g.screen==Screen::Script&&g.story==Story::Meet,"opening event volume");
  report("entrance");
 }
};
struct WalkAudit{
 Game&g;bool failed=false;int count=0;
 void frame(u32 key=0,float x=0,float y=0,float a=0,float b=0){
  Input i;i.pressed=i.held=key;i.lx=x;i.ly=-y;i.rx=a;i.ry=b;g.step(i,1.f/30);
 }
 void check(bool ok,const char* msg){
  if(!ok&&!failed){
   log("Walk failed %s screen=%d near=%d room=%d position=%.1f %.1f yaw=%.1f pitch=%.1f",msg,int(g.screen),g.near,g.visit.room,g.visit.x,g.visit.y,g.visit.yaw,g.visit.pitch);failed=true;
  }
 }
 void capture(const char* name){
  for(int i=0;i<14;i++)frame();
  g.render();
#ifdef __vita__
  gpu::present();gpu::capture(fmt("ux0:data/PGST00001/walk-%s.ppm",name).c_str());
#else
  gpu::capture(fmt("build/screens/walk-%s.ppm",name).c_str());gpu::present();
#endif
  count++;
 }
 int run(){
  if(!g.p.world.load())return 9;
  g.live=Record{};g.opts=Options{};g.profile.coins=1200;
  g.play(Story::Intro);g.endScript();
  Sticks<WalkAudit> s{*this,g};
  capture("entry");s.entrance();capture("fam");s.crossThreshold();
  check(g.screen==Screen::Script&&g.story==Story::Meet,"opening conversation");if(failed)return 24;
  g.introBattle=0;g.run.firstWin=1;g.run.wins=3;g.run.prepareVisit(g.rng,g.profile,false,false);g.openBar();
  s.look(99,9);s.go(126,0);s.look(134,20);capture("opposite");
  s.go(22,-15);s.aim(s.find(Place::Mirror));capture("mirror");
  s.look(185,-5);s.go(-252,-5);s.aim(s.find(Place::FirstSoul,0));capture("soul");
  frame(Ok);check(g.screen==Screen::Soul,"inspect soul via walking");frame(Back);
  s.look(180,0);s.go(-309,12);s.aim(s.find(Place::Toilet));capture("door");
  frame(Ok);check(g.screen==Screen::Explore&&g.visit.room==0,"locked from bar");
  s.report("bar");if(failed)return 24;
  g.run.prepareVisit(g.rng,g.profile,true,false);
  g.lifeBefore=3;g.run.candles=2;
  g.play(Story::Loss);
  for(int j=0;j<int(g.lines.size());++j)if(g.lines[j].view=="life"){g.cue(j);break;}
  check(g.backdrop=="life","post-loss camera");capture("loss");
  for(int i=0;i<164;i++)frame();
  capture("candles");capture("out");
  g.endScript();s.aim(s.find(Place::Mirror));capture("bath");s.aim(s.find(Place::Bar));frame(Ok);
  check(g.visit.room==1&&g.visit.x> -1320&&g.screen==Screen::Explore,"lower landing");capture("bottom");
  s.look(30,34);s.go(-980,-287);capture("stairs");s.look(44,13);capture("paintings");s.look(30,32);
  g.checkpoint(InBar,false);auto mid=g.visit;
  check(g.saved.valid(),"save on stairs");g.resume();
  check(hypotf(mid.x-g.visit.x,mid.y-g.visit.y)<.2f,"resume on stairs");
  s.go(-620,-79);s.look(30,0);s.go(-530,-27);s.aim(s.find(Place::Bar));capture("upper");
  frame(Ok);check(g.screen==Screen::Script&&g.story==Story::WelcomeBack,"return conversation");s.report("stairs");
  capture("return");frame(Start);frame(Left);frame(Ok);
  check(g.screen==Screen::Battle&&g.visit.room==0,"next match after return");
  if(failed)return 24;
  g.run.prepareVisit(g.rng,g.profile,false,false);g.openBar();
  s.look(0,0);s.go(479,24);s.look(-90,0);s.go(479,-185);s.look(-144,0);
  s.go(410,-275);s.go(104,-314);s.go(-97,-314);s.go(-138,-267);s.aim(s.find(Place::Room));capture("backdoor");
  s.report("behind bar");
  if(failed)return 24;
  // Look back at each collected object using only the two sticks.
  // Inspecting a key must leave the pose, the coins and the tale alone.
  g.run.tier=3;g.run.wins=12;g.run.keys=7;g.run.promise=1;g.run.look=2;
  g.run.prepareVisit(g.rng,g.profile,false,true);
  // Match the observed blue host at the suit of armour in the fragment tour.
  for(int j=0;j<6;++j)if(g.visit.offers[j]==Dareka)std::swap(g.visit.offers[j],g.visit.offers[2]);
  g.visit.offers[2]=Dareka;
  g.openBar();g.notify(g.get("SYS_BAR_SEARCHSTART"),3.25f);
  for(int n=0;n<10;n++)frame();
  check(fabsf(g.visit.y)<.01f&&g.visit.rest,"after-glass position");
  capture("keys");for(int n=0;n<18;n++)frame();capture("search-start");
  int coins=g.profile.coins;
  for(int n:{0,1,2}){
   s.go(n==2?88:-82,-6);s.aim(s.find(Place::KeyItem,n));
   if(failed)return 24;
   Vec before=g.camera.pos;float yaw=g.visit.yaw,pitch=g.visit.pitch;
   frame(Ok);check(g.layer==Layer::ItemRead&&g.row==n,"read a displayed key");capture(n==0?"silver":n==1?"gold":"fragment");
   frame(n%2?Back:Ok);
   check(g.screen==Screen::Explore&&g.layer==Layer::None&&g.run.keys==7&&coins==g.profile.coins&&
         g.visit.yaw==yaw&&g.visit.pitch==pitch&&(before-g.camera.pos).norm()<.01f,"close key in place");
  }
  s.report("bar keys");
  check(s.distance>2700&&s.turns>660,"complete path");check(!g.p.art.missing,"all textures present");
  log("Manual exploration audit %d screenshots, errors=%d",count,int(failed));return failed?24:0;
 }
};
}
