#include "table_visibility.inc"
// The small untextured parts on the bar use a white texture and many
// different tints. Preserve the final 8-bit RGB of each part in its own
// swatch. All vertices of a triangle point inside the same solid colour.
// Keep the original buffers for every other camera and as a fallback.
static u32 tableTint(const Chunk& c,int look){
 constexpr u32 mat=tag("T_MAT_BASE"),wood=tag("T_Table01_C");
 const float* tint=barTone[clamp(look,0,4)];
 const u32 b=c.color;
 float k=c.id==mat?1.f:c.id==wood?.54f:.74f;
 float r=k,g=k,a=k;
 if(c.id==tag("Book_wleidix_Mid_2K_BaseColor")){r=.53f;g=.35f;a=.49f;}
 if(c.id==tag("Book_wldobay_Mid_2K_BaseColor")){r=.55f;g=.54f;a=.74f;}
 return rgb(min(255,int((b&255)*r*tint[0])),min(255,int(((b>>8)&255)*g*tint[1])),min(255,int(((b>>16)&255)*a*tint[2])));
}
void World::prepareTable(u8* buffer){
 auto& pack=swatches;
 if(!pack.reserved)return;
 u32 count=0,nv=0,ni=0;
 const u32 flat=tag("flat");
 auto* vertices=reinterpret_cast<Vtx*>(buffer);
 auto* indices=reinterpret_cast<u16*>(vertices+TablePack::vertexLimit);
 // Four identical texels per swatch leave room for UV rounding.
 u32 palette[5][TablePack::slots*4]{};
 for(Item* part:foreground){
  auto& item=part->batch?*part->batch:*part;
  if(item.groupEnd||item.head.id!=flat||item.head.flags||item.owner)continue;
  Chunk c=item.head;
  const u16* ids=item.select(c,Quality::Fast);
  if(count>=TablePack::slots||c.nv>TablePack::vertexLimit-nv||c.ni>TablePack::indexLimit-ni)return;
  for(int j=0;j<5;j++)std::fill_n(palette[j]+count*4,4,tableTint(c,j));
  const float u=(count+.5f)/TablePack::slots;
  for(u32 j=0;j<c.nv;j++){
   const auto& v=item.v[j];
   vertices[nv+j]={v.x,v.y,v.z,u,.5f};
  }
  for(u32 j=0;j<c.ni;j++)indices[ni+j]=u16(nv+ids[j]);
  item.groupStart=ni;ni+=c.ni;item.groupEnd=ni;nv+=c.nv;count++;
 }
 if(count<2)return;
 for(int light=0;light<5;light++){
  auto& tex=pack.lookup[light];
  if(!gpu::create(tex,TablePack::slots*4,1)){
   for(auto& t:pack.lookup)gpu::destroy(t);
   return;
  }
  // Unused columns must also be opaque before disabling blending.
  std::fill(palette[light]+count*4,palette[light]+TablePack::slots*4,white);
  gpu::upload(tex,reinterpret_cast<u8*>(palette[light]),tex.w,tex.h);
  tex.solid=true;
 }
 pack.v=vertices;pack.ind=indices;pack.nv=nv;pack.ni=ni;
 // These ranges apply only to this exact set of opaque triangles.
 // Keep the full set available on a different bank or camera.
 static_assert(tableView::runs==TablePack::views,"table views");
 constexpr size_t needed=TablePack::views*TablePack::perView*sizeof(u16);
 if((TablePack::vertexLimit-nv)*sizeof(Vtx)<needed||
    ni!=3*sizeof(tableView::visible)||
    checksum(vertices,nv*sizeof(Vtx))!=tableView::vertexHash||
    checksum(indices,ni*sizeof(u16))!=tableView::indexHash)return;
 for(unsigned view=0;view<TablePack::views;++view){
  // Use only the gap after the last vertex and before the original
  // index range. No increase to the GPU arena or the per-frame pool.
  u16* to=reinterpret_cast<u16*>(vertices+nv)+view*TablePack::perView;
  u32 used=0;
  for(u32 j=0;j<ni;j+=3){
   if(!(tableView::visible[j/3]&(1u<<view)))continue;
   if(used+3>TablePack::perView){used=0;break;}
   memcpy(to+used,indices+j,3*sizeof(u16));used+=3;
  }
  pack.visible[view]={to,used};
 }
}
