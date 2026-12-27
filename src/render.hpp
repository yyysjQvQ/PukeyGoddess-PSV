#pragma once
#include "gpu.hpp"
#include "device.hpp"
#include <unordered_map>
namespace pg {
struct Art {
 static constexpr int victoryLight=8,secondTableLight=9,sleeveLight=12;
 struct Sprite{
  Tex t;u32 last=0;
  // Retain already-decoded printed cards for the short dissolve. Never
  // read pixels back from in-flight or uncached GPU memory.
  vector<u32> card;
  void keepCard(u32 id,const Bytes& rgba);
 };
 static constexpr int cardW=156,cardH=276,burnW=176,burnH=296;
 struct BurnTarget{Tex t;u32 generation=0,frame=0;int tick=-1;};
 vector<BurnTarget> burnTargets;
 Bytes burnField;
 vector<u32> burnPixels;
 void prepareFire(const u8* noise);
 Tex* burnCard(u32 id,float progress);
 Tex* dimCard(u32 id,bool needsDrink);
 Bank bank;
 std::unordered_map<u32,Bytes> retained;
 u32 effectBytes=0;
 Bytes packed,pixels;
 Tex tableEdge,trickShade;
 void prepareEdge();
 u8 fire[12][16]{};
 std::unordered_map<u32,Sprite> images;
 // Rehash preserves references to unordered_map elements. Invalidate
 // the small direct lookup table before any node can be erased.
 struct Recent{Sprite* sprite=nullptr;u32 id=0;int light=0;};
 Recent recent[256]{};
 void forget(){for(auto& h:recent)h.sprite=nullptr;}
 void releaseImages();
#if !defined(__vita__) || defined(PGST_GXM_AUDIT) || defined(PGST_STRESS)
 u32 lookups=0,hits=0;
#endif
 int missing=0,grade=0;u32 frame=0,bytes=0,peak=0;
 void* worker=nullptr;u32 failed=0,prepared=0;
 u32 foregroundLoads=0,resultLoads=0;
#ifdef PGST_PREFETCH_TEST
 vector<u32> blocking,shown;
#endif
 bool init();void releaseWorker();void update();bool prepare(u32 id,int look=0);
 bool anticipate(u32 id,int look=0);
 // Independent variants of an existing brush share compressed bytes only.
 enum class Variant { Normal=0,GlassGlint=7,GlassValue=10,TrickShade=13 };
 Tex *get(u32 id,Variant variant=Variant::Normal);
 size_t warmPos=0;
 void warm(bool play);void stage();
 void trim();void close();
};
struct Font{
 struct Glyph{u16 x,y,w,h;int16_t ox,oy;u16 advance;}; 
 std::unordered_map<u32,Glyph> glyph;
 Tex atlas;float height=0;int missing=0;
 struct Block{
  struct Row{size_t start,end;};
  Row rows[20];int count;float size,width;bool condensed;
 };
 Block layout(const string&,float sz,float width,int limit)const;
 int drawBlock(const string&,const Block&,float x,float y,float w,u32 c,int align,float step,float shear,size_t visible);
 bool load(Bank&,const char*);
 float width(const string& s,float sz)const;
 void draw(const string& s,float x,float y,float sz,u32 c,int align,float maxw,float sx=1.f,float shear=0.f,float angle=0.f,float spacing=0.f,float halo=0.f);
 // Adjacent labels sharing this atlas and tint can share one vertex
 // stream. Text is borrowed only for the duration of drawRuns.
 struct Run{const string* text;float centerX,baseline,sz,maxw,sx,angle,halo=0;};
 void drawRuns(const Run* runs,int count,u32 c,int align=1,float shear=0,float tracking=0);
};
struct World{
 Quality quality=Quality::Native;
 struct IndexSet{const u16* ptr=nullptr;u32 count=0;};
 struct Item{
  Chunk head;Vtx*v;u16*ind;Tex*t;float depth;int owner=0;u32 seat=0,rim=0,metal=0;bool metalFirst[2]{},clippedPane=false;Vec center,half;
  // Static exposure is independent of camera orientation. Only the
  // back shelf also depends on the distance from the bar.
  struct Exposure {
   int key=0;u32 tint=0;
   float y=0,rgba[4]{};
   bool follows=false;
  } exposure;
  IndexSet detail[2];Item* batch=nullptr;bool submitted=false;
  u32 groupStart=0,groupEnd=0;
  float wallMin=-1e6f,wallMax=1e6f;
  float crossMin=0,crossMax=0,zMin=0,zMax=0;
  const u16* select(Chunk& c,Quality q)const{
   if(q!=Quality::Native&&detail[int(q)].count){c.ni=detail[int(q)].count;return detail[int(q)].ptr;}
   return ind;
  }
 };
 struct RimPoint{Vec pos,normal;};
 struct CompactRim{
  vector<u16> ids,indices;
  vector<RimPoint> points;
  const u16* mapped=nullptr;
 };
 static constexpr u32 rimStorage=96*1024;
 bool rimReserved=false;
 CompactRim rims[23][2];
 bool bindDetail(const u8* ptr,u32 length);
 u32 baseBytes=0;
 Item shapes[23]{};vector<Item*> outlined;
 void outlineData(u8* ptr);
 Tex rim;vector<Vtx> rimVertices;vector<Vec> rimPositions[23];
 void drawRim(const Camera& cam,int spot,int tone,float amount);
 struct Plane{Vtx v[4];u16 ind[6];};
 Plane* planes=nullptr;
 Vtx* boardVertices=nullptr;u16* boardIndices=nullptr;
 Tex *counter=nullptr,*reveal=nullptr;
 Tex *counterLook[4]{},*revealLook[4]{};
 Tex *shelf[4]{},*shelfPatch[4]{},*softShelf[4]{},*softPatch[4]{};
 enum class Shot {Base,Hand,Glass,Toast,Result};
 vector<Item*> foreground,visibleItems;
 float viewMatrix[16]{};
 bool viewValid=false,viewTable=false;
 Quality viewQuality=Quality::Native;
#ifndef __vita__
 bool roomMask=true,packTable=true,maskTable=true;
#endif
 struct TablePack{
  static constexpr u32 slots=32,vertexLimit=6144,indexLimit=12288;
  static constexpr u32 bytes=vertexLimit*sizeof(Vtx)+indexLimit*sizeof(u16);
  static constexpr u32 views=2,perView=6144;
  u32 ni=0;IndexSet visible[views]{};
  bool reserved=false;
  Vtx* v=nullptr;u16* ind=nullptr;u32 nv=0;
  Tex lookup[5]{};
 } swatches;
 void prepareTable(u8* buffer);
 vector<Item> batches;
 const vector<Item*>& visibleSet(const Camera& cam,bool table);
 static bool onCounter(const Chunk& c){
  const Vec& v=c.pos;
  return fabsf(v.x)<170&&v.y>=-177&&v.y<=-107&&
    ((v.z>=115&&v.z<160)||(v.z>=52&&v.z<64&&fabsf(v.x)<1));
 }
 void drawTable(const Camera&,int paintings,int look,Shot shot=Shot::Base);
 bool triedLook[4]{};
 void* stageJob=nullptr;bool staged=false;
 // A partially read room is never visible to traversal or rendering.
 FileReader geometryFile;
 void* geometryData=nullptr;u32 geometryHeader[2]{},geometrySize=0,geometryRead=0;
 bool withOutlines=false,geometryFallback=false;
 bool materialsReady=false,outlinesReady=false;
 u32 scannedItems=0,scannedBytes=0;
 bool bindGeometry(u32 limit);
 bool readGeometry(u32 limit);void cancelGeometry();
 void stage();void endStage();
 void* lookWorker=nullptr;int preload=0,uploaded=0;
 void pumpLooks(int prefer);
 void warmLook(int look);
 void drawCounter(const Camera&,int paintings,int look);
 std::unordered_map<u32,Tex> mats;
 vector<Item> items;vector<Item*> ordered;
 // Floor and basement sets keep source order. The all-height list is
 // used on the stairs. All three contain only hot sphere data.
 struct Ball {Vec pos;float r;Item* item;};
 vector<Ball> bounds[3];
 void* data=nullptr;float mb=0;int calls=0,tris=0;
 bool load();void draw(const Camera&,int paintings=3,int look=0,bool opening=false,u32 hints=0,u32 cold=0,int active=-2,float pulse=0,int room=-1);
 void close();
};
struct Movie{
 struct Header{u16 w,h;u32 rate,count,keyed;};
 struct Frame{u32 offset,jpeg,mask;u16 x,y,w,h;};
 Header head{};vector<Frame> entries;
 Tex buffers[3];Bytes compressed,rgba,a,cache;
 // The shared preloader publishes immutable pixels. Each view is
 // valid until both streams and their workers have been closed.
 struct Pixels{
  const u8* p=nullptr;size_t bytes=0;
  const u8* data()const{return p;}
  size_t size()const{return bytes;}
  bool operator!=(const Bytes& v)const{return bytes!=v.size()||(bytes&&memcmp(p,v.data(),bytes));}
 };
 Pixels shared{};
 Pixels rawPixels()const{return shared.p?shared:Pixels{rgba.data(),rgba.size()};}
 Pixels uploadSource()const{return loadedGrade?Pixels{a.data(),a.size()}:rawPixels();}
 u32 clip=0,base=0,size=0,previous=0xffffffff;
 int buf=0,index=-1;
 // Transparent action spans still skip empty corners without reducing
 // the number of samples in any moving hand, prop, face or mouth.
 bool compact=false,preferSmall=false,partial=false;
 bool reduced(const Frame&)const{return compact&&!head.keyed;}
 float bottom=H;
 int hits=0,syncs=0,prepared=0,grade=0,loadedGrade=-1;
#ifdef __vita__
 int gradedAhead=0,gradedHere=0;
 // The common six-picture loops can outlive the three streaming
 // buffers. Slots belong to the renderer. The decoder sees only a hint
 // to skip a redundant lighting pass, never a GPU pointer.
 struct Pose{
  Tex tex;
  u32 position=0,clip=0,age=0,frame=0;
  int light=0,w=0,h=0;
  bool submitted=false;
 };
 Pose poses[8]{};
 Pose* visible=nullptr;
 u32 poseTime=0;
 bool repeated=false;
 void preparePoses();
 int findPose(u32 pos,const Frame& f,int light)const;
 Pose* nextPose();
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
 u32 reuses=0,writes=0,avoided=0,linked=0,trimUploads=0;
 u64 trimSaved=0;
#endif
#endif
 static float duration(Bank&,u32 id);
 static void prepareShared();
 static void releaseShared();
 void* decoder=nullptr;
 bool open(Bank&bank,u32 id,bool small=false);
 bool prime(Bank&bank,u32 id,u32 startFrame=0,int nextGrade=-1,bool actionPrime=false,bool small=false);
 float length()const{return head.rate?1000.f*head.count/head.rate:0;}
 void play(Bank&bank,u32 id,float sec,bool loop,float x,float y,float w,float h,u32 tint=white,float angle=0,bool trim=false);
 void close();
};
struct Paint {
 Art art;Font body,title,score,price;
 Bank movies;World world;
 Movie actor,overlay;
 int missing=0;
 bool init(Language language=Language::Hans);bool setLanguage(Language language);void close();void begin(gpu::Lens mode=gpu::Lens::None,bool tableBackdrop=false,bool blackBase=false,bool keep=true);void finish();
 bool pendingTable=false,allowReuse=true;
 unsigned reuseCount=0;
 struct Backdrop {
  Camera view{};
  int paintings=0,look=0;
  World::Shot shot{};
  Quality quality{};
  vector<gpu::Quad> images;
  int wickAt=-1;float wickTime=0;bool wickGlow=false;
  bool operator==(const Backdrop& b)const{
   // Camera::set derives all frustum and projection fields from these.
   const auto& a=view;const auto& c=b.view;
   return wickAt==b.wickAt&&wickTime==b.wickTime&&wickGlow==b.wickGlow&&
    shot==b.shot&&quality==b.quality&&paintings==b.paintings&&look==b.look&&
    a.pos.x==c.pos.x&&a.pos.y==c.pos.y&&a.pos.z==c.pos.z&&a.yaw==c.yaw&&
    a.pitch==c.pitch&&a.fov==c.fov&&images==b.images;
  }
 } recording,previous;
 bool deferred=false,storeTable=false;
 Tex* cachedScene=nullptr;

