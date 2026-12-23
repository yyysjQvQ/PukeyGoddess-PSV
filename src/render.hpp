#pragma once
#include "gpu.hpp"
#include <unordered_map>
namespace pg {
struct Art {
 static constexpr int victoryLight=8,secondTableLight=9;
 struct Sprite{Tex t;u32 last=0;};
 Bank bank;
 Bytes packed,pixels;
 u8 fire[12][16]{};
 std::unordered_map<u32,Sprite> images;
 int missing=0,grade=0;u32 frame=0,bytes=0,peak=0;
 void* worker=nullptr;u32 failed=0,prepared=0;
 u32 foregroundLoads=0,resultLoads=0;
#ifdef PGST_PREFETCH_TEST
 vector<u32> blocking,shown;
#endif
 bool init();void releaseWorker();void update();bool prepare(u32 id,int look=0);
 bool anticipate(u32 id,int look=0);
 Tex *get(u32 id,bool glassHighlight=false);
 size_t warmPos=0;
 void warm(bool play);void stage();
 void trim();void close();
};
struct Font{
 struct Glyph{u16 x,y,w,h;int16_t ox,oy;u16 advance;}; 
 std::unordered_map<u32,Glyph> glyph;
 Tex atlas;float height=0;int missing=0;
 bool load(Bank&,const char*);
 float width(const string& s,float sz)const;
 void draw(const string& s,float x,float y,float sz,u32 c,int align,float maxw,float sx=1.f,float shear=0.f,float angle=0.f,float spacing=0.f);
};
struct World{
 struct Item{Chunk head;Vtx*v;u16*ind;Tex*t;float depth;int owner=0;u32 seat=0,rim=0,metal=0;Vec center,half;};
 Item shapes[23]{};vector<Item*> outlined;
 void outlineData(u8* ptr);
 Tex rim;vector<Vtx> rimVertices;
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
 FILE* geometryFile=nullptr;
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
 void* data=nullptr;float mb=0;int calls=0,tris=0;
 bool load();void draw(const Camera&,int paintings=3,int look=0,bool opening=false,u32 hints=0,u32 cold=0,int active=-2,float pulse=0);
 void close();
};
struct Movie{
 struct Header{u16 w,h;u32 rate,count,keyed;};
 struct Frame{u32 offset,jpeg,mask;u16 x,y,w,h;};
 Header head{};vector<Frame> entries;
 Tex buffers[3];Bytes compressed,rgba,a,cache;
 const Bytes& uploadedPixels()const{return loadedGrade?a:rgba;}
 u32 clip=0,base=0,size=0,previous=0xffffffff;
 int buf=0,index=-1;
 float bottom=H;
 int hits=0,syncs=0,prepared=0,grade=0,loadedGrade=-1;
 static void prepareShared();
 static void releaseShared();
 void* decoder=nullptr;
 bool open(Bank&bank,u32 id,bool priming=false);
 bool prime(Bank&bank,u32 id,u32 startFrame=0);
 float length()const{return head.rate?1000.f*head.count/head.rate:0;}
 void play(Bank&bank,u32 id,float sec,bool loop,float x,float y,float w,float h,u32 tint=white,float angle=0);
 void close();
};
struct Paint {
 Art art;Font body,title,score,price;
 Bank movies;World world;
 Movie actor,overlay;
 int missing=0;
 bool init();void close();void begin(gpu::Lens mode=gpu::Lens::None);void finish();
 void compose(float push=0,float focus=1,float blur=1);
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
 int paragraph(const string& s,float x,float y,float sz,float w,int limit,u32 c=paper,int align=0,float leading=1.35f,float shear=0.f);
 void film(const string& k,float t,bool loop=false,u32 c=white){overlay.play(movies,tag(k),t,loop,0,0,W,H,c);}
 void fam(const string& k,float t,float x,float y,float w,float h,bool loop=true,u32 c=white){actor.play(movies,tag(k),t,loop,x,y,w,h,c);}
};
u32 utf(const char*& p);
bool unpackTex(Bank&,u32,Tex&,Bytes&,Bytes&,bool=false,int=0);
void applyActorLUT(u8* rgba,int count,int stage,const u8* source=nullptr);
}

