#include "render.hpp"
using namespace pg;
// Baseline broad phase, before subdividing into conservative clip planes.
static bool broad(const Camera& cam,const Chunk& c,bool table){
 if(table&&!World::onCounter(c))return false;
 if(!table&&(cam.pos.x> -425||cam.pos.x< -1360)&&
    (cam.pos.z< -200?c.pos.z-c.r> -100:c.pos.z+c.r< -200))return false;
 float tx=W*.5f/cam.focal,ty=H*.5f/cam.focal;
 float fx=sqrtf(1+tx*tx),fy=sqrtf(1+ty*ty);
 Vec off=c.pos-cam.pos;float z=off.dot(cam.dir);
 if(z+c.r<3||fabsf(off.dot(cam.right))>z*tx+fx*c.r||fabsf(off.dot(cam.up))>z*ty+fy*c.r)return false;
 return table||c.r>=3||z<=380;
}
// Use every source vertex and the GPU's exact clip matrix as an independent
// oracle. Every vertex of a skipped mesh must lie beyond one common side.
static bool clipped(const Camera& cam,const World::Item& i){
 const float* m=cam.m;
 int common=15;
 for(u32 j=0;j<i.head.nv&&common;j++){
  const auto& v=i.v[j];
  float x=m[0]*v.x+m[4]*v.y+m[8]*v.z+m[12];
  float y=m[1]*v.x+m[5]*v.y+m[9]*v.z+m[13];
  float w=m[3]*v.x+m[7]*v.y+m[11]*v.z+m[15];
  common&=(x>w+.01f?1:0)|(-x>w+.01f?2:0)|(y>w+.01f?4:0)|(-y>w+.01f?8:0);
 }
 return common!=0;
}
int main(){
 if(!gpu::init(false))return 1;
 World w;Bank bank;
 if(!bank.open("materials")||!w.readGeometry(~0u))return 2;
 for(const auto& entry:bank.list)w.mats.emplace(entry.id,Tex{});
 while(w.scannedItems<w.geometryHeader[0])if(!w.bindGeometry(93))return 3;
 int views=0,before=0,after=0,oldTris=0,newTris=0,interactive=0;
 auto verify=[&](Camera& cam,bool table){
  ++views;
  const auto& drawn=w.visibleSet(cam,table);
  vector<World::Item*> expected;
  for(auto& obj:w.items){
   auto& c=obj.head;
   if(!broad(cam,c,table))continue;
   ++before;oldTris+=c.ni/3;
   if(obj.owner)++interactive;
   if(expected.size()<drawn.size()&&drawn[expected.size()]==&obj){
    expected.push_back(&obj);++after;newTris+=c.ni/3;
    if(fabsf(obj.depth-(c.pos-cam.pos).dot(cam.dir))>.01f)std::exit(4);
   }else if(obj.owner||c.flags||!clipped(cam,obj)){
    printf("Unsafe rejection at %d item %d, table=%d\n",views,int(&obj-w.items.data()),table);
    std::exit(5);
   }
  }
  if(drawn!=expected||w.visibleSet(cam,table)!=expected)std::exit(6);
 };
 Camera cam;
 for(Vec eye: {Vec{0,40,170},Vec{60,-60,170},Vec{0,-20,170},Vec{539,17,170},
      Vec{-220,-75,170},Vec{305,-306,170},Vec{-1411,-633,-412},Vec{-605,-485,166},
      Vec{-1275,-519,-246},Vec{-444,142,163},Vec{0,0,165},Vec{123,219,182}}){
  for(int yaw=-180;yaw<180;yaw+=15)for(int pitch:{-33,-10,0,17,45})for(int f:{60,80,100}){
   cam.set(eye,float(yaw),float(pitch),float(f));
   verify(cam,false);verify(cam,true);
  }
 }
 printf("Visibility: %d views including camera cache, %d interactive batches kept, %d -> %d batches, %d -> %d triangles\n",views,interactive,before,after,oldTris,newTris);
 w.close();gpu::shutdown();
 if(!interactive||before==after||oldTris==newTris)return 7;
 return w.visibleItems.empty()&&!w.viewValid?0:8;
}

