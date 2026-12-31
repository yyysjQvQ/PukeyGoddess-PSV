#include "render.hpp"
#include "board_mesh.inc"
#include "search_props.inc"
#include "flipbooks.inc"
#ifdef __vita__
#include <vitasdk.h>
#include "wave_cache.hpp"
#include <atomic>
#endif
namespace pg {
#include "drink.inc"
#include "interact.inc"
#include "edge_light.inc"
#include "ghost_poses.inc"
#include "mouth_light.inc"
#include "cup_light.inc"
#include "mouth.inc"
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
 if(!repeat&&id==tag("circleMat"))prepareCupLight(rgba,w,h);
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
#ifdef __vita__
 // These two animated overlays use their existing luminance texel
 // directly. Keep the independent smoke alpha and original colour tint.
 if(!repeat&&(id==tag("lookSmoke")||id==tag("lookGrain"))&&
    gpu::createLuma(t,rgba,w,h,id==tag("lookSmoke"))){
  t.trim=trim;return true;
 }
 // Six fixed overlays are pure white or pure black before tinting.
 // Coloured, repeating or unsupported textures retain the RGBA path.
 const bool dark=id==tag("focusEdge");
 if(!repeat&&(dark||id==tag("soft")||id==tag("shade")||id==tag("vignette")||
      id==tag("shadow")||id==tag("drunkEdge"))&&gpu::createMask(t,rgba,w,h,dark)){
  t.trim=trim;return true;
 }
#endif
 bool resident=repeat||id==tag("cutin")||id==tag("rack")||id==tag("stand1")||
   id==tag("stageEdge0")||id==tag("counter_surface");
 if(!gpu::create(t,w,h,repeat,resident))return false;
 t.trim=trim;gpu::upload(t,rgba,w,h);
 if(repeat||id==tag("board"))t.solid=Tex::opaquePixels(rgba,w*h);
 if(id==tag("cutin")&&!trim)t.handBorder=Tex::coversBorder(rgba,w,h)?Tex::border:0;
 return true;
}
#include "looks.inc"
static int actorStage(u32 id,int grade){
 return grade&&std::binary_search(std::begin(actorLookIds),std::end(actorLookIds),id)?grade:0;
}
static u32 imageKey(u32 id,int stage){return id^(stage*0x3c6ef365u);}
// Spread light from the central opening over the narrow wood between
// the three lit bays. Work in the 800 x 600 cabinet texture's space so
// the defocused version follows the same projection. Keep the bright
// glass, room variants, painting and all foreground layers unchanged.
static void cabinetLight(u32 id,u8* p,int w,int h){
 if(!((w==800&&h==600&&id==tag("shelf"))||
      (w==400&&h==300&&id==tag("shelfSoft"))))return;
 const int stride=800/w;
 for(int y=0;y<360/stride;y++){
  const float v=(y+.5f)*stride;
  const float vertical=ease((v-28)/34)*ease((360-v)/40);
  if(vertical<=0)continue;
  for(int x=44/stride;x<108/stride;x++){
   float u=(x+.5f)*stride;
   int weight=int(256*vertical*ease((u-44)/18)*ease((108-u)/20)+.5f);
   if(!weight)continue;
   for(int side=0;side<2;side++){
    u8* a=p+4*(y*w+w/2+(side?x:-1-x));
    int k=weight*clamp(182-int(a[0]),0,80);
    if(k){
     a[0]=u8(min(255,a[0]+(k*34+10240)/20480));
     a[1]=u8(min(255,a[1]+(k*23+10240)/20480));
     a[2]=u8(min(255,a[2]+(k*26+10240)/20480));
    }
   }
  }
 }
}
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
 else if(stage==Art::victoryLight||stage==Art::secondTableLight||stage==Art::sleeveLight||stage==Art::secondSleeveLight){
  // Victory camera exposures from the original front/back layers.
  // The second table has warmer highlights than its wide shot.
  static const auto level=[](){
   std::array<u8,3072> a{};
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
   // In the close-up over the raised sleeve, dark cloth stays neutral
   // while the hand catches the window. Both flipbook layers use this
   // curve when decoded, including the first pose prepared during a sip.
   fill(6,{0,20,42,68,85,162,204,224,237,255},{0,10,24,44,61,150,210,234,255,255});
   fill(7,{0,20,42,62,126,154,177,190,222,255},{0,16,34,53,107,139,166,193,248,255});
   fill(8,{0,20,45,70,132,173,181,201,223,255},{0,13,33,57,113,161,173,207,248,255});
   // Second room, raised hand only. Measure against the 44/63 shot.
   // Keep the glove neutral and the dark cuff below the pink window.
   fill(9, {0,20,45,68,84,162,207,223,236,255},{0,0,1,1,19,164,212,246,255,255});
   fill(10,{0,20,35,52,66,119,153,178,190,255},{0,0,0,0,18,95,135,145,189,255});
   fill(11,{0,20,38,61,79,132,169,181,202,255},{0,0,1,2,19,111,166,182,208,255});
   return a;
  }();
  map=level.data()+(stage==Art::secondSleeveLight?2304:stage==Art::sleeveLight?1536:stage==Art::secondTableLight?768:0);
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
  // The idle wide shot and later regular toasts catch more reflected
  // light. The film and the mouth use the same curves in each shot.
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
#if defined(__vita__) || defined(_WIN32)
 // Little-endian RGBA on both targets. memcpy accepts unaligned data,
 // avoids aliasing and compiles to one word load and store on Vita.
 const u8* green=map+256;const u8* blue=map+512;
 for(int n=0;n<count;n++,px+=4,source+=4){
  u32 v;memcpy(&v,source,4);
  v=(v&0xff000000u)|u32(map[v&255u])|u32(green[(v>>8)&255u])<<8|u32(blue[(v>>16)&255u])<<16;
  memcpy(px,&v,4);
 }
#else
 for(int n=0;n<count;n++,px+=4,source+=4){
  px[0]=map[source[0]];px[1]=map[256+source[1]];px[2]=map[512+source[2]];px[3]=source[3];
 }
#endif
}
static constexpr int glassHighlightStage=int(Art::Variant::GlassGlint);
static constexpr int glassValueStage=int(Art::Variant::GlassValue);
static bool uploadPacked(u32 id,Tex&t,const Bytes& packed,Bytes& raw,bool repeat,int stage){
 if(packed.size()<=8)return false;
 int w=get16(packed.data()),h=get16(packed.data()+2);
 if(w<=0||h<=0||w>2048||h>2048)return false;
 raw.resize(w*h*4);
 if(!decompress(packed.data()+8,packed.size()-8,raw.data(),raw.size()))return false;
 lightMouth(id,raw.data(),w,h);
 cabinetLight(id,raw.data(),w,h);
 if(stage==int(Art::Variant::TrickShade)){
  if(id!=tag("focusEdge")||!Tex::constantRGB(raw.data(),w*h,0))return false;
  // The stationary card vignette covers a blue-black wash (10, 53).
  // Compose their straight alpha once with the original 8-bit values.
  // This never samples or rescales any part of the underlying picture.
  u8 opacity[256],blue[256];
  for(int a=0;a<256;a++){
   int amount=255*a+53*(255-a);
   opacity[a]=u8((amount+127)/255);
   blue[a]=u8((530*(255-a)+amount/2)/amount);
  }
  for(int j=0;j<w*h*4;j+=4){
   u8 a=raw[j+3];raw[j+2]=blue[a];raw[j+3]=opacity[a];
  }
 }else if(stage==glassHighlightStage){
  // Extract the brightest parts of the four original glass loop cels
  // at upload time. This copy carries the reflection, not the liquid.
  for(int n=0;n<w*h*4;n+=4){
   int l=min(raw[n+1],raw[n+2]);
   raw[n+3]=u8(raw[n+3]*clamp(l-194,0,49)/49);
  }
 }else if(stage==glassValueStage){
  // The glass material lights the cream fill of the normal number
  // brushes to white. Keep the line work, edge alpha and other uses.
  for(int n=0;n<w*h*4;n+=4){
   int l=min(raw[n],raw[n+1]),b=raw[n+2];
   if(l>160&&b<l&&l-b<=36)raw[n+2]=u8(l);
  }
 }else if(stage)applyActorLUT(raw.data(),w*h,stage);
 if(!uploadImage(t,id,raw.data(),w,h,get32(packed.data()+4),repeat))return false;
#ifndef __vita__
 t.sourceID=id;
#endif
 return true;
}
bool unpackTex(Bank& bank,u32 id,Tex&t,Bytes& packed,Bytes& raw,bool repeat,int stage){
 return bank.bytes(id,packed)&&uploadPacked(id,t,packed,raw,repeat,stage);
}
// A glass can be redrawn with a highlight, or a fire cel sampled
// again, long after trim() has released the first GPU image. Remember
// the compressed record on a successful demand load. No extra reads at
// startup. The illustration worker keeps its own file and buffers.
static bool recurringEffect(u32 id){
 static const vector<u32> keys=[](){
  vector<u32> v{tag("bonusCoin")};
  for(auto name:flips::GLASS_A_TYPEA_LOOP_cells)v.push_back(tag(name));
  // Preserve the compressed fallback through explicit texture purges.
  for(auto name:flips::GLASS_A_TYPEA_SELECT_cells)v.push_back(tag(name));
  for(auto name:flips::TRICKEFFECT_FIRE_A_cells)v.push_back(tag(name));
  std::sort(v.begin(),v.end());
  v.erase(std::unique(v.begin(),v.end()),v.end());
  return v;
 }();
 return std::binary_search(keys.begin(),keys.end(),id);
}
Tex* Art::get(u32 id,Variant variant){
#ifdef PGST_PREFETCH_TEST
 shown.push_back(id);
#endif
 const int requested=variant==Variant::Normal?grade:~int(variant);
 Recent& hot=recent[(id*0x9e3779b1u)>>24];
#if !defined(__vita__) || defined(PGST_GXM_AUDIT) || defined(PGST_STRESS)
 ++lookups;
#endif
 if(hot.sprite&&hot.id==id&&hot.light==requested){
#if !defined(__vita__) || defined(PGST_GXM_AUDIT) || defined(PGST_STRESS)
  ++hits;
#endif
#ifdef PGST_GXM_AUDIT
  const int stage=variant==Variant::Normal?actorStage(id,grade):int(variant);
  auto current=images.find(imageKey(id,stage));
  if(current==images.end()||&current->second!=hot.sprite){log("FAIL stale art cache");std::abort();}
#endif
  hot.sprite->last=frame;
  return hot.sprite->t.handle?&hot.sprite->t:nullptr;
 }
 int stage=variant==Variant::Normal?actorStage(id,grade):int(variant);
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
  auto saved=retained.find(id);
  const Bytes* original=saved==retained.end()?nullptr:&saved->second;
#ifdef __vita__
  if(!original&&worker)original=static_cast<IllustrationWorker*>(worker)->entrance.find(id);
#endif
  bool ok=original?uploadPacked(id,s.t,*original,pixels,false,stage):
      unpackTex(bank,id,s.t,packed,pixels,false,stage);
  if(!ok){if(missing++<12)log("sprite unavailable %08x",id);return nullptr;}
  if(!original&&!retained.empty()&&
     packed.size()<=560u*1024u-effectBytes&&recurringEffect(id)){
   retained.emplace(id,packed);
   effectBytes+=u32(packed.size());
  }
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
  if(elapsed(start)>.02f)log("Image sync %08x %dx%d %.2f ms",id,s.t.w,s.t.h,elapsed(start)*1000.f);
#endif
#ifndef __vita__
  s.t.kind='A';
#endif
  s.keepCard(id,pixels);
  hot={&s,id,requested};s.last=frame;bytes+=s.t.w*s.t.h*4;peak=max(peak,bytes);return &s.t;
 }
 hot={&it->second,id,requested};it->second.last=frame;
 return it->second.t.handle?&it->second.t:nullptr;
}
#include "card_burn.inc"
static const vector<u32>& playArt(){
 static const vector<u32> keys=[](){
  vector<u32> v;
  for(const char*k:{"board","digit-","T_CloudNoise","flowField","lookSmoke","bottleAura","drinksFog","pcDrunkShade","drunkEdge","stageEdge0","stageEdge1","stageEdge2","stageEdge3","focusEdge","dialogueMain","dialogueSub","circleMat","fontShade","statusFill","lookGrain","staticNoise","money","coin","white","meter","meterHead","meterRear","tube","rack","cutin","stand1","Player_WaitCheer0","oneL","oneLFocus","oneR","oneRFocus","helpIcon","ink10","ink21","selL","selR","handL","handR","card1_1","card2_1","card3_1","pickNormal","pickFocus","pickDown","barneg"})v.push_back(tag(k));
  // The first table uses these even under its fade. Avoid file reads
  // inside the first draw and protect the common frames from eviction.
  for(const char* k:{"barDivide","barLine","ruleicon"})v.push_back(tag(k));
  for(const char* k:flips::FIRE_A_TYPEA_LOOP_cells)if(v.back()!=tag(k))v.push_back(tag(k));
  // These nine small poses otherwise fault in one by one while the
  // pickup camera is moving. Keep one copy shared by all table lights.
  for(const char* k:flips::GLASS_A_TYPEA_SELECT_cells)if(v.back()!=tag(k))v.push_back(tag(k));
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
// Keep only the original compressed bytes for small, repeatedly evicted
// mouth and glass cels. All grades still go through the normal decoder.
static void retainBrushes(Art& art,vector<u32>& ids,u32 budget,const char* label){
 const size_t before=art.retained.size();
 std::sort(ids.begin(),ids.end());
 ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
 vector<Bank::Entry> todo;
 for(u32 key:ids)if(auto* e=art.bank.find(key))todo.push_back(*e);
 std::sort(todo.begin(),todo.end(),[](auto a,auto b){return a.off<b.off;});
 u32 size=0;
 for(const auto& entry:todo){
  if(entry.sz<=8||entry.sz>budget-size)continue;
  Bytes payload;
  if(!art.bank.bytes(entry.id,payload))continue;
  size+=entry.sz;
  art.retained.emplace(entry.id,std::move(payload));
 }
 log("%s preload: %u cels, %u bytes",label,unsigned(art.retained.size()-before),size);
}
// Ten numeric brushes also serve the lit glass labels. Together the
// six shuffle frames, mouth layers and digits use 337,933 bytes.
static void warmSmallArt(Art& art){
 if(!art.retained.empty())return;
 vector<u32> ids;
 for(const auto& m:shapes){
  const string name=fmt("T_FamMouth_STANDBY_A_TYPEA_%02d_A%d",m.face,m.level);
  ids.push_back(tag(name));
  int previous=0;
  for(u8 alt:m.alt){
   if(alt&&int(alt)!=previous)ids.push_back(tag(name+fmt("_V%d",int(alt))));
   previous=alt;
  }
 }
 for(const char* key:flips::GLASS_A_TYPEA_START_cells)
  if(strstr(key,"_START_"))ids.push_back(tag(key));
 for(int i=0;i<10;i++)ids.push_back(tag(fmt("digit%d",i)));
 retainBrushes(art,ids,352u*1024u,"Mouth and glass");
 // Store the original compressed records of repeated HUD, key and skill
 // images. They still use the usual lighting, texture and eviction paths.
 ids.clear();
 // At first focus, press and difficulty selection these five brushes
 // used to seek the data bank inside the draw. Only their original
 // compressed records stay resident, including after texture eviction.
 for(auto key:{"focusOld","baseNormal","baseDown","boxCheck","cardCheck",
  "cardObi","vignette","ruleDivider","pink","frameMenu","green",
  "button","turnStrip","barpos","menuGlyph","glass","key0",
  "key1","key2","T_TRICKEFFECT_SMOKE_A_0001","T_TRICKEFFECT_SMOKE_A_0003","T_TRICKEFFECT_SMOKE_A_0004","T_TRICKEFFECT_SMOKE_A_0005",
  "T_TRICKEFFECT_SMOKE_A_0007","T_TRICKEFFECT_SMOKE_A_0008","T_TRICKEFFECT_SMOKE_A_0011"})ids.push_back(tag(key));
 retainBrushes(art,ids,640u*1024u,"Interface");
}
// In the normal seated view, the upper and lower washes never move.
// Fold them into the existing 480x272 vignette once, using the exact
// source alpha of the shade ramp. The scene itself remains 960x544.
#include "coverage.inc"
void Art::prepareEdge(){
 if(tableEdge.handle)return;
 auto read=[&](u32 id,int w,int h){
  if(!bank.bytes(id,packed)||packed.size()<=8||get16(packed.data())!=w||
     get16(packed.data()+2)!=h||get32(packed.data()+4))return false;
  pixels.resize(4*w*h);
  return decompress(packed.data()+8,packed.size()-8,pixels.data(),pixels.size());
 };
 if(!read(tag("shade"),256,256)||!Tex::constantRGB(pixels.data(),256*256,255))return;
 u8 ramp[256];
 for(int y=0;y<256;++y){
  const u8* row=pixels.data()+y*256*4;
  ramp[y]=row[3];
  for(int x=1;x<256;++x)if(row[x*4+3]!=ramp[y])return;
 }
 if(!read(tag("stageEdge0"),480,272))return;
 edgeCoverage=checksum(pixels.data(),pixels.size())==edgeSource;
 for(int y=0;y<272;++y){
  const int mid=2*y+1;
  const bool upper=mid<204;
  if(!upper&&mid<=H-142)continue;
  const float v=upper?1.f-mid/204.f:(mid-(H-142))/142.f;
  float k=clamp(v*256.f-.5f,0.f,255.f);int j=int(k);
  const float a=mix(float(ramp[j]),float(ramp[min(j+1,255)]),k-j);
  const int tint[3]={upper?1:16,0,upper?5:12};
  const int z=int(a*(upper?67:41)+.5f);
  if(!z)continue;
  u8* p=pixels.data()+y*480*4;
  for(int x=0;x<480;++x,p+=4){
   int lo=p[3]*(65025-z),hi=255*z,total=lo+hi;
   for(int c=0;c<3;++c)p[c]=u8((u32(p[c])*lo+u32(tint[c])*hi+total/2)/total);
   p[3]=u8((total+32512)/65025);
  }
 }
 if(!gpu::create(tableEdge,480,272,false,true))return;
 gpu::upload(tableEdge,pixels.data(),480,272);
#ifndef __vita__
 tableEdge.sourceID=tag("stageEdge0");tableEdge.kind='A';
#endif
 bytes+=480*272*4;peak=max(bytes,peak);
}
#include "red_edge.inc"
void Art::warm(bool play){
 if(!play){
  warmSmallArt(*this);
  prepareEdge();prepareRedEdge();
  // Both precompositions are optional. Memory pressure must leave
  // the original multi-pass brushes available without a missing asset.
  if(!trickShade.handle&&unpackTex(bank,tag("focusEdge"),trickShade,packed,pixels,false,int(Variant::TrickShade))){
   bytes+=trickShade.w*trickShade.h*4;peak=max(bytes,peak);
#ifndef __vita__
   trickShade.kind='A';
#endif
  }
  if(bank.bytes(tag("burnNoise"),packed)&&packed.size()>8){
   int w=get16(packed.data()),h=get16(packed.data()+2);
   if(w>0&&w<=256&&h>0&&h<=256){
    pixels.resize(w*h*4);
    if(decompress(packed.data()+8,packed.size()-8,pixels.data(),pixels.size())){
     if(w==256&&h==256)prepareFire(pixels.data());
     for(int y=0;y<12;y++)for(int x=0;x<16;x++)
      fire[y][x]=pixels[((y*h/12)*w+x*w/16)*4];
    }
   }
  }
  for(const char*k:{"heading","alliance","focus","button","soft","panel","box","pink","green","shade","vignette","wait","shadow"})get(tag(k));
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
  for(int i=0;i<10;i++)v.push_back(imageKey(tag(fmt("digit%d",i)),glassValueStage));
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
 forget();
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
void Art::releaseImages(){
 forget();gpu::destroy(tableEdge);gpu::destroy(trickShade);gpu::destroy(redEdge);
 for(auto& it:images)gpu::destroy(it.second.t);
 images.clear();bytes=0;
}
void Art::close(){
#if !defined(__vita__) || defined(PGST_GXM_AUDIT) || defined(PGST_STRESS)
 if(lookups>1000)log("Image lookups: %u hits from %u requests",hits,lookups);
#endif
 releaseWorker();for(auto& t:burnTargets)gpu::destroy(t.t);burnTargets.clear();
 releaseImages();retained.clear();effectBytes=0;bank.close();
}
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
 for(auto& group:bounds)group.clear();
 geometryFile.close();
 if(geometryData){gpu::releaseArena(geometryData);geometryData=nullptr;}
 geometrySize=geometryRead=0;scannedItems=scannedBytes=0;outlinesReady=false;
}
bool World::readGeometry(u32 limit){
 if(!geometryData){
  if(!geometryFile.open(string(content)+"world.bin"))return false;
  auto* hd=geometryHeader;
  if(!geometryFile.read(0,hd,8)||!hd[0]||hd[0]>3000||hd[1]>(16u<<20)){
   cancelGeometry();return false;
  }
  baseBytes=hd[1]+hd[0]*sizeof(Chunk);geometryRead=0;
  const auto end=geometryFile.size();
  if(end<8+baseBytes||end>8+baseBytes+(4u<<20)||(end&3)){
   cancelGeometry();return false;
  }
  geometrySize=u32(end)-8;
  size_t need=geometrySize+4*sizeof(Plane)+sizeof(boardMesh::vertices)+sizeof(boardMesh::elements);
  withOutlines=hd[0]==interactionWorldCount;
  const auto ordinary=need+(withOutlines?interactionBytes:0);
  // Optional aligned copies of immutable silhouette indices. On a
  // tight allocation keep the existing per-frame index copy path.
  if(withOutlines){
   geometryData=gpu::arena(ordinary+4+TablePack::bytes+rimStorage+TablePack::focusBytes);
   swatches.focusStorage=geometryData!=nullptr;
   if(!geometryData)geometryData=gpu::arena(ordinary+4+TablePack::bytes+rimStorage);
  }
  rimReserved=geometryData!=nullptr;
  if(!geometryData)geometryData=gpu::arena(ordinary+4+TablePack::bytes);
  swatches.reserved=geometryData!=nullptr;
  if(!geometryData)geometryData=gpu::arena(ordinary);
  if(!geometryData&&withOutlines){withOutlines=false;geometryData=gpu::arena(need);}
  if(!geometryData){cancelGeometry();return false;}
 }
 if(!geometryFile)return true;
 u32 n=min(geometrySize-geometryRead,limit);
 if(!geometryFile.read(8+geometryRead,static_cast<u8*>(geometryData)+geometryRead,n)){
  cancelGeometry();return false;
 }
 geometryRead+=n;
 if(geometryRead==geometrySize)geometryFile.close();
 return true;
}
// Keep the room private until it is complete. A quick start can finish
// the same cursor synchronously. In particular, never sort the seat twice.
bool World::bindGeometry(u32 limit){
 if(!geometryData||geometryRead!=geometrySize||scannedBytes>baseBytes)return false;
 const u32 total=geometryHeader[0];
 if(!scannedItems){items.resize(total);ordered.reserve(total);visibleItems.reserve(total);viewValid=false;}
 const u32 end=min(total,scannedItems+limit);
 u8* ptr=static_cast<u8*>(geometryData)+scannedBytes;
 u32 left=baseBytes-scannedBytes;
 const u32 chair=tag("T_Counterchair01_C");
 for(;scannedItems<end;++scannedItems){
  auto& item=items[scannedItems];
  Chunk& c=item.head;
  if(left<sizeof(c))return false;
  memcpy(&c,ptr,sizeof(c));ptr+=sizeof(c);left-=sizeof(c);
  if(!c.nv||c.nv>65535||!c.ni||c.ni%3||c.ni>1000000)return false;
  u32 n=(c.nv*20+c.ni*2+3)&~3u;
  if(n>left)return false;
  const int panel=Cabinet::slot(c.id);
  if(panel>=0&&cabinet.loaded[panel]){
   item.panel=panel;item.t=&cabinet.image;
  }else{
   auto found=mats.find(c.id);
   if(found==mats.end())return false;
   item.t=&found->second;
  }
  if(onCounter(c))foreground.push_back(&item);
  item.v=(Vtx*)ptr;item.ind=(u16*)(ptr+c.nv*20);ptr+=n;left-=n;
  // Validate source indices once before publishing the shared GPU arena.
  for(u32 j=0;j<c.ni;++j)if(item.ind[j]>=c.nv)return false;
  if(item.panel>=0&&!cabinet.remap(item.panel,item.v,c))return false;
  // Signed interval along the bar's diagonal, including the complete
  // sphere. The same interval test applies to a whole merged group.
  float along=.8660254f*c.pos.x+.5f*c.pos.y;
  item.wallMin=along-c.r;item.wallMax=along+c.r;
  float across=-.5f*c.pos.x+.8660254f*c.pos.y;
  item.crossMin=across-c.r;item.crossMax=across+c.r;
  item.zMin=c.pos.z-c.r;item.zMax=c.pos.z+c.r;
  // Bounds stay in CPU memory. They are derived from the exact vertices
  // used by this mesh, once at binding, without changing its GPU data.
  if(c.flags<=1){
   Vec lo{item.v->x,item.v->y,item.v->z},hi=lo;
   for(u32 j=1;j<c.nv;j++){
    const auto& v=item.v[j];
    lo.x=min(lo.x,v.x);lo.y=min(lo.y,v.y);lo.z=min(lo.z,v.z);
    hi.x=max(hi.x,v.x);hi.y=max(hi.y,v.y);hi.z=max(hi.z,v.z);
   }
   item.center=(lo+hi)*.5f;item.half=(hi-lo)*.5f;
   if(!c.flags){
    item.wallMin=.8660254f*lo.x+.5f*lo.y;item.wallMax=.8660254f*hi.x+.5f*hi.y;
    item.crossMin=-.5f*hi.x+.8660254f*lo.y;item.crossMax=-.5f*lo.x+.8660254f*hi.y;
    item.zMin=lo.z;item.zMax=hi.z;
   }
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
 scannedBytes=baseBytes-left;
 if(scannedItems==total){
  if(left)return false;
  if(!outlinesReady){
   if(withOutlines)outlineData(static_cast<u8*>(geometryData)+geometrySize+4*sizeof(Plane));
   if(geometrySize>baseBytes&&!bindDetail(ptr,geometrySize-baseBytes))return false;
   for(auto& group:bounds){group.clear();group.reserve(total);}
   for(auto& item:items){
    const auto& c=item.head;
    Ball b{c.pos,c.r,&item};
    bounds[0].push_back(b);
    if(!(c.pos.z+c.r< -200))bounds[1].push_back(b);
    if(!(c.pos.z-c.r> -100))bounds[2].push_back(b);
   }
   outlinesReady=true;
  }
 }
 return true;
}
// The optional LOD1 suffix contains only alternate index runs. Validate
// them all while the mapped arena is still private, before any GXM draw.
bool World::bindDetail(const u8* ptr,u32 length){
 if(length<16||memcmp(ptr,"LOD1",4)||get32(ptr+4)!=items.size()||
    get32(ptr+8)!=length-16||checksum(ptr+16,length-16)!=get32(ptr+12))return false;
 ptr+=16;length-=16;
 for(size_t i=0;i<items.size()+23;i++){
  const bool outline=i>=items.size();
  auto& item=outline?shapes[i-items.size()]:items[i];
  for(int tier=0;tier<2;tier++){
   if(length<4)return false;
   u32 count=get32(ptr);ptr+=4;length-=4;
   if(!count)continue;
   if(count>1000000||count%3)return false;
   u32 bytes=(2*count+3)&~3u;if(bytes>length)return false;
   const auto* indices=reinterpret_cast<const u16*>(ptr);
   ptr+=bytes;length-=bytes;
   if(outline&&!withOutlines)continue;
   if(count>item.head.ni)return false;
   for(u32 j=0;j<count;j++)if(indices[j]>=item.head.nv)return false;
   // The door has a separate brass pass. Its reduced surface can use
   // the exact original fittings if the prefix was exported verbatim.
   item.metalFirst[tier]=item.metal&&count>=item.metal&&
      memcmp(indices,item.ind,item.metal*sizeof(u16))==0;
   item.detail[tier]={indices,count};
   if(!outline)continue;
   // The view-dependent N.V ramp must not transform or stream vertices
   // which are no longer referenced by the cheaper outline.
   const size_t k=i-items.size();
   if(!item.head.nv||item.head.nv!=u32(rimFirst[k+1]-rimFirst[k])||
      rimPositions[k].size()!=item.head.nv)continue;
   auto& compact=rims[k][tier];
   compact.ids.clear();compact.indices.resize(count);
   // A rim only sees position and signed normal. At a seam, collapse
   // a duplicate only when all six inputs match bit for bit. Preserve
   // the original triangle order and keep hard edges separate.
   const auto* normals=rimNormal+rimFirst[k];
   const auto& pos=rimPositions[k];
   u32 size=8;while(size<item.head.nv*2)size*=2;
   vector<u16> slots(size,65535),used(item.head.nv,65535);
   for(u32 j=0;j<count;j++){
    const auto id=indices[j];auto& to=used[id];
    if(to==65535){
     const auto& p=pos[id];
     u32 hash=(get32(&p.x)*31u+get32(&p.y))*31u+get32(&p.z);
     hash=(hash^(hash>>16))*0x9e3779b1u;
     u32 a=(hash^(hash>>16))&(size-1);
     while(slots[a]!=65535){
      const auto other=compact.ids[slots[a]];
      if(!memcmp(&p,&pos[other],3*sizeof(float))&&!memcmp(normals[id],normals[other],3))break;
      a=(a+1)&(size-1);
     }
     if(slots[a]==65535){slots[a]=u16(compact.ids.size());compact.ids.push_back(id);}
     to=slots[a];
    }
    compact.indices[j]=to;
   }
   compact.points.clear();compact.points.reserve(compact.ids.size());
   for(auto id:compact.ids){
    const auto* n=normals[id];
    compact.points.push_back({pos[id],{float(n[0]),float(n[1]),float(n[2])}});
   }
  }
 }
 if(!length)return true;
 if(length<8||memcmp(ptr,"BCH1",4))return false;
 u32 n=get32(ptr+4);ptr+=8;length-=8;
 if(n>items.size()/2)return false;
 batches.clear();batches.resize(n);
 for(auto& batch:batches){
  if(length<16)return false;
  u32 parts=get32(ptr),nv=get32(ptr+4),ni=get32(ptr+8),tint=get32(ptr+12);
  ptr+=16;length-=16;
  if(parts<2||parts>24||!nv||nv>65535||!ni||ni%3||ni>1000000||tint>>24!=255)return false;
  u32 names=(parts*2+3)&~3u,bytes=names+nv*sizeof(Vtx)+((ni*2+3)&~3u);
  if(length<bytes)return false;
  u32 count=0;
  for(u32 j=0;j<parts;j++){
   u32 at=get16(ptr+j*2);if(at>=items.size())return false;
   Item& part=items[at];
   if(part.owner||part.batch||part.head.flags||part.seat||part.rim||part.metal)return false;
   if(!j){
    batch.head=part.head;batch.t=part.t;
    batch.wallMin=part.wallMin;batch.wallMax=part.wallMax;
    batch.crossMin=part.crossMin;batch.crossMax=part.crossMax;
    batch.zMin=part.zMin;batch.zMax=part.zMax;
   }
   else if(part.head.id!=batch.head.id||onCounter(part.head)!=onCounter(batch.head))return false;
   batch.wallMin=min(batch.wallMin,part.wallMin);
   batch.wallMax=max(batch.wallMax,part.wallMax);
   batch.crossMin=min(batch.crossMin,part.crossMin);batch.crossMax=max(batch.crossMax,part.crossMax);
   batch.zMin=min(batch.zMin,part.zMin);batch.zMax=max(batch.zMax,part.zMax);
   count+=part.detail[0].count?part.detail[0].count:part.head.ni;
   part.batch=&batch;
  }
  if(count!=ni)return false;
  batch.v=reinterpret_cast<Vtx*>(const_cast<u8*>(ptr+names));
  batch.ind=reinterpret_cast<u16*>(batch.v+nv);
  batch.head.nv=nv;batch.head.ni=ni;batch.head.color=tint;
  for(u32 j=0;j<ni;j++)if(batch.ind[j]>=nv)return false;
  ptr+=bytes;length-=bytes;
 }
 return !length;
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
 const int panel=Cabinet::slot(id);
 if(!job->ok||job->row||!cabinet.store(panel,job->pixels.data(),w,h,mb)){
  if(!job->ok||(!job->row&&!gpu::create(job->pending,w,h,repeat,true))){
   log("Stage fallback at %08x",id);endStage();staged=true;return;
  }
  int rows=min(h-job->row,393216/(w*4));
  gpu::uploadStrip(job->pending,job->pixels.data(),job->row,rows);
  job->row+=rows;
  if(job->row<h)return;
  job->pending.solid=job->solid;
  mats[id]=job->pending;job->pending={};
  mb+=w*h*4.f/1048576;
 }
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
  // A mapped scene is uncached on Vita. Read the positions once at
  // load time instead of making thousands of uncached reads each frame.
  auto& cache=rimPositions[k];cache.resize(nv);
  for(unsigned j=0;j<nv;j++)cache[j]={shape.v[j].x,shape.v[j].y,shape.v[j].z};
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
 auto* compact=quality==Quality::Native?nullptr:&rims[spot][int(quality)];
 const Vtx* vertices=rimVertices.data();
 const u16* indices=s.ind;
 const float row=(tone+.5f)*.25f;
 if(compact&&!compact->points.empty()){
  h.nv=u32(compact->points.size());h.ni=u32(compact->indices.size());
  indices=compact->mapped?compact->mapped:compact->indices.data();
  // The ordered positions and converted normals are contiguous in CPU
  // memory. Preserve the exact dot product, square root and division.
  // Turning in place changes the view matrix but not the vector
  // from an object to the eye. Brightness still animates at frame rate.
  bool reuse=compact->lit.size()==h.nv&&compact->tone==tone&&
    compact->eye.x==cam.pos.x&&compact->eye.y==cam.pos.y&&compact->eye.z==cam.pos.z;
#ifndef __vita__
  reuse=reuse&&holdRims;
#endif
  if(!reuse){
   compact->lit.resize(h.nv);
   for(u32 j=0;j<h.nv;j++){
    const auto& point=compact->points[j];const auto& v=point.pos;
    Vec d=cam.pos-v;
    float u=.5f+d.dot(point.normal)*(.5f/127)/max(1.f,d.norm());
    compact->lit[j]={v.x,v.y,v.z,u,row};
   }
   compact->eye=cam.pos;compact->tone=tone;
  }
  vertices=compact->lit.data();
 }else{
  for(u32 j=0;j<h.nv;j++){
   const auto& v=rimPositions[spot][j];const auto* n=normal[j];
   Vec d=cam.pos-v;
   float dot=d.x*n[0]+d.y*n[1]+d.z*n[2];
   float u=.5f+dot*(.5f/127)/max(1.f,d.norm());
   rimVertices[j]={v.x,v.y,v.z,u,row};
  }
 }
 // Zero ID requests a frame-local copy on the Vita. Retain the exact
 // positions and depth test from the solid geometry underneath.
 h.id=0;h.color=alpha(white,amount);h.flags=1;
 gpu::geometry(rim,h,vertices,indices);calls++;tris+=h.ni/3;
}
#include "table.inc"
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
  const int panel=Cabinet::slot(d.id);
  if(panel>=0){
   if(cabinet.loaded[panel])continue;
   bool pack=!cabinet.failed;
#ifndef __vita__
   pack=pack&&packCabinet;
#endif
   if(pack&&bank.bytes(d.id,packed)&&packed.size()>8&&
      get16(packed.data())==Cabinet::side&&get16(packed.data()+2)==Cabinet::side){
    raw.resize(Cabinet::side*Cabinet::side*4);
    if(decompress(packed.data()+8,packed.size()-8,raw.data(),raw.size())&&
       cabinet.store(panel,raw.data(),Cabinet::side,Cabinet::side,mb))continue;
   }
  }
  Tex& t=mats[d.id];if(!unpackTex(bank,d.id,t,packed,raw,true)){log("Material error %08x",d.id);bank.close();close();return false;}
  mb+=t.w*t.h*4.f/1048576;
 }
 auto projection=[&](const char* name,int w,int h)->Tex*{
  u32 id=tag(name);
  if(!bank.find(id))return nullptr;
  Tex& t=mats[id];
  if(t.handle)return (t.w==w&&t.h==h)?&t:nullptr;
  if(!unpackTex(bank,id,t,packed,raw,false)||t.w!=w||t.h!=h){gpu::destroy(t);return nullptr;}
  t.solid=Tex::opaquePixels(raw.data(),w*h);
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
 constexpr size_t boardSize=sizeof(boardMesh::vertices)+sizeof(boardMesh::elements);
 if(swatches.reserved)prepareTable(prop+((boardSize+3)&~size_t(3)));
 if(rimReserved){
  auto* out=prop+((boardSize+3)&~size_t(3))+TablePack::bytes;
  if(swatches.focusStorage)prepareChoices(out+rimStorage);
  size_t left=rimStorage;
  // Only immutable vertices are shared. The sorted indices are copied
  // by gpu::geometry into the current frame's pool, never edited in flight.
  constexpr size_t panelBytes=Cabinet::maxVertices*sizeof(Vtx);
  if(cabinet.image.handle&&left>=panelBytes){
   cabinet.vertices=reinterpret_cast<Vtx*>(out);
   for(const auto& part:items)if(part.panel>=0)
    cabinet.add(part.panel,part.head,part.v,part.ind);
   out+=panelBytes;left-=panelBytes;
  }
  for(auto& shape:rims)for(auto& part:shape){
   size_t bytes=part.indices.size()*sizeof(u16),aligned=(bytes+3)&~size_t(3);
   if(!bytes||aligned>left)continue;
   memcpy(out,part.indices.data(),bytes);
   part.mapped=reinterpret_cast<const u16*>(out);
   out+=aligned;left-=aligned;
  }
 }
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
   t.solid=job->solid;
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
  t.solid=Tex::opaquePixels(raw.data(),t.w*t.h);
  (i?revealLook:counterLook)[look]=&t;
 }
}
void World::close(){
 endStage();cancelGeometry();staged=geometryFallback=materialsReady=false;
#ifdef __vita__
 delete static_cast<IllustrationWorker*>(lookWorker);lookWorker=nullptr;
#endif
 preload=uploaded=0;
 for(auto& t:swatches.lookup)gpu::destroy(t);
 for(auto& t:swatches.untinted)gpu::destroy(t);
 swatches=TablePack{};
 gpu::destroy(rim);rimVertices.clear();for(auto& r:rimPositions)r.clear();
 for(auto& shape:rims)for(auto& part:shape)part=CompactRim{};
 gpu::destroy(cabinet.image);cabinet=Cabinet{};
 for(auto&kv:mats)gpu::destroy(kv.second);
 mats.clear();foreground.clear();items.clear();batches.clear();ordered.clear();outlined.clear();for(auto& shape:shapes)shape=Item{};gpu::releaseArena(data);data=nullptr;mb=0;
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
 if(viewValid&&viewQuality==quality&&viewTable==table&&!memcmp(viewMatrix,cam.m,sizeof(viewMatrix)))return visibleItems;
 memcpy(viewMatrix,cam.m,sizeof(viewMatrix));viewValid=true;viewTable=table;viewQuality=quality;
 if(quality==Quality::Fast)for(auto& part:batches)part.submitted=false;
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
 auto submit=[&](Item& item,float z){
  const Chunk& c=item.head;
  // Only cull a prop in fast mode if its entire box clears a frustum
  // plane, with room for even the widest shifted outline (4.7 / 272).
  // Keep the original depth sort, including ties. A transparent pane
  // outside the frustum can leave the queue only after sorting.
  if(c.flags==1)item.clippedPane=false;
  if((!c.flags&&(!item.owner||quality==Quality::Fast))||(c.flags==1&&quality==Quality::Fast)){
   float margin=.25f+.02f*(z+c.r);
   for(const auto& plane:sides)
    if(plane.normal.dot(item.center)+plane.offset+plane.extent.dot(item.half)<-margin){
     if(!c.flags||table)return;
     item.clippedPane=true;break;
    }
  }
  // Cull the original bounds. A combined mesh becomes visible if any
  // member is visible. Emit it once at the first visible member.
  if(quality==Quality::Fast&&item.batch){
   if(item.batch->submitted)return;
   item.batch->submitted=true;
   visibleItems.push_back(item.batch);
  }else{
   item.depth=z;
   visibleItems.push_back(&item);
  }
 };
 auto scan=[&](Vec pos,float r,Item* item){
  Vec off=pos-cam.pos;float z=off.dot(cam.dir);
  if(z+r<3||fabsf(off.dot(cam.right))>z*tx+fx*r||fabsf(off.dot(cam.up))>z*ty+fy*r)return;
  if(!table&&r<3&&z>380)return;
  submit(*item,z);
 };
 if(table){for(auto* p:foreground)scan(p->head.pos,p->head.r,p);}
 else{
  const int level=cam.pos.x> -425||cam.pos.x< -1360?(cam.pos.z< -200?2:1):0;
  for(const auto& b:bounds[level])scan(b.pos,b.r,b.item);
 }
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
 bool packed=quality==Quality::Fast&&swatches.v;
#ifndef __vita__
 packed=packed&&packTable;
#endif
 bool useFocus=packed;
#ifndef __vita__
 useFocus=useFocus&&maskTable;
#endif
 const int focus=useFocus?swatches.selection(cam):-1;
 // The exact-stop lists already include a conservative frustum
 // and depth test for every material. A different lens, a move,
 // missing storage or a changed bank uses the regular camera path.
 const auto& view=focus>=0?swatches.order:visibleSet(cam,true);
 for(size_t i=0;i<view.size();i++){
  auto* item=view[i];
  const size_t slot=i;
  Chunk c=item->head;
  if(packed&&item->groupEnd){
   // Respect culling and material order. Never draw invisible triangles
   // just to extend a batch. All index ranges were validated at load.
   const u32 first=item->groupStart;
   u32 end=item->groupEnd;
   while(i+1<view.size()&&view[i+1]->groupStart==end)end=view[++i]->groupEnd;
   c.color=white;c.nv=swatches.nv;c.ni=end-first;
   const auto* ids=swatches.ind+first;
   // An occluder can come from another colour group. Shorten this
   // draw only when the complete uninterrupted set is present.
   bool complete=first==0&&end==swatches.ni;
#ifndef __vita__
   complete=complete&&maskTable;
#endif
   int viewID=complete?tableView::from(cam.pos):-1;
   if(focus>=0){
    const auto& range=swatches.focus[focus][slot];
    ids=range.ptr;c.ni=range.count;
    if(!c.ni)continue;
   }else if(viewID>=0&&swatches.visible[viewID].count){
    ids=swatches.visible[viewID].ptr;
    c.ni=swatches.visible[viewID].count;
   }
   gpu::geometry(swatches.lookup[clamp(look,0,4)],c,swatches.v,ids);
  }else{
   c.color=tableTint(c,look);
   const u16* indices=item->select(c,quality);
   if(focus>=0){
    const auto& range=swatches.focus[focus][slot];
    indices=range.ptr;c.ni=range.count;
    if(!c.ni)continue;
   }
   gpu::geometry(*item->t,c,item->v,indices);
  }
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
  // Static spots use the original floor's RGB and world UVs with the
  // polygonal falloff in alpha. The lamp on the player remains dynamic.
  if(world.quality!=Quality::Native&&bands!=0){
   const char* key=bands==16?"liteventPool":bands==24?"litrearPool":
       bands==9?"litfrontPool":bands==10&&inner==.27f?"litseatPool":nullptr;
   if(key){
    auto baked=world.mats.find(tag(key));
    if(baked!=world.mats.end()){
     float x=spot.x,y=spot.y;
     Vtx quad[]={{x-radius,y-radius,pos.z,0,0},{x+radius,y-radius,pos.z,1,0},
                 {x+radius,y+radius,pos.z,1,1},{x-radius,y+radius,pos.z,0,1}};
     static constexpr u16 indices[]={0,1,2,0,2,3};
     light[3]=strength;
     gpu::geometry(baked->second,{0,white,4,6,1,pos,radius},quad,indices,light);
     world.calls++;world.tris+=2;return;
    }
   }
  }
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
void World::draw(const Camera& cam,int paintings,int look,bool opening,u32 hints,u32 cold,int active,float pulse,int room){
 outlined.clear();u32 visible=0;
 if(!data)return;
 gpu::begin3D(cam);calls=tris=0;ordered.clear();
 // Keep event shots, authored doors and the unlit counter path on
 // their original lighting code. All other materials are immutable
 // until the arena is replaced. The key follows the three height zones.
 const int region=cam.pos.z>=0?0:cam.pos.z< -370?1:2;
 const int viewLight=active!=-2&&!opening&&look>=0&&look<=4?1+look+region*5:0;
 const float cameraY=min(-136.f,cam.pos.y);
 auto draw=[&](Item& item){
  Chunk c=item.head;
  // Split metals and the three seat passes require their exact source
  // index ranges. All other surfaces share the original vertices and UVs.
  const bool door=look==2&&item.metal&&quality!=Quality::Native&&!item.metalFirst[int(quality)];
  const bool precise=door||(opening&&(item.seat||item.rim));
  const u16* source=item.select(c,precise?Quality::Native:quality);
  const u32 total=c.ni;
  auto& cached=item.exposure;
  const bool reusable=viewLight&&!item.metal;
  if(reusable&&cached.key==viewLight&&(!cached.follows||cached.y==cameraY)){
   c.color=cached.tint;
   gpu::geometry(*item.t,c,item.v,source,cached.rgba);
   ++calls;tris+=total/3;
   return;
  }
  c.color=roomTint(c.color,look);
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
    const u16* indices=source;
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
    if(reusable){
     cached.key=viewLight;cached.tint=c.color;cached.y=cameraY;
     cached.follows=region==0&&!middle&&!boneLight&&q.y< -113&&q.y> -208&&fabsf(q.x)<370;
     memcpy(cached.rgba,light,sizeof(light));
    }
    if(c.ni)gpu::geometry(*item.t,c,item.v,indices,light);
    c.ni=total;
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
   }else gpu::geometry(*item.t,c,item.v,source);
   calls++;tris+=c.ni/3;
 };
 // The cabinet and stair doors never swing during exploration. Crossing
 // them switches rooms. Keep a wide margin for the frame and handles,
 // and leave all story, opening and transition cameras untouched.
 bool partition=quality==Quality::Fast&&!opening&&room>=0;
#ifndef __vita__
 partition=partition&&roomMask;
#endif
 const float side=.8660254f*cam.pos.x+.5f*cam.pos.y;
 const bool inside=partition&&room!=0&&side< -400;
 const bool outside=partition&&room==0&&side> -350;
 const float across=-.5f*cam.pos.x+.8660254f*cam.pos.y;
 auto occluded=[&](const Item& item){
  if(!((inside&&item.wallMin> -325)||(outside&&item.wallMax< -426)))return false;
  // A real opening exists between the bars on the cabinet door. Project
  // the complete object's bounds onto this wall, including the corners
  // of merged groups. Keep any part that can appear through the grille.
  const float d=-375.f-side;
  float a=d/(item.wallMin-side),b=d/(item.wallMax-side);
  auto overlaps=[&](float lo,float hi,float eye,float from,float to){
   return min((lo-eye)*a,(lo-eye)*b)<=to-eye&&max((hi-eye)*a,(hi-eye)*b)>=from-eye;
  };
  if(overlaps(item.crossMin,item.crossMax,across,-179.f,-114.f)&&
     overlaps(item.zMin,item.zMax,cam.pos.z,123.f,201.f))return false;
  return true;
 };
 // Here the non-interactive counter props share one exposure. Keep
 // the original submission order, cull tests and per-item lighting
 // when the eye passes the counter or the opening camera takes over.
 bool joinProps=quality==Quality::Fast&&viewLight&&room==0&&cam.pos.z>=0&&
    cam.pos.y>=-136.f&&swatches.untinted[look].handle;
#ifndef __vita__
 joinProps=joinProps&&packCabinet;
#endif
 const auto& view=visibleSet(cam,false);
 for(size_t i=0;i<view.size();++i){
  auto* candidate=view[i];
  if(occluded(*candidate))continue;
  Item& item=*candidate;
  Chunk& c=item.head;
  if(joinProps&&item.groupEnd){
   u32 first=item.groupStart,end=item.groupEnd;
   while(i+1<view.size()&&view[i+1]->groupStart==end&&!occluded(*view[i+1]))
    end=view[++i]->groupEnd;
   Chunk props=c;props.color=white;props.nv=swatches.nv;props.ni=end-first;
   float light[]={.89f*1.04f,.89f*.91f,.89f*1.035f,1.f};
   if(look==2){light[0]*=.81f;light[1]*=.71f;light[2]*=.74f;}
   gpu::geometry(swatches.untinted[look],props,swatches.v,swatches.ind+first,light);
   ++calls;tris+=props.ni/3;
   continue;
  }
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
  // The focus tint uses one material on the whole silhouette. In
  // performance mode the joined range saves a draw per extra light.
  auto highlight=[&](Item& item){
   auto c=item.head;c.flags=1;
   c.color=alpha(active==5?white:(cold&(1u<<active))?rgb(113,169,255):rgb(245,27,249),.123f+pulse*.052f);
   const u16* chosen=item.select(c,quality);
   gpu::geometry(*shapes[active].t,c,item.v,chosen);calls++;tris+=c.ni/3;
  };
  const bool single=quality==Quality::Fast&&active>=2&&active<23&&(visible&(1u<<active));
  for(auto* item:outlined){
   draw(*item);
   if(!single&&item->owner==active)highlight(*item);
  }
  if(single)highlight(shapes[active]);
  // Let the solid prop occlude its own outline. A small positive offset
  // in clip Z leaves thin rims at depth breaks (visor, joints and fingers)
  // without painting across a flat surface. The outline never writes Z.
  static constexpr float shifts[][2]={{-1,0},{1,0},{0,-1},{0,1},{-.71f,-.71f},{.71f,.71f},{-.71f,.71f},{.71f,-.71f}};
  // Without a focused object, three evenly spaced offsets cover the
  // distant silhouettes. Keep four for close-up interaction shots.
  static constexpr float thirds[][2]={{-.8660254f,-.5f},{.8660254f,-.5f},{0,1}};
  const bool lean=quality==Quality::Fast&&!single;
  for(int j=0;j<(lean?3:quality==Quality::Fast?4:8);j++){
   const float* shift=lean?thirds[j]:shifts[j];
   Camera shifted=cam;float radius=lean?2.16f:j<4?1.9f:4.7f;
   shifted.m[14]+=(j<4?.031f:.064f)*(575.f/cam.focal);
   for(int a=0;a<16;a+=4){
    shifted.m[a]+=cam.m[a+3]*shift[0]*radius*(2.f/W);
    shifted.m[a+1]+=cam.m[a+3]*shift[1]*radius*(2.f/H);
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
    const u16* chosen=shape.select(c,quality);
    gpu::geometry(*shape.t,c,shape.v,chosen);calls++;tris+=c.ni/3;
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
 // Avoid any change to the back-to-front order. Only consecutive
 // cutouts with identical material and lighting can share a submission.
 bool join=cabinet.vertices&&cabinet.used;
#ifndef __vita__
 join=join&&joinCabinet;
#endif
 alignas(4) u16 ids[Cabinet::maxIndices];
 Item* first=nullptr;
 u32 count=0;
 auto flush=[&]{
  if(!first)return;
  if(count==first->head.ni)draw(*first);
  else{
   Item batch=*first;
   batch.head.nv=cabinet.used;batch.head.ni=count;
   batch.v=cabinet.vertices;batch.ind=ids;
   batch.detail[0]={};batch.detail[1]={};
   draw(batch);
  }
  first=nullptr;count=0;
 };
 for(auto* part:ordered){
  if(part->clippedPane)continue;
  const auto& c=part->head;
  if(!join||part->panel<0||cabinet.pieces[part->panel].length!=c.ni||
     (quality!=Quality::Native&&part->detail[int(quality)].count)){
   flush();draw(*part);continue;
  }
  if(first&&(first->head.color!=c.color||c.ni>Cabinet::maxIndices-count))flush();
  if(!first)first=part;
  memcpy(ids+count,cabinet.pieces[part->panel].index,c.ni*sizeof(u16));
  count+=c.ni;
 }
 flush();
 gpu::end3D();
}
u32 utf(const char*&p){
 u32 c=(u8)*p++;if(c<128)return c;
 int n=c>=240?3:(c>=224?2:1);c&=(1u<<(6-n))-1;
 while(n--&&*p){if((*p&0xc0)!=0x80)return '?';c=c*64+(u8(*p++)&63);}
 return c;
}
bool Font::load(Bank& bank,const char* key){
 Bytes data;
 return bank.bytes(tag(key),data)&&loadData(data.data(),data.size());
}
bool Font::loadData(const u8* b,size_t bytes){
 if(!b||bytes<=16)return false;
 u32 count=get32(b);height=float(get32(b+4));int w=get32(b+8),h=get32(b+12);
 if(!count||count>12000||!height||w<=0||h<=0||w>2048||h>2048||16+count*18>=bytes)return false;
 bytes-=16+count*18;
 b+=16;glyph.reserve(count);
 for(u32 i=0;i<count;++i,b+=18){
  Glyph g;memcpy(&g,b+4,14);glyph.emplace(get32(b),g);
 }
 Bytes a(w*h);
 return glyph.count('?')!=0&&decompress(b,bytes,a.data(),a.size())&&
        gpu::createAlpha(atlas,a.data(),w,h);
}
float Font::width(const string&s,float sz)const{
 float result=0;
 for(auto p=s.c_str();*p;){
  auto it=glyph.find(utf(p));result+=it!=glyph.end()?it->second.advance:height;
 }
 return result*sz/height;
}
void Font::draw(const string&s,float centerX,float baseline,float sz,u32 c,int align,float maxw,float sx,float shear,float angle,float spacing,float halo){
 const Run run{&s,centerX,baseline,sz,maxw,sx,angle,halo};
 drawRuns(&run,1,c,align,shear,spacing);
}
// Store text and positioning values, not borrowed strings or mutable
// glyph pointers. The hash selects a candidate only. Full equality
// includes the atlas upload generation, advances and line boundaries.
namespace {
using Streams=gpu::DrawStreams;
constexpr unsigned pageBytes=64;
char labelText[Streams::labels*pageBytes]{};
struct TextShape{
 struct Row{float x,y,sz,width,sx,angle,halo;u32 bytes;};
 u32 atlas;int count,align;float shear,tracking;
 Row rows[4];
 bool make(const Tex& texture,const Font::Run* runs,int n,int anchor,float slant,float spacing,unsigned& index){
  if(!gpu::streams.base||!texture.generation||n<=0||n>4)return false;
  atlas=texture.generation;count=n;align=anchor;shear=slant;tracking=spacing;
  u32 h=atlas^u32(anchor),words=2166136261u;
  unsigned used=0,letters=0;
  for(int i=0;i<n;++i){
   const auto& r=runs[i];const auto& s=*r.text;
   if(s.size()>pageBytes*Streams::widePages-used)return false;
   rows[i]={r.centerX,r.baseline,r.sz,r.maxw,r.sx,r.angle,r.halo,u32(s.size())};
   used+=unsigned(s.size());
   unsigned points=0;
   for(unsigned char c:s){words=(words^c)*16777619u;points+=(c&0xc0)!=0x80;}
   letters+=points*(r.halo>0.f?4u:1u);
   h=(h^get32(&r.centerX))*16777619u;
   h=(h^get32(&r.baseline))*16777619u;
  }
  h^=words;h^=h>>16;h*=0x7feb352du;h^=h>>15;
  // Count code points only to select a pool. submit() still checks
  // the actual number of vertices, even for malformed UTF-8.
  index=used>pageBytes||letters>Streams::capacity/6?Streams::shortCount:
        ((h>>16)*Streams::shortCount)>>16;
  return true;
 }
 void save(const Font::Run* runs,unsigned slot)const{
  char* out=labelText+slot*pageBytes;
  for(int i=0;i<count;++i){
   memcpy(out,runs[i].text->data(),rows[i].bytes);
   out+=rows[i].bytes;
  }
 }
 bool matches(const TextShape& other,const Font::Run* runs,unsigned slot)const{
  if(atlas!=other.atlas||count!=other.count||align!=other.align||
     shear!=other.shear||tracking!=other.tracking)return false;
  static_assert(sizeof(Row)==32,"layout key has no padding");
  if(memcmp(rows,other.rows,count*sizeof(Row)))return false;
  const char* data=labelText+slot*pageBytes;
  for(int i=0;i<count;++i){
   if(memcmp(data,runs[i].text->data(),rows[i].bytes))return false;
   data+=rows[i].bytes;
  }
  return true;
 }
};
TextShape labels[gpu::DrawStreams::labels]{};
// A score and its glow use different geometry at the same origin. Check
// four neighbouring slots for an exact match, keeping the oldest unused
// page as a candidate. The existing submit guard still forbids changing
// anything already submitted this frame, including a previous GXM pass.
bool findShape(const TextShape& shape,const Font::Run* runs,unsigned& slot){
 const unsigned start=slot;
 const bool wide=start==Streams::shortCount;
 u32 oldest=0;
 for(unsigned offset=0;offset<(wide?Streams::wideCount:4u);++offset){
  const unsigned id=wide?start+offset*Streams::widePages:start^offset;
  const auto& page=gpu::streams.pages[id];
  if(!page.count){slot=id;return false;}
  if(shape.matches(labels[id],runs,id)){slot=id;return true;}
  const u32 age=gpu::streams.frame-page.frame;
  if(age>oldest){slot=id;oldest=age;}
 }
 return false;
}
}
void Font::drawRuns(const Run* runs,int count,u32 c,int align,float shear,float tracking){
 TextShape shape{};unsigned slot=0;
 bool remember=shape.make(atlas,runs,count,align,shear,tracking,slot);
 const int missingBefore=missing;
 const bool cached=remember&&findShape(shape,runs,slot);
#ifndef PGST_GXM_AUDIT
 if(cached&&gpu::streams.submit(atlas,slot,c))return;
#endif
 float u=1.f/atlas.w,v=1.f/atlas.h;
 Vtx buffer[96*6];int n=0;
 for(int row=0;row<count;++row){
  const auto& r=runs[row];
  const string& s=*r.text;
  const float centerX=r.centerX,baseline=r.baseline,sz=r.sz,maxw=r.maxw,sx=r.sx,angle=r.angle,halo=r.halo;
  float spacing=tracking;
  float shift=0,scale=sz/height;
  float sa=angle?sinf(angle):0.f,ca=angle?cosf(angle):1.f;
  if(align||maxw>0){
   float w=width(s,sz);
   if(spacing){
    int count=0;
    for(auto p=s.c_str();*p;){utf(p);++count;}
    w+=max(0,count-1)*spacing;
   }
   if(maxw>0&&w>maxw){scale*=maxw/w;spacing*=maxw/w;w=maxw;}
   if(align)shift=sx*(align==1?.5f*w:w);
  }
  // The four strokes of a projected number have the same atlas and tint.
  // Keep their original order and per-stroke pivot in a single stream.
  for(int i=0;i<(halo>0.f?4:1);++i){
   float offset=i<2?-halo:halo;
   float anchor=i%2?centerX:centerX+offset*sx;
   float x=anchor-shift,y=i%2?baseline+offset:baseline;
   for(auto p=s.c_str();*p;){
    u32 ch=utf(p);if(ch=='\n'||ch=='\r')continue;
    auto it=glyph.find(ch);
    if(it==glyph.end()){
     if(missing++<12)log("Missing glyph U+%04x, atlas %d",ch,int(height));
     it=glyph.find('?');
    }
    const auto&g=it->second;
    if(g.w&&g.h){
     if(n==96*6){gpu::glyphs(atlas,buffer,n,c);n=0;remember=false;}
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
  }
 }
 if(n){
#ifdef PGST_GXM_AUDIT
  if(cached&&gpu::streams.pages[slot].count){
   gpu::streams.verify(slot,buffer,n);
   if(gpu::streams.submit(atlas,slot,c))return;
  }
#endif
  if(remember&&missing==missingBefore&&gpu::streams.submit(atlas,slot,c,buffer,n)){
   labels[slot]=shape;shape.save(runs,slot);
  }else gpu::glyphs(atlas,buffer,n,c);
 }
}
bool Paint::setLanguage(Language language){
 if(language>=Language::Count)return false;
 Bank fonts;
 if(!fonts.open("fonts"))return false;
 // Build a replacement before retiring the current pair. The previous
 // frame has already ended. Never release a sampled atlas in a scene.
 string suffix=language==Language::Hans?string():fmt("-%02d",int(language));
 Font a,b;
 bool ok=a.load(fonts,("normal"+suffix).c_str())&&b.load(fonts,("title"+suffix).c_str());
 if(ok){
  if(body.atlas.handle||title.atlas.handle)gpu::wait();
  // Load the selected title with its fonts, before the first menu
  // frame. Do not warm the Chinese title unconditionally at boot.
  art.get(tag(titleArt(language)));
  a.missing=body.missing;b.missing=title.missing;
  std::swap(body,a);std::swap(title,b);
 }
 gpu::destroy(a.atlas);gpu::destroy(b.atlas);
 return ok;
}
bool Paint::init(Language language){
 Bank fonts;
 if(!art.init()||!movies.open("movie")||!fonts.open("fonts"))return false;
 if(!setLanguage(language)||!score.load(fonts,"score")||!price.load(fonts,"price"))return false;
 Movie::prepareShared(tag(introMovie(language)));
 gpu::prepareLens(world.quality);
 // Prime both streams before the first interactive screen.
 if(!overlay.prime(movies,tag(introMovie(language)))||
    !actor.prime(movies,tag("T_FAM_STANDBY_A_TYPEC_07")))return false;
#ifdef __vita__
 actor.preparePoses();
#endif
 return true;
}
void Paint::close(){
 gpu::captureLayer=nullptr;cachedScene=nullptr;pendingTable=deferred=false;
 gpu::wait();actor.close();overlay.close();Movie::releaseShared();art.close();movies.close();world.close();
 gpu::destroy(body.atlas);gpu::destroy(title.atlas);gpu::destroy(score.atlas);gpu::destroy(price.atlas);
}
void Paint::begin(gpu::Lens mode,bool tableBackdrop,bool blackBase,bool keep){
 storeTable=keep;
 art.trim();
 pendingTable=mode==gpu::Lens::Scene;
 // The table is always the first operation in drawBattle. No display
 // surface, temporary vertices or driver references exist while recording.
 deferred=pendingTable&&tableBackdrop&&allowReuse&&world.data;
 if(!deferred){cachedScene=nullptr;gpu::begin(mode,blackBase);}
}
void Paint::startHandWindow(const gpu::Quad* film){
 // A missing frame, different resource, translucent edge, or diagnostic
 // full redraw always takes the ordinary uncropped path.
 if(!allowReuse)return;
 if(film){
  const auto& q=*film;
  if(!q.texture.handle||!q.texture.generation||!Tex::scissor(q.texture.handBorder)||q.color!=white||
     q.x||q.y||q.w!=W||q.h!=H||q.angle||q.sx!=.49f||q.sy!=.49f||
     q.sw!=768-.98f||q.sh!=432-.98f)return;
 }else{
  auto* frame=art.get(tag("cutin"));
  if(!frame||!frame->handBorder)return;
 }
 handInset=film?film->texture.handBorder:Tex::border;
 if(!deferred)gpu::handWindow(true,handInset);
}
void Paint::endHandWindow(){
 if(handInset){gpu::handWindow(false);handInset=0;}
}
void Paint::wicks(const Camera& camera,float time,bool effects,int look){
 if(deferred){
  recording.wickAt=int(recording.images.size());
  recording.wickTime=time;recording.wickGlow=effects;
  return;
 }
 // Centres of the three wax cylinders in each SM_Candle1 group in Prop.
 constexpr Vec wick[]={{-104,-148.5f,128.2f},{-100,-150,124.4f},{-100,-146,120.4f},
                       {67.45f,-129.8f,128.1f},{70.5f,-127.3f,124.3f},{66.4f,-125.9f,120.3f}};
 gpu::begin3D(camera);
 for(int i=0;i<6;i++){
  float x,y,z;
  if(!camera.project(wick[i],x,y,z)||x< -32||x>992||y<0||y>690)continue;
  float side=i%3==0?22.f:i%3==1?16.f:13.f;
  if(effects){
   float glow=look==2?4.f:look==1?1.8f:1.f;
   upright("soft",camera,wick[i]+Vec{0,0,3.8f},side*.87f,side,alpha(pink,glow*(.08f+.024f*sinf(time*9+i*2))));
  }
  upright(flips::FIRE_A_TYPEA_LOOP.at(time+i*.24f,true),camera,wick[i]+Vec{0,0,side*.44f},side,side);
 }
 gpu::end3D();
}
void Paint::table(const Camera& cam,int paintings,int look,World::Shot shot){
 if(!deferred){world.drawTable(cam,paintings,look,shot);return;}
 recording.view=cam;recording.paintings=paintings;recording.look=look;
 recording.shot=shot;recording.quality=world.quality;recording.inset=handInset;
 recording.wickAt=-1;recording.wickTime=0;recording.wickGlow=false;recording.panel={};
 recording.images.clear();gpu::captureLayer=&recording.images;
}
static bool sparseDraw(Tex&,u32,float,float,float,float,u32);
// During a transfer the actor uses the other stream. Capture the actual
// overlay quad first. If anything could expose the table, draw normally
// with this already uploaded frame. A missing image never hides the room.
bool Paint::coverTable(const char* filmName,float at){
 if(!allowReuse||gpu::captureLayer||(pendingTable&&!deferred)||overlay.grade||overlay.bottom!=H)return false;
 recording.images.clear();
 gpu::captureLayer=&recording.images;
 film(filmName,at);
 gpu::captureLayer=nullptr;
 if(recording.images.size()!=1||!overlay.opaqueFrame||overlay.partial||overlay.compact)return false;
 auto& q=recording.images.front();
 // The film is sampled at pixel centres inset from each edge. There
 // must be a complete opaque rectangle under the bilinear footprint.
 if(!q.texture.handle||!q.texture.generation||q.film||q.coverage||q.color!=white||
    q.x!=0||q.y!=0||q.w!=W||q.h!=H||q.angle!=0||
    q.sx!=.49f||q.sy!=.49f||q.sw!=overlay.head.w-.98f||q.sh!=overlay.head.h-.98f||
    overlay.head.w!=768||overlay.head.h!=432)return false;
 if(deferred){
  pendingTable=deferred=false;cachedScene=nullptr;
  gpu::begin(gpu::Lens::None);
 }
 world.calls=world.tris=0;
 gpu::submitQuad(q.texture,q.x,q.y,q.w,q.h,q.color,q.angle,q.sx,q.sy,q.sw,q.sh);
 return true;
}
bool Paint::finishTable(void (*foreground)(void*),void* owner){
 if(!pendingTable)return false;
 bool drawn=false;
 pendingTable=false;
 Tex* t=nullptr;
 if(deferred){
  deferred=false;
  bool complete=gpu::captureLayer==&recording.images;
  gpu::captureLayer=nullptr;
  if(complete&&cachedScene&&cachedScene->handle&&recording.canUse(previous)){
   ++reuseCount;world.calls=world.tris=0;drawn=foreground!=nullptr;
   // The original target finished before the previous scanout. This
   // branch only reads that texture, then draws a fresh interface.
   gpu::begin(gpu::Lens::None,false,cachedScene);t=cachedScene;
  }else{
   gpu::begin(storeTable?gpu::Lens::Scene:gpu::Lens::None);
   if(handInset)gpu::handWindow(true,handInset);
   if(complete){
    world.drawTable(recording.view,recording.paintings,recording.look,recording.shot);
    for(int i=0;i<=int(recording.images.size());i++){
     if(i==recording.wickAt)wicks(recording.view,recording.wickTime,recording.wickGlow,recording.look);
     if(i<int(recording.images.size())){
      auto& q=recording.images[i];
      if(q.film){Movie::drawFilmPieces(q);continue;}
      if(q.coverage&&sparseDraw(q.texture,q.coverage,q.x,q.y,q.w,q.h,q.color))continue;
      gpu::submitQuad(q.texture,q.x,q.y,q.w,q.h,q.color,q.angle,q.sx,q.sy,q.sw,q.sh);
     }
    }
    // The complete table is live now, with the original depth and
    // clip state. Never retain the callback or the game pointer.
    if(foreground){foreground(owner);drawn=true;}
   }
   if(storeTable){
    if(handInset)gpu::handWindow(false);
    t=gpu::resolveLens(true);
   }
   cachedScene=complete?t:nullptr;
   if(cachedScene)std::swap(previous,recording);
  }
  if(handInset&&!gpu::inset)gpu::handWindow(true,handInset);
 }else t=gpu::resolveLens(true);
 if(!t)return drawn;
#ifdef __vita__
 gpu::quad(*t,0,0,W,H,white,0,0,0,t->w,t->h);
#else
 gpu::quad(*t,0,0,W,H,white,0,0,t->h,t->w,-t->h);
#endif
 return drawn;
}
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
// A corner behind the camera may still have a visible edge. Only
// reject the quad when all four corners lie past the same clip plane.
static bool clippedQuad(const Camera& c,const Vtx (&v)[4]){
 const float* m=c.m;
 int common=15;
 for(const auto& p:v){
  const float w=m[3]*p.x+m[7]*p.y+m[11]*p.z+m[15]+.25f;
  const float x=m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12];
  const float y=m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13];
  common&=(x>w?1:0)|(-x>w?2:0)|(y>w?4:0)|(-y>w?8:0);
  if(!common)return false;
 }
 return true;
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
 if(world.quality==Quality::Fast&&clippedQuad(cam,v))return;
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
void Paint::upright(SpriteKey key,const Camera&cam,Vec m,float w,float h,u32 tint){
 if(!(tint>>24))return;
 const u32 id=key.id;
 // The performance camera always samples the full standing portrait.
 Tex*t=art.get(id);if(!t)return;
 Vec left=m-cam.right*(w*.5f),right=m+cam.right*(w*.5f);
 float lo=m.z-h*.5f,hi=lo+h;
 const Vtx points[]={{left.x,left.y,lo,0,1},{left.x,left.y,hi,0,0},{right.x,right.y,hi,1,0},{right.x,right.y,lo,1,1}};
 constexpr u16 indices[]={0,1,2,0,2,3};
 if(world.quality==Quality::Fast&&clippedQuad(cam,points))return;
 if(id==tag("stand1")&&cam.pos.y< -150.f){
  float k=ease((-150.f-cam.pos.y)/120.f);
  float reflection[4]={1+.19f*k,1+.145f*k,1+.18f*k,1.f};
  gpu::geometry(*t,{0,tint,4,6,1,m,h},points,indices,reflection);
 }else gpu::geometry(*t,{0,tint,4,6,1,m,h},points,indices);
}
// A single stream of non-overlapping rectangles leaves transparent
// interiors untouched. The two-texel guard also covers bilinear edges.
static bool sparseDraw(Tex& tex,u32 id,float x,float y,float w,float h,u32 tint){
 if(tex.w*tex.h<50000)return false;
 // Keep small glows on the four-vertex path. At large sizes the
 // transparent corners cover thousands of bilinear samples.
 if((id==tag("soft")||id==tag("shadow"))&&fabsf(w*h)<32000.f)return false;
 auto it=std::lower_bound(std::begin(sparseImages),std::end(sparseImages),id,
    [](const DrawCoverage& img,u32 k){return img.key<k;});
 if(it==std::end(sparseImages)||it->key!=id||it->w!=tex.w||it->h!=tex.h||it->n>20)return false;
 unsigned slot=gpu::DrawStreams::slots;
 if(x==0&&y==0&&w==W&&h==H){
  constexpr u32 masks[]={tag("focusEdge"),tag("vignette"),tag("stageEdge0"),tag("stageEdge1"),tag("stageEdge2"),tag("stageEdge3"),
                         tag("lookEdge"),tag("pcDrunkShade"),tag("lookScreen"),tag("tableEdge"),tag("cutin")};
  static_assert(gpu::DrawStreams::labels+std::size(masks)==gpu::DrawStreams::films);
  for(unsigned j=0;j<std::size(masks);++j)if(id==masks[j]){
   slot=gpu::DrawStreams::labels+j;
#ifndef PGST_GXM_AUDIT
   if(gpu::streams.submit(tex,slot,tint))return true;
#endif
   break;
  }
 }
 Vtx pts[20*6];
 int n=0;
 if(it->grid&&(x!=0||y!=0||w!=W||h!=H))return false;
 const float iw=1.f/(it->grid?it->grid:tex.w),ih=1.f/(it->grid?it->grid:tex.h);
 for(int i=0;i<it->n;i++){
  const auto& src=sparseSpans[it->begin+i];
  float l=src.x*iw,r=src.end*iw,t=src.y*ih,b=src.bottom*ih;
  float x0=x+w*l,x1=x+w*r,y0=y+h*t,y1=y+h*b;
  if(max(x0,x1)<=0||min(x0,x1)>=W||max(y0,y1)<=0||min(y0,y1)>=H)continue;
  pts[n]={x0,y0,.5f,l,t};pts[n+1]={x1,y0,.5f,r,t};pts[n+2]={x0,y1,.5f,l,b};
  pts[n+3]=pts[n+2];pts[n+4]=pts[n+1];pts[n+5]={x1,y1,.5f,r,b};
  n+=6;
 }
 if(n){
#ifdef PGST_GXM_AUDIT
  if(slot<gpu::DrawStreams::slots&&gpu::streams.pages[slot].count){
   gpu::streams.verify(slot,pts,n);
   if(gpu::streams.submit(tex,slot,tint))return true;
  }
#endif
  if(slot<gpu::DrawStreams::slots&&gpu::streams.submit(tex,slot,tint,pts,n))return true;
#ifndef __vita__
  gpu::measureSpans(pts,n);
#endif
  gpu::glyphs(tex,pts,n,tint);
 }
 return true;
}
void Paint::drawTableEdge(){
 auto& tex=art.tableEdge;
 // Only a verified source and the native full-panel projection may
 // omit the transparent centre. Keep the same mask on deferred draws.
 if(art.edgeCoverage){
  constexpr u32 id=tag("tableEdge");
  if(gpu::captureLayer){
   gpu::captureLayer->push_back({tex,white,0,0,W,H,0,0,0,float(tex.w),float(tex.h),id});
   return;
  }
  if(sparseDraw(tex,id,0,0,W,H,white))return;
 }
 gpu::quad(tex,0,0,W,H,white,0,0,0,tex.w,tex.h);
}
void Paint::img(SpriteKey k,float x,float y,float w,float h,u32 c,float angle){
 if(!(c>>24))return;
 const u32 id=k.id;
 auto*t=art.get(id);if(!t)return;
 if(world.quality!=Quality::Native&&angle==0&&!t->trim&&t->w*t->h>=50000){
  // The tinted screen mask has transparent holes. Keep its exact span
  // boundaries when recording and replaying a table in a new scene.
  if(gpu::captureLayer){
   gpu::captureLayer->push_back({*t,c,x,y,w,h,angle,0,0,float(t->w),float(t->h),id});
   return;
  }
  if(sparseDraw(*t,id,x,y,w,h,c))return;
 }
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
void Paint::stamps(const char* key,const Stamp* marks,int count,u32 tint){
 if(!(tint>>24))return;
 const float top=gpu::inset?Tex::border-1.f:-1.f;
 int high=0;
 while(high<count&&marks[high].y+marks[high].h*.5f<top)++high;
 if(high==count)return;
 bool batch=count>1&&count<=4;
 for(int i=0;i<count;++i)if(marks[i].w*marks[i].h>=32000.f)batch=false;
 auto* t=batch?art.get(tag(key)):nullptr;
 if(!t||t->trim){
  for(int i=0;i<count;++i){
   const auto& m=marks[i];
   if(m.w)center(key,m.x,m.y,m.w,m.h,tint);
   else pic(key,m.x,m.y,m.h,tint);
  }
  return;
 }
 Vtx verts[24];
 for(int i=0;i<count;++i){
  auto& m=marks[i];Vtx* v=verts+6*i;
  const float w=m.w?m.w:t->w*m.h/t->h;
  const float x=m.x-w*.5f,y=m.y-m.h*.5f;
#ifdef __vita__
  // Use exactly the scale rounding and strip diagonal of submitQuad.
  const float x1=x+t->w*(w/t->w),y1=y+t->h*(m.h/t->h);
#else
  const float x1=x+w,y1=y+m.h;
#endif
  v[0]={x,y,.5f,0,0};v[1]={x1,y,.5f,1,0};v[2]={x,y1,.5f,0,1};
  v[3]=v[2];v[4]=v[1];v[5]={x1,y1,.5f,1,1};
 }
#ifndef __vita__
 gpu::measureSpans(verts,count*6);
#endif
 gpu::glyphs(*t,verts,count*6,tint);
}
void Paint::center(SpriteKey k,float x,float y,float w,float h,u32 c,float angle){img(k,x-w*.5f,y-h*.5f,w,h,c,angle);}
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
void Paint::pic(SpriteKey k,float cx,float cy,float h,u32 c,float angle,float sx){
 if(!(c>>24))return;
 auto*t=art.get(k.id);if(!t)return;
 float w=t->w*h/t->h*sx;
 gpu::quad(*t,cx-w*.5f,cy-h*.5f,w,h,c,angle,0,0,float(t->w),float(t->h));
}
void Paint::text(const string& s,float x,float y,float sz,u32 c,int align,float maxw,bool serif){
 if(c>>24)(serif?title:body).draw(s,x,y,sz,c,align,maxw);
}
// Measure complete words before revealing a typewriter prefix. Thai
// graphemes are already packed as single cells by the font generator.
Font::Block Font::layout(const string& s,float sz,float w,int limit)const{
 Block out{};
 limit=clamp(limit,1,20);out.size=sz;
 const char* text=s.c_str();if(!*text||w<=0||sz<=0)return out;
 const float smallest=min(11.5f,sz);
 bool join=false;
 for(;;){
  out.count=0;out.width=0;
  const char *start=text,*p=text,*space=nullptr;
  float used=0,atSpace=0;
  auto emit=[&](const char* q,float width){
   auto& row=out.rows[out.count++];
   row.start=size_t(start-text);row.end=size_t(q-text);
   out.width=max(out.width,min(width,w));
  };
  while(*p&&out.count<limit){
   const char*q=p;u32 ch=utf(p);
   if(ch=='\n'&&!join){emit(q,used);start=p;used=0;space=nullptr;continue;}
   if(ch=='\n')continue;
   auto it=glyph.find(ch);
   float cw=it==glyph.end()?out.size:it->second.advance*out.size/height;
   const bool punctuation=ch==0x3002||ch==0x3001||ch==0xff0c||ch==0xff01||ch==0xff1f||ch==0x201d||
      ch==0xff09||ch==0x2026||ch==0x300d||ch==0x300f||ch=='.'||ch==','||ch=='!'||ch=='?'||ch==')';
   if(ch==' '){space=q;atSpace=used;}
   if(used+cw>w&&q>start&&(!punctuation||used+cw>w+out.size*.95f)){
    // Wrap Latin, Cyrillic and Korean at a space. Long unspaced runs
    // and CJK paragraphs may wrap between complete characters.
    if(space&&space>start&&atSpace>=w*.45f){
     emit(space,atSpace);p=space+1;while(*p==' ')++p;
    }else{
     emit(q,used);if(ch!=' ')p=q;
    }
    start=p;used=0;space=nullptr;continue;
   }
   used+=cw;
  }
  if(out.count<limit&&p>start)emit(p,used);
  if(!*p){
   if(out.count)out.rows[out.count-1].end=s.size();
   return out;
  }
  if(out.size>smallest){out.size=max(smallest,out.size*.92f);continue;}
  if(!join&&s.find('\n')!=string::npos){join=true;out.size=sz;continue;}
  // Very short widgets still show the full final line with a width cap.
  out.rows[limit-1].end=s.size();out.width=w;out.condensed=true;
  return out;
 }
}
int Font::drawBlock(const string& s,const Block& block,float x,float y,float w,u32 c,int align,float step,float shear,size_t visible){
 int lines=0;
 for(;lines<block.count;lines++){
  const auto& row=block.rows[lines];
  if(row.start>=visible)break;
  size_t end=min(row.end,visible);
  if(!(c>>24)||end<=row.start)continue;
  const bool full=row.start==0&&end==s.size();
  if(!full)visibleLine.assign(s,row.start,end-row.start);
  draw(full?s:visibleLine,x,y+lines*step,block.size,c,align,w,1,shear);
 }
 return lines;
}
int Paint::paragraph(const string&s,float x,float y,float sz,float w,int limit,u32 c,int align,float leading,float shear,const string* complete){
 const string& full=complete?*complete:s;
 auto block=body.layout(full,sz,w,limit);
 if(!(c>>24))return block.count;
 return body.drawBlock(full,block,x,y,w,c,align,block.size*leading,shear,s.size());
}
}