 void table(const Camera& cam,int paintings,int look,World::Shot shot);
 void wicks(const Camera& cam,float time,bool effects,int look);
 void finishTable();
 void compose(float push);
 void celBack(const string& name,float x,float y,float width,float height,float edge,u32 tint=white);
 void note(const string& key,Vec middle,float yaw);
 void behindTable(const string& back,float x,float y,float width,float height,float edge,u32 tint=white);
 void paired(const string& back,const string& front,float x,float y,float width,float height,float edge,u32 tint=white);
 void floorGlow(Vec middle,float radius,u32 tint,bool cone,const Camera& cam);
 void upright(const string& key,const Camera& cam,Vec middle,float w,float h,u32 tint=white);
 void rect(float x,float y,float w,float h,u32 c){if(w>0&&h>0&&(c>>24))gpu::rect(x,y,w,h,c);}
 void img(const string& key,float x,float y,float w,float h,u32 c=white,float angle=0);
 void center(const string& key,float x,float y,float w,float h,u32 c=white,float angle=0);
 void pic(const string& key,float cx,float cy,float h,u32 c=white,float angle=0,float sx=1.f);
 void warmSpirit(int kind,float age);
 void spirit(int kind,float age,float x,float y,float side,float opacity=1,bool mirror=true);
 void text(const string& s,float x,float y,float sz,u32 c=paper,int align=0,float maxw=0,bool serif=false);
 int paragraph(const string& s,float x,float y,float sz,float w,int limit,u32 c=paper,int align=0,float leading=1.35f,float shear=0.f,const string* complete=nullptr);
 void film(const string& k,float t,bool loop=false,u32 c=white){overlay.play(movies,tag(k),t,loop,0,0,W,H,c,0,world.quality==Quality::Fast);}
 void fam(const string& k,float t,float x,float y,float w,float h,bool loop=true,u32 c=white){actor.play(movies,tag(k),t,loop,x,y,w,h,c);}
};
u32 utf(const char*& p);
bool unpackTex(Bank&,u32,Tex&,Bytes&,Bytes&,bool=false,int=0);
void applyActorLUT(u8* rgba,int count,int stage,const u8* source=nullptr);
}
