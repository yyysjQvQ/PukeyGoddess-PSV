#include "table_visibility.inc"
#include "board_visibility.inc"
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
// Exploration tints the material before applying exposure. Preserve
// this order and the quantization of the original RGB values.
static u32 roomTint(u32 b,int look){
 if(!look)return b;
 const auto& g=barTone[clamp(look,0,4)];
 return rgb(min(255,int((b&255)*g[0])),min(255,int(((b>>8)&255)*g[1])),min(255,int(((b>>16)&255)*g[2])));
}
void World::prepareTable(u8* buffer){
 auto& pack=swatches;
 if(!pack.reserved)return;
 u32 count=0,nv=0,ni=0;
 const u32 flat=tag("flat");
 auto* vertices=reinterpret_cast<Vtx*>(buffer);
 auto* indices=reinterpret_cast<u16*>(vertices+TablePack::vertexLimit);
 // Four identical texels per swatch leave room for UV rounding.
 u32 palette[5][TablePack::slots*4]{},room[5][TablePack::slots*4]{};
 for(Item* part:foreground){
  auto& item=part->batch?*part->batch:*part;
  if(item.groupEnd||item.head.id!=flat||item.head.flags||item.owner)continue;
  Chunk c=item.head;
  const u16* ids=item.select(c,Quality::Fast);
  if(count>=TablePack::slots||c.nv>TablePack::vertexLimit-nv||c.ni>TablePack::indexLimit-ni)return;
  for(int j=0;j<5;j++){
   std::fill_n(palette[j]+count*4,4,tableTint(c,j));
   std::fill_n(room[j]+count*4,4,roomTint(c.color,j));
  }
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
 // Exploration already has the required vertex and index ranges.
 // Only the five small colour strips differ from battle lighting.
 for(int i=0;i<5;i++){
  auto& t=pack.untinted[i];
  if(!gpu::create(t,TablePack::slots*4,1))break;
  std::fill(room[i]+count*4,room[i]+TablePack::slots*4,white);
  gpu::upload(t,reinterpret_cast<u8*>(room[i]),t.w,1);
  t.solid=true;
 }
 // Two stops of the separate oak board fit after the palette's last
 // index, without growing the mapped arena. Retain the original material
 // order and leave each first index aligned to a four-byte boundary.
 static_assert(sizeof(boardMesh::parts)/sizeof(boardMesh::parts[0])==6,"board groups");
 if(boardMesh::yaw==boardView::yaw&&boardMesh::pivot.x==boardView::pivot.x&&
    boardMesh::pivot.y==boardView::pivot.y&&boardMesh::pivot.z==boardView::pivot.z&&
    sizeof(boardMesh::elements)==sizeof(boardView::visible)*3*sizeof(u16)&&
    checksum(boardMesh::vertices,sizeof(boardMesh::vertices))==boardView::vertexHash&&
    checksum(boardMesh::elements,sizeof(boardMesh::elements))==boardView::indexHash){
  u32 at=ni;
  for(int stop=0;stop<2;++stop)for(int group=0;group<6;++group){
   const auto& part=boardMesh::parts[group];
   const u32 first=at=(at+1)&~1u;
   for(u32 j=part.first;j<u32(part.first)+part.count;j+=3){
    if(!(boardView::visible[j/3]&(1u<<stop)))continue;
    if(at+3>TablePack::indexLimit){at=first;break;}
    memcpy(indices+at,boardMesh::elements+j,3*sizeof(u16));at+=3;
   }
   if(at>first)pack.board[stop][group]={indices+first,at-first};
  }
 }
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

#include "choice_visibility.inc"
// Prepare the optional textured ranges in a separate, aligned tail
// of the existing scene allocation. No per-frame index copies or reads
// back from the graphics driver. Verify the entire set of occluders.
void World::prepareChoices(u8* buffer){
 auto& pack=swatches;
 static_assert(std::size(choiceView::parts)==TablePack::parts,"table parts");
 if(!pack.v||!pack.focusStorage||quality!=Quality::Fast)return;
 // This camera spans all foreground groups, including the three
 // materials to the right of the rack. Preserve their painter order.
 Camera pose;pose.set({0,65,170},-90,0,71);
 const auto& view=visibleSet(pose,true);
 if(view.size()!=TablePack::parts)return;
 unsigned triangles=0,flat=0;
 const u16* ids[TablePack::parts]{};
 for(size_t i=0;i<view.size();++i){
  auto& item=*view[i];auto c=item.head;
  const auto& key=choiceView::parts[i];
  ids[i]=item.select(c,Quality::Fast);
  if(!item.t||!item.t->solid||c.id!=key.id||c.flags!=key.flags||c.nv!=key.nv||c.ni!=key.ni||
     checksum(item.v,c.nv*sizeof(Vtx))!=key.vertices||checksum(ids[i],c.ni*sizeof(u16))!=key.indices)return;
  if(item.groupEnd){
   if(item.groupStart!=flat||item.groupEnd!=flat+c.ni||
       (flat&&(!i||!view[i-1]->groupEnd)))return;
   ids[i]=pack.ind+flat;flat+=c.ni;
  }
  triangles+=c.ni/3;
 }
 if(flat!=pack.ni||triangles!=std::size(choiceView::visible))return;
 auto* out=reinterpret_cast<u16*>(buffer);u32 used=0;
 for(unsigned set=0;set<TablePack::sets;++set){
  unsigned triangle=0,first=0;
  for(unsigned i=0;i<TablePack::parts;++i){
   // The flat pieces occupy a single uninterrupted palette draw.
   if(!view[i]->groupStart){
    first=i;used=(used+1)&~1u;
    if(used>TablePack::focusBytes/sizeof(u16))return;
    pack.focus[set][i].ptr=out+used;
   }
   auto& part=pack.focus[set][first];
   for(unsigned j=0;j<choiceView::parts[i].ni;j+=3,++triangle){
    if(!(choiceView::visible[triangle]&(1u<<set)))continue;
    if(used+3>TablePack::focusBytes/sizeof(u16))return;
    memcpy(out+used,ids[i]+j,3*sizeof(u16));used+=3;part.count+=3;
   }
  }
 }
 pack.order=view;
 pack.ready=true;
}
int World::TablePack::selection(const Camera& c)const{
 if(!ready||c.pos.x!=0.f||fabsf(c.yaw+90.f)>.52f)return -1;
 const bool straight=c.yaw==-90.f;
 if(c.fov==70.f&&c.pos.y==20.f&&c.pos.z==165.f&&gpu::inset&&fabsf(c.pitch+15.f)<=.51f)
  return straight&&c.pitch==-15.f?2:1;
 if(fabsf(c.pitch)>.51f)return -1;
 if(c.fov==70.f){
  if(c.pos.y==40.f&&c.pos.z==170.f)return 0;
  if(c.pos.y==0.f&&c.pos.z==165.f)return straight&&c.pitch==0.f?5:4;
 }else if(c.fov==71.f){
  if(c.pos.y==65.f&&c.pos.z==170.f)return 3;
  if(c.pos.y==-20.f&&c.pos.z==145.f)return 6;
 }
 return -1;
}
