#include "render.hpp"
using namespace pg;
#include "edge_light.inc"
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
  // Expand by more than the largest 4.7-pixel silhouette displacement.
  float edge=w+.01f+(i.owner?.018f*max(0.f,w):0.f);
  common&=(x>edge?1:0)|(-x>edge?2:0)|(y>edge?4:0)|(-y>edge?8:0);
 }
 return common!=0;
}
int main(){
 if(!gpu::init(false))return 1;
 World w;Bank bank;
 if(!bank.open("materials")||!w.readGeometry(~0u))return 2;
 for(const auto& entry:bank.list)w.mats.emplace(entry.id,Tex{});
 while(w.scannedItems<w.geometryHeader[0])if(!w.bindGeometry(93))return 3;
 // Every door level must start with the exact two brass handles. The
 // face, its UVs and both offset outlines must use the same corners.
 u32 brass=0;
 for(auto& obj:w.items)if(obj.metal){
  brass+=obj.metal;
  for(Quality q:{Quality::Fast,Quality::Balanced}){
   Chunk c=obj.head;
   auto* ids=obj.select(c,q);
   if(c.ni>=obj.head.ni||c.ni<obj.metal||memcmp(ids,obj.ind,obj.metal*sizeof(u16))){
    printf("Brass not preserved in door detail %d\n",int(q));return 13;
   }
  }
 }
 if(brass!=484*3)return 14;
 u32 references=0,oldRim=0,newRim=0;
 if(!w.rim.handle)return 21;
 for(int k=2;k<23;k++)if(w.shapes[k].v){
  auto& shape=w.shapes[k];
  for(Quality q:{Quality::Fast,Quality::Balanced,Quality::Native}){
   Chunk s=shape.head;
   auto* whole=shape.select(s,q);
   u32 base=0,cursor=0;
   for(auto& obj:w.items)if(obj.owner==k){
    Chunk part=obj.head;auto* ids=obj.select(part,q);
    if(cursor+part.ni>s.ni)return 15;
    for(u32 j=0;j<part.ni;j++)if(whole[cursor++]!=base+ids[j])return 16;
    base+=part.nv;
   }
   if(cursor!=s.ni||base!=s.nv)return 17;
   // Compare the expanded stream, not just silhouettes on one side of
   // the camera. Different UV seams may share a position and a normal.
   const auto* r=q==Quality::Native?nullptr:&w.rims[k][int(q)];
   if(r&&r->ids.empty())r=nullptr;
   if(r&&(r->indices.size()!=s.ni||r->ids.size()>s.nv))return 22;
   vector<bool> seen(s.nv);
   for(u32 j=0;j<s.ni;++j){
    if(whole[j]>=s.nv)return 23;
    if(!seen[whole[j]])++oldRim;
    seen[whole[j]]=true;
    if(r&&r->indices[j]>=r->ids.size())return 24;
   }
   newRim+=r?u32(r->ids.size()):s.nv;
   for(int tone=0;tone<3;++tone){
    Camera view;
    const auto& start=shape.v[whole[0]];
    const Vec eye=tone==0?Vec{start.x,start.y,start.z}:tone==1?Vec{0,-20,170}:Vec{-1421,-520,-370};
    view.set(eye,34,-12,80);
    w.quality=q;
    gpu::begin3D(view);w.drawRim(view,k,tone,.98f);gpu::end3D();
    for(u32 j=0;j<s.ni;j++){
     const auto& v=shape.v[whole[j]];const auto* n=rimNormal[rimFirst[k]+whole[j]];
     Vec d=eye-Vec{v.x,v.y,v.z};
     float dot=d.x*n[0]+d.y*n[1]+d.z*n[2];
     float u=.5f+dot*(.5f/127)/std::max(1.f,d.norm());
     const Vtx want{v.x,v.y,v.z,u,(tone+.5f)*.25f};
     // Inspect the exact vertices now submitted by drawRim. Compact
     // meshes keep their own cache across multiple visible outlines.
     if(r&&r->lit.size()!=r->points.size())return 25;
     const auto& got=r?r->lit[r->indices[j]]:w.rimVertices[whole[j]];
     if(memcmp(&got,&want,sizeof(want)))return 25;
     ++references;
    }
   }
  }
 }
 printf("Rims: %u identical references, %u -> %u vertex calculations\n",references,oldRim,newRim);
 if(!references||newRim>=oldRim)return 26;
 int views=0,before=0,after=0,oldTris=0,newTris=0,interactive=0,culled=0,panes=0;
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
  w.quality=Quality::Fast;
  const auto& fast=w.visibleSet(cam,table);
  vector<World::Item*> compact;
  for(auto* obj:expected){
   // A translucent pane remains in the depth sort in exploration,
   // even when a later submit can be omitted. Verify every corner
   // against the original clip matrix, including the table shortcut.
   if(obj->head.flags==1){
    const bool absent=compact.size()>=fast.size()||fast[compact.size()]!=obj;
    if((absent&&!table)||(obj->clippedPane&&table))std::exit(19);
    if(absent||obj->clippedPane){
     if(!clipped(cam,*obj))std::exit(20);
     ++panes;
    }
    if(absent)continue;
   }
   if(obj->owner&&(compact.size()>=fast.size()||fast[compact.size()]!=obj)){
    if(!clipped(cam,*obj))std::exit(18);
    ++culled;continue;
   }
   if(!obj->batch)compact.push_back(obj);
   else{
    if(obj->owner||obj->head.flags||World::onCounter(obj->head)!=World::onCounter(obj->batch->head))std::exit(9);
    if(std::find(compact.begin(),compact.end(),obj->batch)==compact.end())compact.push_back(obj->batch);
   }
  }
  if(w.visibleSet(cam,table)!=compact||w.visibleSet(cam,table)!=compact)std::exit(10);
  w.quality=Quality::Balanced;if(w.visibleSet(cam,table)!=expected)std::exit(11);
  w.quality=Quality::Native;if(w.visibleSet(cam,table)!=expected)std::exit(12);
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
 printf("Prop culling: %d offscreen parts, %u full brass triangles, aligned silhouettes\n",culled,brass/3);
 printf("Clipped transparent panes: %d verified with all vertices\n",panes);
 if(!panes||!culled||!interactive||before==after||oldTris==newTris)return 7;
 return w.visibleItems.empty()&&!w.viewValid?0:8;
}
