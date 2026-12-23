#include "render.hpp"
#include "board_mesh.inc"
#include "search_props.inc"
#include "flipbooks.inc"
#ifdef __vita__
#include <vitasdk.h>
#include <atomic>
#endif
namespace pg {
#include "drink.inc"
#include "interact.inc"
#include "edge_light.inc"
#include "ghost_poses.inc"
#include "mouth_light.inc"
// The actor's film already includes the character light. Bring only the
// skin paint of its matching lip layer into that space before stage grading.
// Each channel is anchored at black, original skin and white. Alpha is never
// touched. The ten ink-only mouth layers have no entry in the table.
static void lightMouth(u32 id,u8* rgba,int w,int h){
 if(id<mouthLights[0].id||id>mouthLights[sizeof(mouthLights)/sizeof(mouthLights[0])-1].id)return;
 for(const auto&m:mouthLights)if(m.id==id){
  u8 lut[3][256];
  for(int c=0;c<3;c++){
   int skin=m.skin[c],lit=m.face[c],top=255-skin;
   for(int v=0;v<=skin;++v)lut[c][v]=u8((v*lit+skin/2)/skin);
   for(int v=skin+1;v<256;++v)lut[c][v]=u8(lit+((v-skin)*(255-lit)+top/2)/top);
  }
  // With straight alpha, bilinear filtering still samples RGB from the
  // transparent side of a cutout. Extend only the adjacent skin colour,
  // never black ink or the coverage channel, across that one-texel seam.
  for(int y=0;y<h;++y)for(int x=0;x<w;++x){
   auto* px=rgba+4*(y*w+x);
   if(px[3]>=16){
    if(px[0]>=m.skin[0]-3&&px[1]>=m.skin[1]-5&&px[2]>=m.skin[2]-5){
     for(int c=0;c<3;c++)px[c]=m.face[c];
    }else for(int c=0;c<3;c++)px[c]=lut[c][px[c]];
    continue;
   }
   int skin=0,ink=0;
   for(int j=max(y-1,0);j<=min(y+1,h-1);j++)for(int i=max(x-1,0);i<=min(x+1,w-1);i++){
    auto* a=rgba+4*(j*w+i);
    if(a[3]<32)continue;
    if(a[0]>=140)skin+=a[3];else ink+=a[3];
   }
   for(int c=0;c<3;c++)px[c]=skin>ink?m.face[c]:0;
  }
  return;
 }
}
// The hand uses the same RGBA clear colour on all twelve cels. UE
// composites only the hand. Treat the exact unused field as transparent
// before upload. The authored colour channels and art bank stay intact.
// Apply the same window on both the synchronous and asynchronous paths.
static bool uploadImage(Tex&t,u32 id,u8* rgba,int w,int h,u32 trim,bool repeat){
 if(!repeat&&id==tag("flowField")&&w==256&&h==256){
  // Extract the veins from T_BoardLiquid_FlowNoise at upload time.
  // The tube is much taller than it is wide. Repeat the source along
  // its axis, using its other scales to bend and thin the contour.
  auto field=[&](int x,int y){return int(rgba[4*((y&255)*256+(x&255))]);};
  for(int y=0;y<256;++y)for(int x=0;x<256;++x){
   int value=5*field(x,y*8)+3*field(x*2+71,y*15)+2*field(x*3-y,y*24);
   int light=clamp(314-abs(value-1250),0,255);
   rgba[(y*256+x)*4+3]=u8(light);
  }
  for(u8* q=rgba;q<rgba+w*h*4;q+=4)q[0]=q[1]=q[2]=255;
 }
 if(w==800&&h==450&&!repeat&&trim==0x80000000u){
  for(const EdgeCell& c:drinkCells)if(c.id==id){
   if(c.y||c.x){
    for(int row=0;row<c.h;row++)
     memcpy(rgba+4*row*c.w,rgba+4*((row+c.y)*800+c.x),4*c.w);
   }
   trim=0x40000000u|(u32(c.x)<<16)|u32(c.y);
   w=c.w;h=c.h;
   for(u8* q=rgba;q<rgba+w*h*4;q+=4)
    if(q[0]==0&&q[1]==15&&q[2]==39&&q[3]==32)q[3]=0;
   break;
  }
 }
 // The blue, non-menu soul is emissive in the search camera. Match
 // the measured channel response without tinting its coverage or menus.
 if((w==210||h==210)&&!repeat){
  for(int j=8;j<16;j++)if(spiritCells[j].id==id){
   static const auto light=[](){
    std::array<u8,256> table{};
    constexpr int knots[][2]={{0,0},{6,13},{21,40},{45,74},{70,112},{110,151},{165,212},{205,255},{255,255}};
    for(int i=1;i<9;i++){
     auto a=knots[i-1],b=knots[i];int width=b[0]-a[0];
     for(int x=a[0];x<=b[0];x++)table[x]=u8(a[1]+((b[1]-a[1])*(x-a[0])+width/2)/width);
    }
    return table;
   }();
   for(auto* q=rgba;q<rgba+w*h*4;q+=4)for(int c=0;c<3;c++)q[c]=light[q[c]];
   break;
  }
 }
 // The check effect is emitted light on PC. Its core and the narrow
 // trailing ribbon use the same material. Preserve the source opacity.
 if(w==380&&h==285){
  for(const char* key:flips::TRICKEFFECT_FIRE_A_cells)if(tag(key)==id){
   for(auto* q=rgba;q<rgba+w*h*4;q+=4){
    q[0]=u8(max(int(q[0]),150+q[0]/14));
    q[1]=u8(min(255,158+q[1]/2));
    q[2]=255;
   }
   break;
  }
 }
 // MI_Board01 is a masked material. The alpha values in T_Board01_C
 // are all above the cutoff and must not show the stage through the wood.
 if(!repeat&&id==tag("board")&&w==340&&h==340)
  for(u8* q=rgba+3;q<rgba+w*h*4;q+=4)*q=255;
 if(!repeat&&id==tag("T_CloudNoise")&&w==256&&h==256){
  // The emissive mesh has no opacity in its PC colour map. Integrate
  // the lateral falloff of the 32-sided cone into the upload's alpha
  // so its two surfaces fade towards the edges without a fragment loop.
  float radial[256];
  for(int x=0;x<w;++x)radial[x]=sqrtf(fabsf(sinf((x+.5f)*2*Pi/w)));
  for(int y=0;y<h;++y){
   float z=(y+.5f)/h;
   float scatter=255.f*(.35f+.65f*ease((z-.45f)/.31f))*(1-ease((z-.858f)/.125f));
   for(int x=0;x<w;++x){
    auto* p=rgba+(y*w+x)*4;
    int a=int(radial[x]*scatter+.5f);
    // libvita2d's additive program has a source factor of ONE. Send
    // black outside the cone even when the colour map is bright there.
    for(int c=0;c<3;c++)p[c]=u8((p[c]*a+127)/255);
    p[3]=u8(a);
   }
  }
 }
 if(!gpu::create(t,w,h,repeat))return false;
 t.trim=trim;gpu::upload(t,rgba,w,h);return true;
}
#include "looks.inc"
static int actorStage(u32 id,int grade){
 return grade&&std::binary_search(std::begin(actorLookIds),std::end(actorLookIds),id)?grade:0;
}
static u32 imageKey(u32 id,int stage){return id^(stage*0x3c6ef365u);}
#include "illustration.inc"
void applyActorLUT(u8* px,int count,int stage,const u8* source){
 // Images in the art bank can be converted in place. A movie can also
 // grade from an unchanged source while a camera moves over a held cel.
 if(!source)source=px;
 // The level-four film still has full colour. A raw room index of
 // three must also fall through to the unmodified copy, never the
 // monochrome environment lookup, including on an already held cel.
 const u8* map=nullptr;
 if(stage==1||stage==2)map=actorCurves+(stage-1)*768;
 else if(stage==Art::victoryLight||stage==Art::secondTableLight){
  // Victory camera exposures from the original front/back layers.
  // The second table has warmer highlights than its wide shot.
  static const auto level=[](){
   std::array<u8,1536> a{};
   auto fill=[&](int c,const int (&x)[10],const int (&y)[10]){
    for(int s=0;s<9;++s)for(int j=x[s];j<=x[s+1];++j){
     int d=x[s+1]-x[s];
     a[256*c+j]=u8(y[s]+((j-x[s])*(y[s+1]-y[s])+d/2)/d);
    }
   };
   fill(0,{0,20,38,62,84,150,196,223,235,255},{0,20,45,60,66,123,180,249,254,255});
   fill(1,{0,20,35,49,65,127,154,176,241,255},{0,20,42,55,61,117,153,178,255,255});
   fill(2,{0,20,35,56,75,139,173,181,244,255},{0,20,44,59,65,122,175,183,255,255});
   fill(3,{0,20,38,61,84,140,157,181,214,255},{0,14,30,58,59,146,148,200,255,255});
   fill(4,{0,20,35,52,65,124,154,176,213,255},{0,10,19,40,41,131,171,199,255,255});
   fill(5,{0,20,38,53,75,136,173,179,215,255},{0,12,22,42,49,135,201,211,255,255});
   return a;
  }();
  map=level.data()+(stage==Art::secondTableLight?768:0);
 }
 else if(stage==5){
  // The overhead view is dimmer. Lower the midtones without tinting
  // the white tips of the hair or the highlights on the blouse.
  static const auto table=[](){
   std::array<u8,768> a{};
   for(int i=0;i<256;i++){
    a[i]=u8(i<159?i*75/100:min(255,119+(i-159)*144/100));
    a[256+i]=u8(i<170?i*79/100:min(255,134+(i-170)*144/100));
    a[512+i]=u8(i<176?i*82/100:min(255,144+(i-176)*145/100));
   }
   return a;
  }();
  map=table.data();
 }else if(stage==4||stage==6){
  // The idle wide shot sees more light reflected from the pink shelves
  // than the toast. Both the film and the mouth use these same curves.
  static const auto tone=[](){
   std::array<u8,1536> a{};
   for(int i=0;i<256;i++){
    const int g=i<=173?i*216/255:min(255,146+(i-173)*144/100);
    const int b=i<=186?i*222/255:min(255,162+(i-186)*145/100);
    auto wide=[](int v){return v+min((v*8+34)/100,(255-v)*4/5);};
    a[i]=u8(i);a[256+i]=u8(g);a[512+i]=u8(b);
    a[768+i]=u8(i+min(min(i/4,11),((255-i)*3+2)/5));
    a[1024+i]=u8(wide(g));a[1280+i]=u8(wide(b));
   }
   return a;
  }();
  map=tone.data()+(stage==6?768:0);
 }
 if(!map){if(px!=source)memcpy(px,source,4*count);return;}
 for(int n=0;n<count;n++,px+=4,source+=4){
  px[0]=map[source[0]];px[1]=map[256+source[1]];px[2]=map[512+source[2]];px[3]=source[3];
 }
}
static constexpr int glassHighlightStage=7;
bool unpackTex(Bank& bank,u32 id,Tex&t,Bytes& packed,Bytes& raw,bool repeat,int stage){
 if(!bank.bytes(id,packed)||packed.size()<=8)return false;
 int w=get16(packed.data()),h=get16(packed.data()+2);
 if(w<=0||h<=0||w>2048||h>2048)return false;
 raw.resize(w*h*4);
 if(!decompress(packed.data()+8,packed.size()-8,raw.data(),raw.size()))return false;
 lightMouth(id,raw.data(),w,h);
 if(stage==glassHighlightStage){
  // Extract the brightest parts of the four original glass loop cels
  // at upload time. This copy carries the reflection, not the liquid.
  for(int n=0;n<w*h*4;n+=4){
   int l=min(raw[n+1],raw[n+2]);
   raw[n+3]=u8(raw[n+3]*clamp(l-194,0,49)/49);
  }
 }else if(stage)applyActorLUT(raw.data(),w*h,stage);
 if(!uploadImage(t,id,raw.data(),w,h,get32(packed.data()+4),repeat))return false;
#ifndef __vita__
 t.sourceID=id;
#endif
 return true;
}
Tex* Art::get(u32 id,bool glassHighlight){
#ifdef PGST_PREFETCH_TEST
 shown.push_back(id);
#endif
 int stage=glassHighlight?glassHighlightStage:actorStage(id,grade);
 u32 key=imageKey(id,stage);
 auto it=images.find(key);
 if(it==images.end()){
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
  u64 start=micros();++foregroundLoads;
#endif
#ifdef PGST_PREFETCH_TEST
  blocking.push_back(id);
#endif
  Sprite& s=images[key];
  if(!unpackTex(bank,id,s.t,packed,pixels,false,stage)){if(missing++<12)log("sprite unavailable %08x",id);return nullptr;}
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
  if(elapsed(start)>.02f)log("Image sync %08x %dx%d %.2f ms",id,s.t.w,s.t.h,elapsed(start)*1000.f);
#endif
#ifndef __vita__
  s.t.kind='A';
#endif
  s.last=frame;bytes+=s.t.w*s.t.h*4;peak=max(peak,bytes);return &s.t;
 }
 it->second.last=frame;
 return it->second.t.handle?&it->second.t:nullptr;
}
static const vector<u32>& playArt(){
 static const vector<u32> keys=[](){
  vector<u32> v;
  for(const char*k:{"board","digit-","T_CloudNoise","flowField","lookSmoke","bottleAura","drinksFog","pcDrunkShade","drunkEdge","dialogueMain","dialogueSub","circleMat","fontShade","statusFill","lookGrain","staticNoise","money","coin","white","meter","meterHead","meterRear","tube","rack","cutin","stand1","Player_WaitCheer0","oneL","oneLFocus","oneR","oneRFocus","helpIcon","ink10","ink21","selL","selR","handL","handR","card1_1","card2_1","card3_1","pickNormal","pickFocus","pickDown","barneg"})v.push_back(tag(k));
  for(int i=1;i<=12;i++)v.push_back(tag(fmt("bottle%d",i)));
  for(int i=0;i<10;i++){v.push_back(tag(fmt("digit%d",i)));v.push_back(tag(fmt("focusDigit%d",i)));v.push_back(tag(fmt("ink%d",i)));}
  for(int i=0;i<4;i++){v.push_back(tag(fmt("Choise_Wait%d",i)));v.push_back(tag(fmt("T_GLASS_A_TYPEA_LOOP_%04d",1+i*3)));}
  for(int i=0;i<5;i++)v.push_back(tag(fmt("Choise_Yes%d",i)));
  for(int i=0;i<6;i++)v.push_back(tag(fmt("Choise_No%d",i)));
  for(int i:{1,4,7,10,12,14,17})v.push_back(tag(fmt("T_FAM_CHEERS_A_TYPEA_%04d",i)));
  for(int i=0;i<7;i++)v.push_back(tag(fmt("Player_Cheer%d",i)));
  for(int i=0;i<12;i++)v.push_back(tag(fmt("Player_Drink%d",i)));
  return v;
 }();
 return keys;
}
void Art::stage(){
#ifdef __vita__
 const auto& keys=playArt();
 if(!worker)return;
 // Prepare both the story and lit battle variants. Keys that are shared
 // can advance in the same frame and cost no additional texture storage.
 while(warmPos<2*keys.size()){
  const bool lit=warmPos>=keys.size();
  u32 id=keys[warmPos%keys.size()];
  if(!prepare(id,lit?4:0))break;
  ++warmPos;
 }
#endif
}
void Art::warm(bool play){
 if(!play){
  if(bank.bytes(tag("burnNoise"),packed)&&packed.size()>8){
   int w=get16(packed.data()),h=get16(packed.data()+2);
   if(w>0&&w<=256&&h>0&&h<=256){
    pixels.resize(w*h*4);
    if(decompress(packed.data()+8,packed.size()-8,pixels.data(),pixels.size())){
     for(int y=0;y<12;y++)for(int x=0;x<16;x++)
      fire[y][x]=pixels[((y*h/12)*w+x*w/16)*4];
    }
   }
  }
  for(const char*k:{"heading","logo","alliance","focus","button","soft","panel","box","pink","green","shade","vignette","wait","shadow"})get(tag(k));
  return;
 }
 int restoreGrade=grade;
 // Exploration draws the full-height standee with no battle lighting.
 // Stage both variants even on a quick start from the title.
 grade=0;get(tag("stand1"));grade=4;
 for(auto k:playArt())get(k);
 grade=restoreGrade;
 warmPos=playArt().size()*2;
}
void Art::trim(){
 frame++;update();
 if(bytes<49u*1024*1024)return;
 // Keep the hands, glasses and common HUD warm across full-screen artwork.
 // Previously the title story evicted them before the very first duel.
 static const vector<u32> frequent=[](){
  vector<u32> v=playArt();
  for(auto id:playArt())if(std::binary_search(std::begin(actorLookIds),std::end(actorLookIds),id))v.push_back(id^(4u*0x3c6ef365u));
  for(auto k:{"panel","box","soft","shade","shadow","wait"})v.push_back(tag(k));
  std::sort(v.begin(),v.end());return v;
 }();
 vector<std::pair<u32,u32>> old;
 for(auto&kv:images){
  const Sprite& v=kv.second;
  if(std::binary_search(frequent.begin(),frequent.end(),kv.first))continue;
  if(frame-v.last>4&&v.t.handle)old.emplace_back(v.last,kv.first);
 }
 if(old.empty())return;
 std::sort(old.begin(),old.end());
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
 u64 start=micros();u32 count=images.size();
#endif
 // Each Vita scene retires before finish() returns. The desktop backend
 // retains its explicit wait before releasing textures.
#ifndef __vita__
 gpu::wait();
#endif
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
 u64 after=micros();
#endif
 // Release a short batch on normal frames, retaining a hard pressure path
 // for fast gallery navigation. Waiting for GXM once per batch is sufficient.
 u32 before=bytes,removed=0;
 for(auto&pair:old){
  auto it=images.find(pair.second);
  Tex&t=it->second.t;
  bytes-=t.w*t.h*4;gpu::destroy(t);images.erase(it);
  ++removed;
  if(bytes<46u*1024*1024||(bytes<52u*1024*1024&&(removed>=2||before-bytes>=1500000)))break;
 }
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
 if(elapsed(start)>.012f)log("Eviction %u textures %.2f ms (wait %.2f)",count-u32(images.size()),elapsed(start)*1000.f,(after-start)*.001f);
#endif
}
void Art::close(){releaseWorker();for(auto& it:images)gpu::destroy(it.second.t);images.clear();bank.close();}
static constexpr float barTone[][4]={{1,1,1,1},{1.15f,.78f,.73f,1},{.96f,.55f,.76f,1},{1.15f,.70f,1.14f,1},{.99f,1.10f,1.24f,1}};
// Read and expand the immutable room while the boot cards and menu are
// visible. At most one texture and 384 KiB of pixel data are submitted per
// game frame. A partial texture is never published in the material table.
#ifdef __vita__
struct SceneStage:IllustrationWorker {
 vector<u32> queue;
 Tex pending;
 size_t next=0;
 int row=0;
 u32 surface=tag("counter_surface"),reveal=tag("counter_reveal");
 bool begin(){
  if(!init(true))return false;
  u32 variant[6];
  for(int n=1;n<4;n++){
   variant[2*n-2]=tag(fmt("counter_surface%d",n));
   variant[2*n-1]=tag(fmt("counter_reveal%d",n));
  }
  for(const auto& item:input.list)
   if(std::find(variant,variant+6,item.id)==variant+6)queue.push_back(item.id);
  if(queue.empty())return false;
  submit(queue[0]);return true;
 }
 ~SceneStage(){gpu::destroy(pending);}
};
#endif
void World::endStage(){
#ifdef __vita__
 delete static_cast<SceneStage*>(stageJob);
#endif
 stageJob=nullptr;
}
void World::cancelGeometry(){
 visibleItems.clear();viewValid=false;
 if(geometryFile){fclose(geometryFile);geometryFile=nullptr;}
 if(geometryData){gpu::releaseArena(geometryData);geometryData=nullptr;}
 geometrySize=geometryRead=0;scannedItems=scannedBytes=0;outlinesReady=false;
}
bool World::readGeometry(u32 limit){
 if(!geometryData){
  geometryFile=fopen((string(content)+"world.bin").c_str(),"rb");
  if(!geometryFile)return false;
  auto* hd=geometryHeader;
  if(fread(hd,1,8,geometryFile)!=8||!hd[0]||hd[0]>3000||hd[1]>(16u<<20)){
   cancelGeometry();return false;
  }
  geometrySize=hd[1]+hd[0]*sizeof(Chunk);geometryRead=0;
  size_t need=geometrySize+4*sizeof(Plane)+sizeof(boardMesh::vertices)+sizeof(boardMesh::elements);
  withOutlines=hd[0]==interactionWorldCount;
  geometryData=gpu::arena(need+(withOutlines?interactionBytes:0));
  if(!geometryData&&withOutlines){withOutlines=false;geometryData=gpu::arena(need);}
  if(!geometryData){cancelGeometry();return false;}
 }
 if(!geometryFile)return true;
 u32 n=min(geometrySize-geometryRead,limit);
 if(fread(static_cast<u8*>(geometryData)+geometryRead,1,n,geometryFile)!=n){
  cancelGeometry();return false;
 }
 geometryRead+=n;
 if(geometryRead==geometrySize){fclose(geometryFile);geometryFile=nullptr;}
 return true;
}
// Keep the room private until it is complete. A quick start can finish
// the same cursor synchronously. In particular, never sort the seat twice.
bool World::bindGeometry(u32 limit){
 if(!geometryData||geometryRead!=geometrySize||scannedBytes>geometrySize)return false;
 const u32 total=geometryHeader[0];
 if(!scannedItems){items.resize(total);ordered.reserve(total);visibleItems.reserve(total);viewValid=false;}
 const u32 end=min(total,scannedItems+limit);
 u8* ptr=static_cast<u8*>(geometryData)+scannedBytes;
 u32 left=geometrySize-scannedBytes;
 const u32 chair=tag("T_Counterchair01_C");
 for(;scannedItems<end;++scannedItems){
  auto& item=items[scannedItems];
  Chunk& c=item.head;
  if(left<sizeof(c))return false;
  memcpy(&c,ptr,sizeof(c));ptr+=sizeof(c);left-=sizeof(c);
  if(!c.nv||c.nv>65535||!c.ni||c.ni%3||c.ni>1000000||!mats.count(c.id))return false;
  u32 n=(c.nv*20+c.ni*2+3)&~3u;
  if(n>left)return false;
  item.t=&mats.at(c.id);
  if(onCounter(c))foreground.push_back(&item);
  item.v=(Vtx*)ptr;item.ind=(u16*)(ptr+c.nv*20);ptr+=n;left-=n;
  // Validate source indices once before publishing the shared GPU arena.
  for(u32 j=0;j<c.ni;++j)if(item.ind[j]>=c.nv)return false;
  // Bounds stay in CPU memory. They are derived from the exact vertices
  // used by this mesh, once at binding, without changing its GPU data.
  if(!c.flags){
   Vec lo{item.v->x,item.v->y,item.v->z},hi=lo;
   for(u32 j=1;j<c.nv;j++){
    const auto& v=item.v[j];
    lo.x=min(lo.x,v.x);lo.y=min(lo.y,v.y);lo.z=min(lo.z,v.z);
    hi.x=max(hi.x,v.x);hi.y=max(hi.y,v.y);hi.z=max(hi.z,v.z);
   }
   item.center=(lo+hi)*.5f;item.half=(hi-lo)*.5f;
  }
  // The brass fittings and the door use the same source texture.
  // Both knobs, escutcheons and necks are separate mesh islands (484
  // triangles). Partition indices, leaving their UVs and depth intact.
  if(c.id==tag("T_Door01_C")){
   for(u32 j=0;j+2<c.ni;j+=3){
    u16* q=item.ind+j;bool metal=true;
    for(int k=0;k<3;++k){
     if(q[k]>=c.nv)return false;
     const auto& v=item.v[q[k]];
     if(v.x<=-246||v.x>=-221||v.y<=-354||v.y>=-336||v.z<=89||v.z>=111)metal=false;
    }
    if(!metal)continue;
    for(int k=0;k<3;++k)std::swap(q[k],item.ind[item.metal+k]);
    item.metal+=3;
   }
  }
  // Group only the upward cushion triangles. Preserve the same index
  // count for the base pass, including the dark stem and circular foot.
  if(c.id==chair&&fabsf(c.pos.x)<26&&fabsf(c.pos.y+80)<24){
   for(u32 j=0;j+2<c.ni;j+=3){
    u16* q=item.ind+j;
    if(q[0]>=c.nv||q[1]>=c.nv||q[2]>=c.nv)return false;
    if(min(item.v[q[0]].z,min(item.v[q[1]].z,item.v[q[2]].z))<78.25f)continue;
    for(int k=0;k<3;k++)std::swap(q[k],item.ind[item.seat+k]);
    item.seat+=3;
   }
   for(u32 j=item.seat;j+2<c.ni;j+=3){
    u16* q=item.ind+j;
    float a=item.v[q[0]].z,b=item.v[q[1]].z,z=item.v[q[2]].z;
    if(min(a,min(b,z))<69.3f||max(a,max(b,z))>71.f)continue;
    for(int k=0;k<3;k++)std::swap(q[k],item.ind[item.seat+item.rim+k]);
    item.rim+=3;
   }
  }
 }
 scannedBytes=geometrySize-left;
 if(scannedItems==total){
  if(left)return false;
  if(withOutlines&&!outlinesReady)outlineData(ptr+4*sizeof(Plane));
  outlinesReady=true;
 }
 return true;
}
void World::stage(){
#ifdef __vita__
 if(data)return;
 if(staged){
  if(geometryFallback)return;
  if(!geometryData||geometryFile)geometryFallback=!readGeometry(384u*1024u);
  else if(materialsReady&&!outlinesReady){
   // Finish a bounded part of the 878 material ranges in each menu tick.
   if(!bindGeometry(96)){
    // Invalid metadata: do not expose a partially connected room.
    geometryFallback=true;materialsReady=false;
    cancelGeometry();items.clear();foreground.clear();
   }
  }
  return;
 }
 if(!stageJob){
  auto* job=new SceneStage;
  if(!job->begin()){delete job;staged=true;return;}
  stageJob=job;
 }
 auto* job=static_cast<SceneStage*>(stageJob);
 if(!job->complete.load(std::memory_order_acquire))return;
 u32 id=job->requested;
 bool repeat=id!=job->surface&&id!=job->reveal;
 int w=job->w,h=job->h;
 if(!job->ok||(!job->row&&!gpu::create(job->pending,w,h,repeat))){
  log("Stage fallback at %08x",id);endStage();staged=true;return;
 }
 int rows=min(h-job->row,393216/(w*4));
 gpu::uploadStrip(job->pending,job->pixels.data(),job->row,rows);
 job->row+=rows;
 if(job->row<h)return;
 mats[id]=job->pending;job->pending={};
 mb+=w*h*4.f/1048576;
 job->row=0;job->requested=0;
 if(++job->next==job->queue.size()){endStage();staged=materialsReady=true;return;}
 job->submit(job->queue[job->next]);
#endif
}
void World::outlineData(u8* ptr){
 if(!ptr||items.size()!=interactionWorldCount||!mats.count(tag("flat")))return;
 // Concatenate just the triangles that share an interactive owner. A
 // silhouette then needs one draw per direction even for the suit of armour
 // with its twenty-one different material/lighting groups.
 size_t space=interactionBytes;
 for(int k=0;k<23;k++){
  u32 nv=0,ni=0;
  for(const auto& l:interactionMeshes)if(l.point==k){
   const auto& c=items[l.index].head;nv+=c.nv;ni+=c.ni;
  }
  size_t need=(sizeof(Vtx)*nv+sizeof(u16)*ni+3)&~size_t(3);
  if(!nv||!ni||need>space||nv>65535)continue;
  auto& shape=shapes[k];shape.head={tag("flat"),white,nv,ni,1,{},0};
  shape.v=reinterpret_cast<Vtx*>(ptr);
  shape.ind=reinterpret_cast<u16*>(shape.v+nv);
  shape.t=&mats.at(tag("flat"));ptr+=need;space-=need;
  u32 base=0,out=0;
  for(const auto& l:interactionMeshes)if(l.point==k){
   auto& source=items[l.index];source.owner=k;
   memcpy(shape.v+base,source.v,sizeof(Vtx)*source.head.nv);
   for(u32 j=0;j<source.head.ni;j++)shape.ind[out++]=u16(base+source.ind[j]);
   base+=source.head.nv;
  }
  if(nv>rimVertices.size())rimVertices.resize(nv);
 }
 // Interpolate signed N.V across each face. Sampling this tiny ramp per
 // fragment keeps a bright centre and a dimmer coloured shoulder on GXM.
 if(gpu::create(rim,128,4)){
  u32 rows[4][128];
  for(int x=0;x<128;x++){
   float edge=fabsf((x-63.5f)/63.5f);
   float core=1-ease(edge/.11f);
   int a=int(248*(1-ease(edge/.37f))*(.58f+.42f*core));
   rows[0][x]=rgb(255,32+187*core,247+8*core,a);
   rows[1][x]=rgb(60+156*core,112+128*core,255,a);
   rows[2][x]=rows[3][x]=rgb(255,255,255,a);
  }
  gpu::upload(rim,reinterpret_cast<u8*>(rows),128,4);
 }
}
void World::drawRim(const Camera& cam,int spot,int tone,float amount){
 const auto& s=shapes[spot];Chunk h=s.head;
 if(!rim.handle||!h.nv||h.nv!=u32(rimFirst[spot+1]-rimFirst[spot])||h.nv>rimVertices.size())return;
 const auto* normal=rimNormal+rimFirst[spot];
 for(u32 j=0;j<h.nv;j++){
  const auto& v=s.v[j];const auto* n=normal[j];
  Vec d=cam.pos-Vec{v.x,v.y,v.z};
  float dot=d.x*n[0]+d.y*n[1]+d.z*n[2];
  float u=.5f+dot*(.5f/127)/max(1.f,d.norm());
  rimVertices[j]={v.x,v.y,v.z,u,(tone+.5f)*.25f};
 }
 // Zero ID requests a frame-local copy on the Vita. Retain the exact
 // positions and depth test from the solid geometry underneath.
 h.id=0;h.color=alpha(white,amount);h.flags=1;
 gpu::geometry(rim,h,rimVertices.data(),s.ind);calls++;tris+=h.ni/3;
}
bool World::load(){
 if(data)return true;
 u64 tick=micros();endStage();
 if(!mats.empty())log("Scene preloaded %u textures before play",unsigned(mats.size()));
 Bank bank;if(!bank.open("materials"))return false;
 Bytes packed,raw;
 u32 variants[16];
 for(int i=0;i<4;i++){
  string suffix=i?fmt("%d",i):"";
  variants[2*i]=tag("counter_surface"+suffix);variants[2*i+1]=tag("counter_reveal"+suffix);
  variants[8+2*i]=tag("shelfSoft"+suffix);variants[9+2*i]=tag("shelfSoftPatch"+suffix);
 }
 for(auto& d:bank.list){
  if(std::find(variants,variants+16,d.id)!=variants+16||mats.count(d.id))continue;
  Tex& t=mats[d.id];if(!unpackTex(bank,d.id,t,packed,raw,true)){log("Material error %08x",d.id);bank.close();close();return false;}
  mb+=t.w*t.h*4.f/1048576;
 }
 auto projection=[&](const char* name,int w,int h)->Tex*{
  u32 id=tag(name);
  if(!bank.find(id))return nullptr;
  Tex& t=mats[id];
  if(t.handle)return (t.w==w&&t.h==h)?&t:nullptr;
  if(!unpackTex(bank,id,t,packed,raw,false)||t.w!=w||t.h!=h){gpu::destroy(t);return nullptr;}
  mb+=t.w*t.h*4.f/1048576;
  return &t;
 };
 // The static surfaces are optional. Real-time geometry is always available.
 counter=projection("counter_surface",1600,1200);
 if(counter)reveal=projection("counter_reveal",224,224);
 for(int i=0;i<4;i++){
  string suffix=i?fmt("%d",i):"";
  shelf[i]=projection(("shelf"+suffix).c_str(),800,600);
  shelfPatch[i]=projection(("shelfPatch"+suffix).c_str(),112,112);
  softShelf[i]=projection(("shelfSoft"+suffix).c_str(),400,300);
  softPatch[i]=projection(("shelfSoftPatch"+suffix).c_str(),56,56);
 }
 bank.close();
 // Consume the staged arena directly. Entering early or loading in a
 // test completes any unread suffix with the exact same parser.
 auto failed=[this](){close();return false;};
 if(scannedItems)log("Prepared %u/%u geometry ranges before entering",scannedItems,geometryHeader[0]);
 if(!readGeometry(0xffffffffu)||geometryRead!=geometrySize)return failed();
 if(!bindGeometry(3000)||scannedItems!=geometryHeader[0])return failed();
 auto* hd=geometryHeader;
 data=geometryData;geometryData=nullptr;
 planes=reinterpret_cast<Plane*>(static_cast<u8*>(data)+geometrySize);
 // One immutable copy of the PC board in the same GPU-mapped arena.
 // Keep it after all optional interactive outlines and never free it
 // separately from the world.
 static_assert(interactionBytes%4==0,"aligned board mesh");
 auto* prop=reinterpret_cast<u8*>(planes+4)+(withOutlines?interactionBytes:0);
 boardVertices=reinterpret_cast<Vtx*>(prop);
 boardIndices=reinterpret_cast<u16*>(prop+sizeof(boardMesh::vertices));
 memcpy(boardVertices,boardMesh::vertices,sizeof(boardMesh::vertices));
 memcpy(boardIndices,boardMesh::elements,sizeof(boardMesh::elements));
 Camera fixed;fixed.set({0,-20,170},-90,-12.2f,86);
 auto surface=[&](Plane&plane,float x,float y,float w,float h,float z){
  auto corner=[&](float u,float v){
   float px=((x+u*w)/800-1)*1.092f,py=(1-(y+v*h)/600)*.819f;
   Vec p=fixed.pos+(fixed.dir+fixed.right*px+fixed.up*py)*z;
   return Vtx{p.x,p.y,p.z,u,v};
  };
  plane={{corner(0,0),corner(1,0),corner(1,1),corner(0,1)},{0,1,2,0,2,3}};
 };
 surface(planes[0],0,0,1600,1200,512);
 surface(planes[1],1240,248,224,224,500);
 // Render the far cabinet from the actual match eye. Its painting
 // uses the identical 112-square crop from the unveiled exposure.
 fixed.set({0,40,170},-90,-12.2f,86);
 surface(planes[2],0,0,1600,1200,440);
 surface(planes[3],1176,256,224,224,439.9f);
#ifdef __vita__
 if(counter){
  auto* job=new IllustrationWorker;
  if(job->init(true))lookWorker=job;else delete job;
 }
#endif
 log("Scene %.1f MiB materials, %u batches, counter %d, %d ms",mb,hd[0],counter&&reveal?1:0,int(elapsed(tick)*1000));return true;
}
// Prepare the authored counter views during ordinary gameplay. Keep using
// the base projection until both images are resident, even if a save resumes
// at a late stage. The worker never calls GXM or accesses the live map.
void World::pumpLooks(int prefer){
#ifdef __vita__
 auto* job=static_cast<IllustrationWorker*>(lookWorker);if(!job)return;
 if(job->requested){
  if(!job->complete.load(std::memory_order_acquire))return;
  bool detail=counterLook[preload]!=nullptr;
  Tex& t=mats[job->requested.load()];
  int width=detail?224:1600,height=detail?224:1200;
  bool valid=job->ok&&job->w==width&&job->h==height;
  if(!valid||(!uploaded&&!gpu::create(t,width,height))){
   triedLook[preload]=true;
   log("Counter prefetch failed stage=%d detail=%d",preload,int(detail));
  }else{
   int rows=min(height-uploaded,262144/(4*width));
   gpu::uploadStrip(t,job->pixels.data(),uploaded,rows);uploaded+=rows;
   if(uploaded<height)return;
   mb+=width*height*4.f/1048576;
   (detail?revealLook:counterLook)[preload]=&t;
   if(detail)triedLook[preload]=true;
  }
  job->requested=0;uploaded=0;
 }
 if(!preload||triedLook[preload]){
  preload=0;
  if(prefer>0&&prefer<4&&!triedLook[prefer])preload=prefer;
  for(int n=1;n<=3&&!preload;n++)if(!triedLook[n])preload=n;
  if(!preload){delete job;lookWorker=nullptr;return;}
 }
 job->submit(tag(fmt(counterLook[preload]?"counter_reveal%d":"counter_surface%d",preload)));
#else
 (void)prefer;
#endif
}
void World::warmLook(int look){
 // Sequential fallback for the host and devices where the worker was denied.
 if(look<1||look>3||!data||lookWorker||triedLook[look])return;
 triedLook[look]=true;
 Bank bank;if(!bank.open("materials"))return;
 Bytes packed,raw;
 for(int i=0;i<2;++i){
  u32 id=tag(fmt(i?"counter_reveal%d":"counter_surface%d",look));
  if(!bank.find(id))return;
  Tex& t=mats[id];
  if(!unpackTex(bank,id,t,packed,raw,false)||t.w!=(i?224:1600)||t.h!=(i?224:1200)){
   gpu::destroy(t);return;
  }
  mb+=t.w*t.h*4.f/1048576;
  (i?revealLook:counterLook)[look]=&t;
 }
}
void World::close(){
 endStage();cancelGeometry();staged=geometryFallback=materialsReady=false;
#ifdef __vita__
 delete static_cast<IllustrationWorker*>(lookWorker);lookWorker=nullptr;
#endif
 preload=uploaded=0;
 gpu::destroy(rim);rimVertices.clear();
 for(auto&kv:mats)gpu::destroy(kv.second);
 mats.clear();foreground.clear();items.clear();ordered.clear();outlined.clear();for(auto& shape:shapes)shape=Item{};gpu::releaseArena(data);data=nullptr;mb=0;
 counter=reveal=nullptr;planes=nullptr;boardVertices=nullptr;boardIndices=nullptr;
 for(int i=0;i<4;i++){triedLook[i]=false;counterLook[i]=revealLook[i]=shelf[i]=shelfPatch[i]=softShelf[i]=softPatch[i]=nullptr;}
}
void World::drawCounter(const Camera&cam,int paintings,int look){
 if(!counter||(paintings>=3&&!reveal)||cam.pos.x||cam.pos.y!=-20||cam.pos.z!=170||
    fabsf(cam.yaw+90)>.6f||fabsf(cam.pitch+12.2f)>13.3f||cam.fov>81.5f){
  draw(cam,paintings,look);return;
 }
 warmLook(look);
 bool authored=look>=1&&look<=3&&counterLook[look]&&revealLook[look];
 Tex* surface=authored?counterLook[look]:counter;
 Tex* overlay=authored?revealLook[look]:reveal;
 gpu::begin3D(cam);
 Chunk quad{0,white,4,6,0,{},0};
 const float* tint=barTone[authored?0:clamp(look,0,4)];
 calls=paintings>=3?2:1;tris=calls*2;
 for(int k=0;k<calls;k++){
  auto&plane=planes[k];gpu::geometry(k?*overlay:*surface,quad,plane.v,plane.ind,tint);
 }
 gpu::end3D();
}
// Reuse the visible list only for an identical camera. Interactive owners,
// lights, transparent sorting and event paintings remain live every frame.
const vector<World::Item*>& World::visibleSet(const Camera& cam,bool table){
 if(viewValid&&viewTable==table&&!memcmp(viewMatrix,cam.m,sizeof(viewMatrix)))return visibleItems;
 memcpy(viewMatrix,cam.m,sizeof(viewMatrix));viewValid=true;viewTable=table;
 visibleItems.clear();
 float tx=W*.5f/cam.focal,ty=H*.5f/cam.focal;
 float fx=sqrtf(1+tx*tx),fy=sqrtf(1+ty*ty);
 // Four inward planes w +/- x and w +/- y from the unmodified projection.
 // No near-plane assumption: a mesh crossing the eye is safe to keep.
 struct Side {Vec normal,extent;float offset;};
 Side sides[4];
 for(int i=0;i<4;i++){
  const float* m=cam.m;int j=i/2;float sign=i%2?1.f:-1.f;
  Vec n{m[3]+sign*m[j],m[7]+sign*m[4+j],m[11]+sign*m[8+j]};
  sides[i]={n,{fabsf(n.x),fabsf(n.y),fabsf(n.z)},m[15]+sign*m[12+j]};
 }
 auto scan=[&](Item& item){
  const Chunk& c=item.head;
  if(!table&&(cam.pos.x> -425||cam.pos.x< -1360)&&
     (cam.pos.z< -200?c.pos.z-c.r> -100:c.pos.z+c.r< -200))return;
  Vec off=c.pos-cam.pos;float z=off.dot(cam.dir);
  if(z+c.r<3||fabsf(off.dot(cam.right))>z*tx+fx*c.r||fabsf(off.dot(cam.up))>z*ty+fy*c.r)return;
  if(!table&&c.r<3&&z>380)return;
  // Keep the conservative sphere decision for selectable props and
  // translucent layers, including any geometry used by an offset outline.
  if(!item.owner&&!c.flags){
   float margin=.25f+.02f*(z+c.r);
   for(const auto& plane:sides)
    if(plane.normal.dot(item.center)+plane.offset+plane.extent.dot(item.half)<-margin)return;
  }
  item.depth=z;
  visibleItems.push_back(&item);
 };
 if(table){for(auto* p:foreground)scan(*p);}
 else{for(auto& i:items)scan(i);}
 return visibleItems;
}
// The glass, hand and score cameras move differently. Keep the distant
// rack projected, but let the real bar, mat, books, dice and wicks move
// in three dimensions. Transparent items follow the opaque draws.
void World::drawTable(const Camera& cam,int paintings,int look,Shot shot){
 int mode=look>=1&&look<=3?look:0;
 if(!data||!shelf[mode]||(paintings>=3&&!shelfPatch[mode])){
  draw(cam,paintings,look);return;
 }
 gpu::begin3D(cam);
 Chunk quad{0,white,4,6,0,{},0};
 calls=paintings>=3?2:1;tris=calls*2;
 // Only the distant cabinet changes focus. The mat and candles remain
 // separate geometry. Two low-resolution planes cost no extra draw calls.
 // In the score shot the backlit shelf bars stay distinct. The nearer
 // glass camera alone uses the soft cabinet render.
 bool shallow=shot==Shot::Glass;
 shallow=shallow&&softShelf[mode]&&(paintings<3||softPatch[mode]);
 constexpr float exposure[][3]={{.955f,.890f,.940f},{.805f,.685f,.785f},
                                {.742f,.570f,.695f},{.914f,.824f,.888f},{.975f,.930f,.995f}};
 const float* t=barTone[look==4?4:0];const float* gain=exposure[int(shot)];
 float farLight[]={gain[0]*t[0],gain[1]*t[1],gain[2]*t[2],1};
 for(int k=0;k<calls;k++){
  auto&plane=planes[k+2];
  auto* img=shallow?(k?softPatch[mode]:softShelf[mode]):(k?shelfPatch[mode]:shelf[mode]);
  gpu::geometry(*img,quad,plane.v,plane.ind,farLight);
 }
 const float* tint=barTone[clamp(look,0,4)];
 const u32 mat=tag("T_MAT_BASE"),wood=tag("T_Table01_C");
 for(auto item:visibleSet(cam,true)){
  Chunk c=item->head;
  const u32 b=c.color;
  float k=c.id==mat?1.f:c.id==wood?.54f:.74f;
  float r=k,g=k,a=k;
  // Side spill from the red and blue lamps in the match camera.
  if(c.id==tag("Book_wleidix_Mid_2K_BaseColor")){r=.53f;g=.35f;a=.49f;}
  if(c.id==tag("Book_wldobay_Mid_2K_BaseColor")){r=.55f;g=.54f;a=.74f;}
  c.color=rgb(min(255,int((b&255)*r*tint[0])),min(255,int(((b>>8)&255)*g*tint[1])),min(255,int(((b>>16)&255)*a*tint[2])));
  gpu::geometry(*item->t,c,item->v,item->ind);
  calls++;tris+=c.ni/3;
 }
 gpu::end3D();
}
// Re-sample the authored checker at the same world UVs inside the cone.
// A single translucent layer per pixel keeps the dark tiles and stool base
// visible. Vita2D has no second texture unit in its tint shader.
static void litFloor(World& world,const Camera& cam,bool opening,int look){
 auto tex=world.mats.find(tag("T_Floor01_C"));if(tex==world.mats.end())return;
 using namespace entry;
 constexpr int sides=24;
 struct Circle{
  float x[sides],y[sides];u16 indices[sides*6];
  Circle(){
   for(int i=0;i<sides;i++){
    x[i]=cosf(i*2*Pi/sides);y[i]=sinf(i*2*Pi/sides);
    int a=i*2,b=((i+1)%sides)*2;
    u16* t=indices+6*i;t[0]=a;t[1]=b;t[2]=a+1;t[3]=b;t[4]=b+1;t[5]=a+1;
   }
  }
 };
 static const Circle ring;
 auto pool=[&](Vec spot,Vec tint,float exposure,float inner,float strength,int bands){
  Vec pos{spot.x,spot.y,.32f},off=pos-cam.pos;
  float radius=spot.z,z=off.dot(cam.dir);
  if(z+radius<3||fabsf(off.dot(cam.right))>z*(W*.5f/cam.focal)+1.5f*radius||
     fabsf(off.dot(cam.up))>z*(H*.5f/cam.focal)+1.2f*radius)return;
  auto &grade=barTone[clamp(look,0,4)];
  float light[4]={tint.x*exposure*grade[0],tint.y*exposure*grade[1],tint.z*exposure*grade[2],0};
  Vtx v[2*sides];
  auto point=[&](int i,float r){
   float x=spot.x+ring.x[i]*r,y=spot.y+ring.y[i]*r;
   return Vtx{x,y,pos.z,tileU.dot({x,y,1}),tileV.dot({x,y,1})};
  };
  for(int i=0;i<sides;++i)v[i*2+1]=point(i,0);
  for(int k=0;k<bands;++k){
   float r=radius*(inner+(1-inner)*(k+1)/bands);
   light[3]=strength*(1-ease((k+.22f)/bands));
   for(int i=0;i<sides;++i){
    v[i*2]=v[i*2+1];v[i*2+1]=point(i,r);
   }
   gpu::geometry(tex->second,{0,white,2*sides,6*sides,1,pos,radius},v,ring.indices,light);
   world.calls++;world.tris+=2*sides;
  }
 };
 if(opening){
  Vec beam=eventPool;beam.z*=1.17f;
  pool(beam,eventTint,1.97f,.47f,1,16);
 }else{
  pool(frontPool,frontTint,1.07f,.02f,.43f,9);
  pool(seatPool,seatTint,1.24f,.27f,.58f,10);
  Vec back=rearPool;back.z*=1.41f;
  pool(back,rearTint,2.66f,.50f,1,24);
 }
 // The character's downward-facing light travels over the checker. Do
 // not project it through the doorway or beyond the finite tile surface.
 if(cam.pos.x> -400&&cam.pos.x<625&&cam.pos.y> -340&&cam.pos.y<92){
  float r=min(feetRadius,min(138-cam.pos.y,cam.pos.y+407));
  if(r>10)pool({cam.pos.x,cam.pos.y,r},frontTint,opening?.66f:1.55f,.01f,opening?.34f:.57f,10);
 }
}
void World::draw(const Camera& cam,int paintings,int look,bool opening,u32 hints,u32 cold,int active,float pulse){
 outlined.clear();u32 visible=0;
 if(!data)return;
 gpu::begin3D(cam);calls=tris=0;ordered.clear();
 auto draw=[&](Item& item){
  Chunk c=item.head;
  if(look){
   const u32 b=c.color;const auto&g=barTone;
   int t=clamp(look,0,4);c.color=rgb(min(255,int((b&255)*g[t][0])),min(255,int(((b>>8)&255)*g[t][1])),min(255,int(((b>>16)&255)*g[t][2])));
  }
   if(active!=-2){
    // Search cameras and the event camera share the static bar but not its
    // exposure. Preserve the checker pattern under the stool spotlight.
    static const u32 chair=tag("T_Counterchair01_C"),floor=tag("T_Floor01_C"),
       shelf=tag("backlight"),brick=tag("T_BrickWall01_C"),door=tag("T_Door03_C"),
       wood=tag("T_Table01_C"),horn=tag("T_Gramophone01_C"),bone=tag("Bone_14_Base_color"),
       chest=tag("Bone_1_Base_color"),mat=tag("T_MAT_BASE"),swatch=tag("flat");
    const auto& q=c.pos;bool stool=c.id==chair&&fabsf(q.x)<26&&q.y> -107&&q.y< -56;
    bool pages=q.x>220&&q.x<345&&q.z>130&&q.z<223&&q.y> -192&&q.y< -89;
    bool detail=pages&&item.owner!=5&&c.id!=wood;
    bool boneLight=c.id==bone||c.id==chest;
    bool middle=c.id==shelf||c.flags==1;
    float exposure=1;
    if(opening){
     exposure=stool?.115f:c.id==shelf?.58f:middle?.57f:detail?.36f:c.id==floor?.19f:
       c.id==brick?.32f:c.id==horn?.11f:q.z>310?.035f:.12f;
     if(c.id==swatch)exposure=.32f;
    }else if(cam.pos.z>=0){
     exposure=c.id==shelf?1.55f:middle?1.08f:c.id==brick?.84f:
       c.id==floor?.55f:c.id==wood?.61f:c.id==mat?.95f:
       c.id==horn?.46f:boneLight?4.3f:detail?1.78f:c.id==door?.55f:
       item.owner==9?.66f:q.z>325?.53f:.89f;
    }else if(cam.pos.z< -370)exposure=.79f;
    u32 base=c.color;
    float light[4]={exposure*float(base&255)/255,exposure*float((base>>8)&255)/255,
      exposure*float((base>>16)&255)/255,float(base>>24)/255};
    if(cam.pos.z>=0&&!middle){
     light[0]*=1.04f;light[1]*=.91f;light[2]*=1.035f;
     if(opening&&c.id==brick&&q.x>250)light[2]*=1.3f;
     if(!opening&&cam.pos.y< -136&&q.y< -113&&q.y> -208&&fabsf(q.x)<370&&!boneLight){
      float a=ease((-136-cam.pos.y)/97.f);
      float gain=q.z<142?.93f:-.10f;
      light[0]*=1+gain*a;light[1]*=1+gain*a*.97f;light[2]*=1+gain*a*1.065f;
     }
     if(!opening&&item.owner==9){light[0]*=.89f;light[1]*=1.05f;light[2]*=1.37f;}
     static const u32 backDoor=tag("T_Door01_C");
     if(!opening&&c.id==backDoor){light[0]*=.92f;light[1]*=1.24f;light[2]*=1.44f;}
    }
    const u16* indices=item.ind;
    if(!opening&&look==2&&cam.pos.z>=0){
     // The L3 search shot has a white centre behind the bottles. The
     // stained glass and the side racks remain much more saturated.
     static const u32 stand=tag("T_ItemPlate"),wall=tag("T_WoodWall01_C"),
       lattice=tag("T_ShelfFence01_C"),frame=tag("T_Picture03_C"),rack=tag("T_Shelf01_C");
     if(c.id==shelf){
      light[0]*=1.36f;light[1]*=fabsf(q.x)<80?2.45f:1.8f;light[2]*=1.43f;
     }else if(c.id==stand){
      light[0]*=1.65f;light[1]*=2.46f;light[2]*=3.0f;
     }else if(middle){
      light[0]*=.95f;light[1]*=.59f;light[2]*=.86f;
     }else if(c.id==lattice){
      light[0]*=2.2f;light[1]*=.58f;light[2]*=1.65f;
     }else if(c.id==rack){
      light[0]*=.76f;light[1]*=.44f;light[2]*=.67f;
     }else if(c.id==wall||c.id==frame||c.id==brick){
      light[0]*=.46f;light[1]*=.33f;light[2]*=.52f;
     }else if(item.metal){
      Chunk knob=c;knob.ni=item.metal;
      const float brass[]={.98f,.80f,.76f,1.f};
      gpu::geometry(*item.t,knob,item.v,item.ind,brass);calls++;
      indices+=item.metal;c.ni-=item.metal;
      light[0]*=.60f;light[1]*=.42f;light[2]*=.65f;
     }else if(!boneLight){light[0]*=.81f;light[1]*=.71f;light[2]*=.74f;}
    }
    if(opening&&middle){light[0]*=1.15f;light[1]*=.83f;light[2]*=1.01f;}
    if(c.ni)gpu::geometry(*item.t,c,item.v,indices,light);
    c.ni=item.head.ni;
    if(opening&&item.seat){
     Chunk cushion=c;cushion.ni=item.seat;cushion.flags=1;
     float warmth[4]={1.94f,1.53f,1.48f,1.f};
     gpu::geometry(*item.t,cushion,item.v,item.ind,warmth);
     auto matte=mats.find(swatch);
     if(matte!=mats.end()){
      cushion.color=rgb(255,199,177,200);
      gpu::geometry(matte->second,cushion,item.v,item.ind);
      calls++;tris+=cushion.ni/3;
     }
     calls++;tris+=cushion.ni/3;
    }
    if(opening&&item.rim){
     Chunk edge=c;edge.ni=item.rim;edge.flags=1;
     float copper[4]={1.23f,.58f,.33f,1};
     gpu::geometry(*item.t,edge,item.v,item.ind+item.seat,copper);
     calls++;tris+=edge.ni/3;
    }
   }else gpu::geometry(*item.t,c,item.v,item.ind);
   calls++;tris+=c.ni/3;
 };
 for(auto* candidate:visibleSet(cam,false)){
  Item& item=*candidate;
  Chunk& c=item.head;
  if(c.flags==5&&!opening)continue;
  if(c.flags>=2&&c.flags<=4&&int(c.flags-2)>=paintings){
   // The dormant event picture covers the generic artwork inside the
   // gilded frame. Unlocking it keeps the same exported plane and UVs.
   if(active!=-2){
    auto fill=mats.find(tag("flat"));
    if(fill!=mats.end()){
     Chunk dark=c;dark.color=rgb(5,2,9);
     gpu::geometry(fill->second,dark,item.v,item.ind);
     calls++;tris+=dark.ni/3;
    }
   }
   continue;
  }
  if(c.flags==1){ordered.push_back(&item);}
  else if(item.owner&&(hints&(1u<<item.owner))){
   outlined.push_back(&item);visible|=1u<<item.owner;
  }else draw(item);
 }
 if(!outlined.empty()){
  for(auto* item:outlined){
   draw(*item);
   if(item->owner==active){
    auto c=item->head;c.flags=1;
    c.color=alpha(active==5?white:(cold&(1u<<active))?rgb(113,169,255):rgb(245,27,249),.123f+pulse*.052f);
    gpu::geometry(*shapes[active].t,c,item->v,item->ind);calls++;tris+=c.ni/3;
   }
  }
  // Let the solid prop occlude its own outline. A small positive offset
  // in clip Z leaves thin rims at depth breaks (visor, joints and fingers)
  // without painting across a flat surface. The outline never writes Z.
  static constexpr float shifts[][2]={{-1,0},{1,0},{0,-1},{0,1},{-.71f,-.71f},{.71f,.71f},{-.71f,.71f},{.71f,-.71f}};
  for(int j=0;j<8;j++){
   Camera shifted=cam;float radius=j<4?1.9f:4.7f;
   shifted.m[14]+=(j<4?.031f:.064f)*(575.f/cam.focal);
   for(int a=0;a<16;a+=4){
    shifted.m[a]+=cam.m[a+3]*shifts[j][0]*radius*(2.f/W);
    shifted.m[a+1]+=cam.m[a+3]*shifts[j][1]*radius*(2.f/H);
   }
   gpu::begin3D(shifted);
   for(int k=2;k<23;k++)if(visible&(1u<<k)){
    bool focus=k==active;
    if(j>=4&&!focus)continue;
    auto& shape=shapes[k];auto c=shape.head;
    u32 ink=k==5?white:(cold&(1u<<k))?(j<4?rgb(172,203,255):rgb(70,99,255)):
                                      (j<4?rgb(255,171,255):rgb(255,13,229));
    float strength=focus?.95f:.57f+.26f*pulse;
    c.color=alpha(ink,j<4?strength:.239f);
    gpu::geometry(*shape.t,c,shape.v,shape.ind);calls++;tris+=c.ni/3;
   }
  }
  gpu::begin3D(cam);
  for(int k=2;k<23;k++)if(visible&(1u<<k)){
   const bool focus=active==k;
   drawRim(cam,k,k==5?2:(cold&(1u<<k))?1:0,focus?.98f:.54f+.19f*pulse);
  }
 }
 if(active!=-2&&cam.pos.z>0&&cam.pos.x> -590)litFloor(*this,cam,opening,look);
 std::sort(ordered.begin(),ordered.end(),[](Item*a,Item*b){return a->depth>b->depth;});
 for(auto* item:ordered)draw(*item);
 gpu::end3D();
}
u32 utf(const char*&p){
 u32 c=(u8)*p++;if(c<128)return c;
 int n=c>=240?3:(c>=224?2:1);c&=(1u<<(6-n))-1;
 while(n--&&*p){if((*p&0xc0)!=0x80)return '?';c=c*64+(u8(*p++)&63);}
 return c;
}
bool Font::load(Bank& bank,const char* key){
 Bytes data;if(!bank.bytes(tag(key),data)||data.size()<=16)return false;
 const u8* b=data.data();u32 count=get32(b);height=float(get32(b+4));int w=get32(b+8),h=get32(b+12);
 if(!count||count>12000||!height||w<=0||h<=0||w>2048||h>2048||16+count*18>=data.size())return false;
 b+=16;glyph.reserve(count);
 for(u32 i=0;i<count;++i,b+=18){
  Glyph g;memcpy(&g,b+4,14);glyph.emplace(get32(b),g);
 }
 Bytes a(w*h),rgba(w*h*4,255);
 if(!decompress(b,data.size()-(b-data.data()),a.data(),a.size())||!gpu::create(atlas,w,h))return false;
 for(int i=0;i<w*h;++i)rgba[4*i+3]=a[i];
 gpu::upload(atlas,rgba.data(),w,h);return glyph.count('?')!=0;
}
float Font::width(const string&s,float sz)const{
 float result=0;
 for(auto p=s.c_str();*p;){
  auto it=glyph.find(utf(p));result+=it!=glyph.end()?it->second.advance:height;
 }
 return result*sz/height;
}
void Font::draw(const string&s,float x,float y,float sz,u32 c,int align,float maxw,float sx,float shear,float angle,float spacing){
 float anchor=x,scale=sz/height;
 float sa=angle?sinf(angle):0.f,ca=angle?cosf(angle):1.f;
 if(align||maxw>0){
  float w=width(s,sz);
  if(spacing){
   int count=0;
   for(auto p=s.c_str();*p;){utf(p);++count;}
   w+=max(0,count-1)*spacing;
  }
  if(maxw>0&&w>maxw){scale*=maxw/w;spacing*=maxw/w;w=maxw;}
  if(align)x-=sx*(align==1?.5f*w:w);
 }
 float u=1.f/atlas.w,v=1.f/atlas.h;
 Vtx buffer[96*6];int n=0;
 for(auto p=s.c_str();*p;){
  u32 ch=utf(p);if(ch=='\n'||ch=='\r')continue;
  auto it=glyph.find(ch);
  if(it==glyph.end()){
   if(missing++<12)log("Missing glyph U+%04x, atlas %d",ch,int(height));
   it=glyph.find('?');
  }
  const auto&g=it->second;
  if(g.w&&g.h){
   if(n==96*6){gpu::glyphs(atlas,buffer,n,c);n=0;}
   float l=x+g.ox*scale*sx,r=l+g.w*scale*sx,t=y+g.oy*scale,b=t+g.h*scale;
   float u0=g.x*u,v0=g.y*v,u1=(g.x+g.w)*u,v1=(g.y+g.h)*v;
   float topShift=shear*(y+.58f*sz-t),bottomShift=shear*(y+.58f*sz-b);
   Vtx a{l+topShift,t,.5f,u0,v0},q{r+topShift,t,.5f,u1,v0},d{r+bottomShift,b,.5f,u1,v1},e{l+bottomShift,b,.5f,u0,v1};
   if(angle){
    // Use the entire label's baseline and alignment origin as the
    // pivot, so separate digits stay on the same board plane.
    const float mid=y+.5f*scale*height;
    auto rot=[&](Vtx& pt){
     float dx=pt.x-anchor,dy=pt.y-mid;
     pt.x=anchor+ca*dx-sa*dy;pt.y=mid+sa*dx+ca*dy;
    };
    rot(a);rot(q);rot(d);rot(e);
   }
   buffer[n++]=a;buffer[n++]=q;buffer[n++]=d;buffer[n++]=a;buffer[n++]=d;buffer[n++]=e;
  }
  x+=(g.advance*scale+spacing)*sx;
 }
 if(n)gpu::glyphs(atlas,buffer,n,c);
}
bool Paint::init(){
 Bank fonts;
 if(!art.init()||!movies.open("movie")||!fonts.open("fonts"))return false;
 if(!body.load(fonts,"normal")||!title.load(fonts,"title")||!score.load(fonts,"score")||!price.load(fonts,"price"))return false;
 Movie::prepareShared();
 gpu::prepareLens();
 // Prime both streams before the first interactive screen.
 return overlay.prime(movies,tag("T_PRERENDER_OP_SC"))&&
        actor.prime(movies,tag("T_FAM_STANDBY_A_TYPEC_07"));
}
void Paint::close(){
 gpu::wait();actor.close();overlay.close();Movie::releaseShared();art.close();movies.close();world.close();
 gpu::destroy(body.atlas);gpu::destroy(title.atlas);gpu::destroy(score.atlas);gpu::destroy(price.atlas);
}
void Paint::begin(gpu::Lens mode){art.trim();gpu::begin(mode);}
#include "lens.inc"
void Paint::finish(){
 gpu::finish();
}
void Paint::celBack(const string&name,float x,float y,float w,float h,float edge,u32 tint){
 auto sep=name.rfind('_');
 if(sep==string::npos)return;
 string k=name.substr(0,sep),number=name.substr(sep);
 paired(k+"_BACK"+number,k+"_FRONT"+number,x,y,w,h,edge,tint);
}
void Paint::behindTable(const string&back,float x,float y,float w,float h,float edge,u32 tint){
 auto* t=art.get(tag(back));
 if(t){
  float tx=x+float((t->trim>>16)&32767)*w/800.f;
  float ty=y+float(t->trim&65535)*h/450.f;
  float shown=clamp((edge-ty)*450.f/h,0.f,float(t->h));
  if(shown>0)gpu::quad(*t,tx,ty,t->w*w/800.f,shown*h/450.f,tint,0,0,0,float(t->w),shown);
 }
}
void Paint::paired(const string&back,const string&front,float x,float y,float w,float h,float edge,u32 tint){
 behindTable(back,x,y,w,h,edge,tint);
 if(art.bank.find(tag(front)))img(front,x,y,w,h,tint);
}
void Paint::floorGlow(Vec middle,float radius,u32 tint,bool cone,const Camera& cam){
 Tex* t=art.get(tag("soft"));if(!t||!tint)return;
 Vtx v[4];float x=middle.x,y=middle.y,z=middle.z;
 if(!cone){
  v[0]={x-radius,y-radius,z,0,1};v[1]={x-radius,y+radius,z,0,0};
  v[2]={x+radius,y+radius,z,1,0};v[3]={x+radius,y-radius,z,1,1};
 }else{
  Vec left=middle-cam.right*radius,right=middle+cam.right*radius;
  Vec apex=middle+Vec{0,0,420},tl=apex-cam.right*5,tr=apex+cam.right*5;
  v[0]={left.x,left.y,left.z,0,.60f};v[1]={tl.x,tl.y,tl.z,0,.12f};
  v[2]={tr.x,tr.y,tr.z,1,.12f};v[3]={right.x,right.y,right.z,1,.60f};
 }
 static const u16 indices[]={0,1,2,0,2,3};
 gpu::geometry(*t,{0,tint,4,6,1,middle,radius},v,indices);
}
void Paint::note(const string&key,Vec pos,float yaw){
 Tex*t=art.get(tag(key));if(!t)return;
 Vec x={-sinf(Deg*yaw)*8.f,cosf(Deg*yaw)*8.f,0};
 Vec y={cosf(Deg*yaw)*10.5f,sinf(Deg*yaw)*10.5f,0};
 auto corner=[&](float a,float b,float u,float v){
  Vec q=pos+x*a+y*b;
  return Vtx{q.x,q.y,q.z,u,v};
 };
 const Vtx points[]={corner(-1,-1,0,1),corner(-1,1,0,0),corner(1,1,1,0),corner(1,-1,1,1)};
 constexpr u16 indices[]={0,1,2,0,2,3};
 gpu::geometry(*t,{0,white,4,6,1,pos,16},points,indices);
}
void Paint::upright(const string&key,const Camera&cam,Vec m,float w,float h,u32 tint){
 if(!(tint>>24))return;
 Tex*t=art.get(tag(key));if(!t)return;
 Vec left=m-cam.right*(w*.5f),right=m+cam.right*(w*.5f);
 float lo=m.z-h*.5f,hi=lo+h;
 const Vtx points[]={{left.x,left.y,lo,0,1},{left.x,left.y,hi,0,0},{right.x,right.y,hi,1,0},{right.x,right.y,lo,1,1}};
 constexpr u16 indices[]={0,1,2,0,2,3};
 if(key=="stand1"&&cam.pos.y< -150.f){
  float k=ease((-150.f-cam.pos.y)/120.f);
  float reflection[4]={1+.19f*k,1+.145f*k,1+.18f*k,1.f};
  gpu::geometry(*t,{0,tint,4,6,1,m,h},points,indices,reflection);
 }else gpu::geometry(*t,{0,tint,4,6,1,m,h},points,indices);
}
void Paint::img(const string& k,float x,float y,float w,float h,u32 c,float angle){
 if(!(c>>24))return;
 auto*t=art.get(tag(k));if(!t)return;
 if(t->trim&0x40000000u){
  gpu::quad(*t,x,y,w,h,c,angle,-float((t->trim>>16)&16383),-float(t->trim&65535),800,450);
  return;
 }
 if(t->trim&0x80000000u){
  x+=float((t->trim>>16)&32767)*w/800.f;
  y+=float(t->trim&65535)*h/450.f;
  w=w*t->w/800.f;h=h*t->h/450.f;
 }
 gpu::quad(*t,x,y,w,h,c,angle,0,0,float(t->w),float(t->h));
}
void Paint::center(const string& k,float x,float y,float w,float h,u32 c,float angle){img(k,x-w*.5f,y-h*.5f,w,h,c,angle);}
void Paint::warmSpirit(int kind,float age){
 if(!art.worker||kind<0||kind>=13)return;
 const auto& sheet=flips::ghost[kind];
 // Each drawing is held for three source frames. Look up distinct cells
 // by their real track, so the preroll also works across a loop seam.
 int now=int(max(0.f,age)*sheet.rate)%sheet.size;
 u32 last=0;
 for(int n=0;n<sheet.size;++n){
  u32 key=tag(sheet.cells[(now+n)%sheet.size]);
  if(key==last)continue;
  if(!art.anticipate(key))break;
  last=key;
 }
}
void Paint::spirit(int kind,float age,float x,float y,float side,float opacity,bool mirror){
 if(kind<0||kind>=13||opacity<=0)return;
 const char* key=flips::ghost[kind].at(age,true);
 const auto& cell=spiritCells[kind*8+(key[strlen(key)-1]-'0')];
 // The bar views the back of the flipbook plane. The comic widget
 // shows its front. Reflect around the canvas origin, not the trimmed cel.
 const float scale=side/1116.f,sx=mirror?-scale:scale;
 img(key,x+(cell.x-558.f)*sx,y+(cell.y-558.f)*scale,cell.w*sx,cell.h*scale,alpha(white,opacity));
 // A cold touch may bypass focus entirely. Queue future cells after
 // this draw so the worker never starts a duplicate read of its first cel.
 warmSpirit(kind,age);
}
void Paint::pic(const string& k,float cx,float cy,float h,u32 c,float angle,float sx){
 if(!(c>>24))return;
 auto*t=art.get(tag(k));if(!t)return;
 float w=t->w*h/t->h*sx;
 gpu::quad(*t,cx-w*.5f,cy-h*.5f,w,h,c,angle,0,0,float(t->w),float(t->h));
}
void Paint::text(const string& s,float x,float y,float sz,u32 c,int align,float maxw,bool serif){
 if(c>>24)(serif?title:body).draw(s,x,y,sz,c,align,maxw);
}
int Paint::paragraph(const string&s,float x,float y,float sz,float w,int limit,u32 c,int align,float leading,float shear){
 const char*start=s.c_str(),*p=start;float width=0;int lines=0;
 while(*p&&lines<limit){
  const char*q=p;u32 ch=utf(p);
  auto it=body.glyph.find(ch);float cw=it==body.glyph.end()?sz:it->second.advance*sz/body.height;
  bool punctuation=ch==0x3002||ch==0x3001||ch==0xff0c||ch==0xff01||ch==0xff1f||ch==0x201d||ch==0xff09||ch==0x2026||ch==0x300d||ch==0x300f||ch==0x2e||ch==0x2c;
  if(ch=='\n'||(width+cw>w&&q>start&&(!punctuation||width+cw>w+sz*1.35f))){
   if(c>>24)body.draw(string(start,q-start),x,y+lines*sz*leading,sz,c,align,w,1,shear);
   ++lines;
   start=(ch=='\n'||ch==' ')?p:q;width=0;
  }
  if(ch!='\n')width+=cw;
 }
 if(p>start&&lines<limit){
  if(c>>24)body.draw(string(start,p-start),x,y+lines*sz*leading,sz,c,align,w,1,shear);
  ++lines;
 }
 return lines;
}
}

