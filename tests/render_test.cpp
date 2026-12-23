#include "render.hpp"
using namespace pg;
int main(){
 if(!gpu::init(false))return 1;
 Paint p;
 if(!p.init()||!p.world.load())return 2;
 Camera c;
 struct View{Vec p;float yaw,pitch,fov;};
 View views[]={
 {{0,-20,170},-90,-4,68},
 {{0,-20,170},-90,-24,68},
 {{-220,-75,170},55,10,80},
 {{305,-306,170},-160,-1,80},
 {{-50,-20,170},-90,0,80},
 {{-1411,-633,-412},-30,0,80},
 {{-605,-485,166},150,0,80},
 {{-265,40,175},-44,0,80}};
 int i=0;
 for(auto&u:views){
  p.begin();
  c.set(u.p,u.yaw,u.pitch,u.fov);p.world.draw(c);
  if(i==0){
   p.fam("T_FAM_STANDBY_A_TYPEA_01",.25f,40,-15,880,495);
   p.img("box",225,353,510,118);p.center("pink",480,374,300,23);
   p.text("挑战加成",480,362,20,black,1);
   p.text("地狱之酒　酒诡卡　梵·醺儿　12345",480,396,21,paper,1);
  }
  if(i==1){
   for(int a=-1;a<=1;a++)p.pic("glass",480+98*a,278,57);
   for(int a=-2;a<=2;a++)p.pic("card1_1",480+a*114,460+6*a*a,200,white,a*.08f);
  }
  p.finish();
  gpu::capture(fmt("build/test%d.ppm",i).c_str());gpu::present();
  log("%d calls %d triangles",p.world.calls,p.world.tris);
  i++;
 }
 p.close();gpu::shutdown();return 0;
}
