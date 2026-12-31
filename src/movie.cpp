#include "render.hpp"
#include "film_transfer.hpp"
#ifdef __vita__
#include <setjmp.h>
#include <vitasdk.h>
#include <arm_neon.h>
#include <atomic>
#include <new>
#include "action_window.hpp"
#include "movie_buffer.hpp"
#include "movie_runs.hpp"
extern "C" {
#include <jpeglib.h>
// Keep the scalar 4x4 inverse transform for half-size pictures. The
// optional project library uses NEON for full frames and colour conversion.
unsigned int __wrap_jsimd_set_idct_4x4(j_decompress_ptr){return 0;}
}
struct DecodeErr{jpeg_error_mgr base;jmp_buf env;};
static void jpegError(j_common_ptr d){longjmp(reinterpret_cast<DecodeErr*>(d->err)->env,1);}
static void jpegMessage(j_common_ptr,int){}
static bool decodeJpeg(const unsigned char *src,int bytes,unsigned char *out,int w,int h,bool half){
 jpeg_decompress_struct j{};DecodeErr e{};j.err=jpeg_std_error(&e.base);
 e.base.error_exit=jpegError;e.base.emit_message=jpegMessage;
 if(setjmp(e.env)){jpeg_destroy_decompress(&j);return false;}
 jpeg_create_decompress(&j);jpeg_mem_src(&j,src,bytes);
 const int factor=half?2:1;
 if(jpeg_read_header(&j,TRUE)!=JPEG_HEADER_OK||int(j.image_width)!=w*factor||int(j.image_height)!=h*factor){jpeg_destroy_decompress(&j);return false;}
 j.scale_num=1;j.scale_denom=factor;
 j.dct_method=JDCT_IFAST;j.do_fancy_upsampling=FALSE;j.out_color_space=JCS_EXT_RGBA;
 jpeg_start_decompress(&j);
 if(int(j.output_width)!=w||int(j.output_height)!=h){jpeg_destroy_decompress(&j);return false;}
 while(j.output_scanline<j.output_height){JSAMPROW row=out+j.output_scanline*w*4;if(!jpeg_read_scanlines(&j,&row,1)){jpeg_destroy_decompress(&j);return false;}}
 jpeg_finish_decompress(&j);jpeg_destroy_decompress(&j);return true;
}
#else
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#endif
namespace pg{
#include "decoder.inc"

static_assert(sizeof(Movie::Frame)==20&&sizeof(Movie::Header)==16,"Movie layout");
// Stream these large action movies ahead of playback. Always decode
// the entire authored crop, including its original alpha mask.
static bool handAction(u32 id){
 switch(id){
 case tag("T_PLAYER_LIGHTER_A"):case tag("T_PLAYER_TWOHAND_A"):case tag("T_PLAYER_ICEPICK_A"):
 case tag("T_PLAYER_PRAY_A"):case tag("T_PLAYER_BELL_A"):case tag("T_PLAYER_HAMMER_A"):
 case tag("T_PLAYER_DOPING_A"):case tag("T_PLAYER_COINTOSS_A_01"):case tag("T_PLAYER_RESETSHOT_A"):return true;
 default:return false;
 }
}

#ifdef __vita__
void Movie::preparePoses(){
 // Optional and actor-only. Allocate once outside play and keep at least
 // as much free user memory as the shared movie preloader reserves.
 constexpr u32 reserve=175u*1024u*1024u;
 constexpr u32 bytes=poseWidth*streamHeight*4u;
 SceKernelFreeMemorySizeInfo mem{};mem.size=sizeof(mem);
 if(poses[0].tex.handle||sceKernelGetFreeMemorySize(&mem)<0||
    mem.size_user<int(reserve+privatePoses*bytes))return;
 for(int i=0;i<privatePoses;i++){
  if(!gpu::create(poses[i].tex,poseWidth,streamHeight)){
   for(auto& p:poses)gpu::destroy(p.tex);
   return;
  }
 }
 int loans=0;
 for(int i=0;i<sharedPoses;++i)if(buffers[i].handle){
  poses[privatePoses+i].stream=&buffers[i];++loans;
 }
 log("Actor loop surfaces: %d private, %d shared, %.2f MiB extra",privatePoses,loans,privatePoses*bytes/1048576.f);
}
static constexpr u32 idleFace=tag("T_FAM_STANDBY_A_TYPEA_01");
static constexpr u32 blinkFace=tag("T_FAM_STANDBY_A_TYPEA_MABATAKI");
// Idle and blink use the same actor worker. Only use otherwise idle
// slots after all six regular poses are resident. The optional movie
// directory and decoded starts must already be in RAM. No file reads,
// surface writes or waits on the render thread to predict a blink.
void Movie::anticipateBlink(Bank& bank){
 auto* job=static_cast<PictureWorker*>(decoder);
 if(!job||job->count||!starts||!repeated||clip!=idleFace||!streamPose(2)||loadedGrade<=0)return;
 u32 last=0xffffffff;
 for(const auto& f:entries){
  if(f.offset==last)continue;
  if(findPose(base+f.offset,f,loadedGrade)<0)return;
  last=f.offset;
 }
 const auto* file=bank.find(blinkFace);
 const auto* take=file?starts->lookup(*file):nullptr;
 if(!take||take->header.count!=blinkFirst+6||!take->header.keyed)return;
 const u32 prefix=sizeof(Header)+sizeof(Frame)*take->header.count;
 if(prefix>=file->sz)return;
 const u32 origin=file->off+prefix,bytes=file->sz-prefix;
 last=0xffffffff;
 for(u32 n=blinkFirst;n<take->header.count;++n){
  const auto& f=take->entries[n];
  if(f.offset==last)continue;
  last=f.offset;
  if(!fitsFrame(f.w,f.h)||f.w>poseWidth||f.offset>=bytes||!f.jpeg||
     f.jpeg>bytes-f.offset||f.mask>bytes-f.offset-f.jpeg)return;
  const u32 pos=origin+f.offset;
  bool cached=false;
  for(const auto& p:poses)if(p.clip==blinkFace&&p.position==pos&&p.light==loadedGrade&&
      p.w==f.w&&p.h==f.h&&p.image().handle){cached=true;break;}
  if(cached)continue;
  if(!starts->get(pos,u32(f.w)*f.h*4)||
     !job->enqueue(f,pos,blinkFace,origin,bytes,loadedGrade,false,false,false))break;
 }
}
// A drink can leave the first pictures of a score sequence queued on
// the secondary decoder. Let the actor consume that queue, then keep
// the loop on its existing pose surfaces. Workers own their slots and
// file cursors. No texture, outstanding draw or pixel buffer is moved.
bool Movie::takePrimedLoop(Bank& bank,Movie& from,u32 id){
 if(&from==this||!id||from.clip!=id||!from.decoder||from.index!=-1||
    !from.head.keyed||from.preferSmall||!poses[0].tex.handle)return false;
 auto* queue=static_cast<PictureWorker*>(from.decoder);
 if(!queue->count||!open(bank,id,false)||!decoder||!repeated||base!=from.base||size!=from.size)return false;
 // open() has drained the previous actor requests. The other queue
 // remains intact and its thread never holds a pointer to a Movie.
 std::swap(decoder,from.decoder);
 from.clip=0;
 return true;
}
// The last score picture stays briefly on screen as the camera cuts
// to the table. Queue just that image under its new light, without
// touching a pose or interrupting the still-running score sequence.
void Movie::prepareHeldLight(float seconds,int light){
 auto* job=static_cast<PictureWorker*>(decoder);
 if(!job||job->count||!repeated||!head.count||!light||loadedGrade==light)return;
 const auto& f=entries[unsigned(max(0.f,seconds)*(.001f*head.rate))%head.count];
 const u32 pos=base+f.offset;
 if(findPose(pos,f,loadedGrade)<0||findPose(pos,f,light)>=0)return;
 job->submit(f,pos,*this,light,false,true);
}
int Movie::findPose(u32 pos,const Frame& f,int light)const{
 if(!repeated)return -1;
 for(const auto& p:poses)if(p.position==pos&&p.clip==clip&&p.light==light&&
   p.w==f.w&&p.h==f.h&&p.image().handle)return int(&p-poses);
 return -1;
}
Movie::Pose* Movie::nextPose(unsigned frame){
 if(!repeated)return nullptr;
 // The last six blink cels are three pairs. Keep all three at the
 // original stream width. Even identical pixels in a narrower texture
 // can round differently when the hand camera pans across the face.
 // A protected slot falls through to the normal guarded stream path.
 if(clip==blinkFace){
  auto* p=streamPose((frame-blinkFirst)/2);
  return p&&!p->busy()?p:nullptr;
 }
 // Between blinks the first two upload slots can still hold another
 // lighting variant, without evicting an idle frame on a camera cut.
 constexpr int limit=privatePoses+2;
 Pose* oldest=nullptr;
 for(int i=0;i<limit;++i){
  auto& p=poses[i];
  // A deferred layer can hold either a pose or a regular stream
  // reference. An empty pose key does not imply a retired draw.
  if(!p.image().handle||p.busy())continue;
  if(!p.position)return &p;
  if(!oldest||poseTime-p.age>poseTime-oldest->age)oldest=&p;
 }
 return oldest;
}
Tex* Movie::nextStream(){
 // A regular movie owns the same three-slot rotation as before. If
 // the current swap also draws a cached pose, don't write its slot.
 static_assert(sharedPoses==std::size(buffers));
 for(int i=0;i<3;i++){
  buf=(buf+1)%3;
  if(auto* p=streamPose(buf)){
   if(p->busy())continue;
   p->position=0;p->submitted=false;
  }
  return &buffers[buf];
 }
 return nullptr;
}
#endif
float Movie::duration(Bank&bank,u32 id){
 auto* e=bank.find(id);
 if(!e||e->sz<sizeof(Header))return 0;
 Header h{};
#ifdef __vita__
 // The published directory belongs to this immutable movie bank. Use
 // exactly the same header and arithmetic as the file fallback.
 const auto* indexed=starts?starts->lookup(*e):nullptr;
 if(indexed)h=indexed->header;
 else
#endif
 if(!bank.read(e->off,&h,sizeof(h)))return 0;
 return h.rate?h.count*1000.f/h.rate:0;
}
bool Movie::open(Bank&bank,u32 id,bool small){
#ifdef __vita__
 if(starts&&clip==starts->opening&&id!=clip)starts->leftOpening.store(true);
 if(!decoder){
  auto* work=new PictureWorker;
  if(work->init())decoder=work;else{delete work;log("Falling back to synchronous video");}
 }else{
  auto* work=static_cast<PictureWorker*>(decoder);
  // Only the predicted cut may inherit those slots. take() still
  // checks exact bank positions and pop() verifies the live grade.
  if(id!=blinkFace||clip!=idleFace||!work->count||work->queue[work->head].film!=id)work->clear();
 }
#endif
 shared={};
#ifdef __vita__
 visible=nullptr;repeated=false;gpuOnly=false;
#endif
 auto e=bank.find(id);opaqueFrame=partial=false;clip=0;previous=0xffffffffu;index=-1;head={};cache.clear();
 bool indexed=false;
#ifdef __vita__
 if(e&&starts)if(const auto* info=starts->lookup(*e)){
  head=info->header;entries=info->entries;indexed=true;
 }
#endif
 if(!e||(!indexed&&!bank.read(e->off,&head,16))||!head.w||!head.h||head.w>960||head.h>540||(!head.keyed&&(head.w>768||head.h>432))||!head.count||head.count>4096||!head.rate){
  log("Animation unavailable %08x",id);return false;
 }
 u32 prefix=16+head.count*20;
 if(prefix>=e->sz)return false;
 if(!indexed){
  entries.resize(head.count);
  if(!bank.read(e->off+16,entries.data(),head.count*20))return false;
 }
 base=e->off+prefix;size=e->sz-prefix;
 for(auto&f:entries){
  if(!fitsFrame(f.w,f.h)||f.w+f.x>head.w||f.h+f.y>head.h||!f.jpeg||f.offset>=size||f.jpeg>size-f.offset||f.mask>size-f.offset-f.jpeg)return false;
 }
 preferSmall=small;compact=false;
#ifdef __vita__
 // Only the repeating title background has a reduced decode. It does
 // not share the keyed hand/actor path or the action prefetch queue.
 if(small&&head.w==768&&head.h==432&&!head.keyed&&id==tag("T_PRERENDER_TITLE"))
  compact=std::all_of(entries.begin(),entries.end(),[](const Frame& f){
   return !f.x&&!f.y&&!f.mask&&f.w==768&&f.h==432;
  });
#endif
 if(!decoder&&size<=1100u*1024){
  cache.resize(size);if(!bank.read(base,cache.data(),size))return false;
 }
#ifdef __vita__
 // Keep the small repeating actor loops separate from unbounded
 // one-shot skills. A different bank offset or grade never aliases.
 if(poses[0].tex.handle&&head.keyed&&!compact&&head.count>=6&&head.count<=120){
  u32 unique[9]{};int count=0;
  for(const auto& f:entries){
   if(std::find(unique,unique+count,f.offset)!=unique+count)continue;
   unique[count++]=f.offset;
   if(count==9)break;
  }
  repeated=count<=8&&head.count>=u32(count*2)&&
    std::all_of(entries.begin(),entries.end(),[](const Frame& f){return f.w<=poseWidth;});
 }
#endif
 clip=id;return true;
}
bool Movie::prime(Bank&bank,u32 id,u32 startFrame,int nextGrade,bool actionPrime,bool small){
 if((clip!=id||preferSmall!=small)&&!open(bank,id,small))return false;
#ifdef __vita__
 // On the notice screen there is time to decode the first title and bar
 // images and reserve their upload slots. The working decoder stays in use.
 auto* job=static_cast<PictureWorker*>(decoder);
 startFrame=min(startFrame,head.count-1);
 const auto& start=entries[startFrame];
 if(job&&!job->count&&previous!=start.offset&&
    (actionPrime||findPose(base+start.offset,start,nextGrade<0?grade:nextGrade)<0))
  job->prefetch(*this,startFrame,false,true,nextGrade,actionPrime);
 for(auto&t:buffers)if(!t.handle&&!gpu::create(t,streamWidth,streamHeight))return false;
#endif
 return true;
}
bool Movie::hintAction(Bank& bank,u32 id){
 if(clip==id&&!preferSmall)return true;
#ifdef __vita__
 // The cursor is only predicting the next skill. Never wait here for
 // an old decode or perform a synchronous file open. The next frame will
 // retry the latest selection. Actual playback still uses open()/take().
 auto* worker=static_cast<PictureWorker*>(decoder);
 const auto* entry=bank.find(id);
 if(!worker||!entry||!starts||!starts->lookup(*entry))return false;
 if(!worker->retirePrediction())return false;
#endif
 return prime(bank,id,0,-1,true);
}
void Movie::followLoop(float seconds){
#ifdef __vita__
 // An idle sequence starts at the world clock, not necessarily cel 0.
 // Stay three distinct pictures ahead on the unused stream. Never wait
 // for a prediction or change the movie clock during a spoken line.
 auto* job=static_cast<PictureWorker*>(decoder);
 if(!job||!head.count||!head.keyed||preferSmall)return;
 const u32 n=unsigned(max(0.f,seconds)*(.001f*head.rate))%head.count;
 const Frame& f=entries[n];
 const u32 position=base+f.offset;
 if(findPose(position,f,grade)>=0)return;
 while(job->count&&job->queue[job->head].position!=position){
  const int old=job->count;
  job->pop(nullptr,nullptr,true);
  if(job->count==old)return;
 }
 if(job->count<PictureWorker::capacity)job->prefetch(*this,n,true,true);
#endif
}
void Movie::close(){
#ifdef __vita__
 delete static_cast<PictureWorker*>(decoder);decoder=nullptr;
 visible=nullptr;repeated=false;gpuOnly=false;
 for(auto& p:poses){gpu::destroy(p.tex);p={};}
#endif
 shared={};partial=false;for(auto&t:buffers)gpu::destroy(t);
 clip=0;head={};previous=0xffffffffu;
}
// A single stream retains the order, tint and sampling rectangle of
// the untrimmed film. Each triangle only covers a non-empty region;
// held frames, rotation, grading and the decode queue remain independent.
static const FilmMask* filmMask(u32 id,const Movie::Frame& f){
 auto at=std::lower_bound(std::begin(filmMasks),std::end(filmMasks),f.offset,
   [id](const FilmMask& m,u32 p){return m.id==id?m.offset<p:m.id<id;});
 if(at==std::end(filmMasks)||at->id!=id||at->offset!=f.offset||at->w!=f.w||at->h!=f.h)return nullptr;
 if(!at->n||at->n>20||at->begin+at->n>int(std::size(filmPieces)))return nullptr;
 return at;
}
#ifdef PGST_VIDEO_TEST
#include "../tests/video.hpp"
#endif
#ifdef __vita__
// These close-ups keep a full decoded and graded CPU frame. The
// lighting lookup preserves alpha, so the existing guarded geometry
// also describes the texels sampled through a moving counter crop.
static bool tableClip(u32 id){
 switch(id){
 case tag("T_FAM_CHEERS_A_TYPEA"):case tag("T_FAM_CHEERS_A_TYPEB"):
 case tag("T_FAM_CHEERS_A_TYPEC_01"):case tag("T_FAM_CHEERS_A_TYPEC_02"):
 case tag("T_FAM_DRINK_A_KEY"):case tag("T_FAM_DRINK_A_TYPEA_01"):
 case tag("T_FAM_DRINK_A_TYPEA_02"):case tag("T_FAM_DRINK_A_TYPEC_01"):
 case tag("T_FAM_DRINK_A_TYPEC_02"):case tag("T_FAM_DRINK_B_TYPEA_01"):
 case tag("T_FAM_DRINK_B_TYPEA_02"):case tag("T_FAM_RESULT_A_TYPEA_02"):
 case tag("T_FAM_RESULT_A_TYPEB_02"):case tag("T_FAM_RESULT_A_TYPEC"):return true;
 default:return false;
 }
}
// All vertices use the same immutable coverage data as the copy. Leave
// three texels for bilinear sampling and float rounding, then round each
// horizontal write out to a cache line. Always keep the full CPU source.
static int uploadMasked(Tex& t,const u8* pixels,const FilmMask& m){
 if(!t.generation||!m.n||m.n>20)return 0;
 FilmTransfer transfer;
 if(!transfer.plan(m)||!gpu::uploadRects(t,pixels,m.w,m.h,transfer.boxes,transfer.count))return 0;
 return 4*(m.w*m.h-transfer.pixels);
}
#endif
// Use one draw and the same affine sampler as the original quad even
// when the table clips a character at a fractional row. Recorded quads
// keep a pointer into the immutable table, never the transient Movie.
void Movie::drawFilmPieces(gpu::Quad& q){
 auto& t=q.texture;const auto* at=q.film;
 // Held cels often use identical clipped vertices. Cache only immutable
 // geometry, never a texture handle. The GXM stream refuses to overwrite
 // any page drawn during this display frame.
 using Stream=gpu::DrawStreams;
 struct Mesh{
  const FilmMask* mask;
  int width,height;
  float x,y,w,h,sx,sy,sw,sh;
  bool operator==(const Mesh& b)const{
   return mask==b.mask&&width==b.width&&height==b.height&&x==b.x&&y==b.y&&
          w==b.w&&h==b.h&&sx==b.sx&&sy==b.sy&&sw==b.sw&&sh==b.sh;
  }
 };
 static Mesh keys[Stream::slots-Stream::films]{};
 const unsigned page=unsigned(at-filmMasks)%std::size(keys),slot=Stream::films+page;
 const Mesh shape{at,t.w,t.h,q.x,q.y,q.w,q.h,q.sx,q.sy,q.sw,q.sh};
 const bool match=keys[page]==shape&&gpu::streams.pages[slot].count;
#ifndef PGST_GXM_AUDIT
 if(match&&gpu::streams.submit(t,slot,q.color))return;
#endif
 Vtx pts[20*6];int n=0;
 const float iw=1.f/at->w,ih=1.f/(q.sh+.98f),tw=1.f/t.w,th=1.f/t.h;
 // Keep the original rectangle at both ends. Snap only interior edges
 // and refit the UV to that exact position on the original affine map.
 // This avoids amplifying rasterizer subpixel rounding on thin strips.
 const float du=q.sw*tw/q.w,dv=q.sh*th/q.h;
 auto edge=[](float pos,float size,float f){
  if(f<=0)return pos;
  if(f>=1)return pos+size;
  return clamp(floorf(pos+f*size+.5f),pos,pos+size);
 };
 for(int k=0;k<at->n;k++){
  auto& r=filmPieces[at->begin+k];
  float l=r.left*4*iw,top=r.top*4*ih;
  float right=min(1.f,r.right*4*iw),bottom=min(1.f,r.bottom*4*ih);
  if(top>=bottom||q.y+q.h*bottom<=0||q.y+q.h*top>=H||q.x+q.w*right<=0||q.x+q.w*l>=W)continue;
  float x0=edge(q.x,q.w,l),x1=edge(q.x,q.w,right);
  float y0=edge(q.y,q.h,top),y1=edge(q.y,q.h,bottom);
  if(x0>=x1||y0>=y1)continue;
  float u0=q.sx*tw+(x0-q.x)*du,u1=q.sx*tw+(x1-q.x)*du;
  float v0=q.sy*th+(y0-q.y)*dv,v1=q.sy*th+(y1-q.y)*dv;
  pts[n]={x0,y0,.5f,u0,v0};pts[n+1]={x1,y0,.5f,u1,v0};pts[n+2]={x0,y1,.5f,u0,v1};
  pts[n+3]=pts[n+2];pts[n+4]=pts[n+1];pts[n+5]={x1,y1,.5f,u1,v1};
  n+=6;
 }
 if(!n)return;
#ifdef PGST_GXM_AUDIT
 if(match){
  gpu::streams.verify(slot,pts,n);
  if(gpu::streams.submit(t,slot,q.color))return;
 }
#endif
 if(gpu::streams.submit(t,slot,q.color,pts,n)){keys[page]=shape;return;}
#ifndef __vita__
 gpu::measureSpans(pts,n);
#endif
 gpu::glyphs(t,pts,n,q.color);
}
void Movie::play(Bank&bank,u32 id,float sec,bool loop,float x,float y,float w,float h,u32 tint,float angle,bool trim,gpu::Quad* later){
 if(later)*later={};
 if(!(tint>>24)||w<=0||h<=0)return;
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS) || defined(PGST_STRESS)
 u64 start=micros();
#endif
 bool small=false;
#ifdef __vita__
 small=trim&&loop&&id==tag("T_PRERENDER_TITLE");
#endif
 if((clip!=id||preferSmall!=small)&&!open(bank,id,small))return;
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS) || defined(PGST_STRESS)
 u64 opened=micros();
#endif
 unsigned n=unsigned(max(0.f,sec)*(.001f*head.rate));
 if(loop)n%=head.count;else n=min(n,head.count-1);
 Frame& f=entries[n];
 const bool half=reduced(f);
 const int width=half?f.w/2:f.w,height=half?f.h/2:f.h;
 float sx=w/head.w,sy=h/head.h;
 float high=min(float(f.h),(bottom-y)/sy-f.y);
 // Cropping, rotating or capturing a quad can expose every texel. A
 // held masked frame must be restored before changing to such a draw.
 const FilmMask* pieces=trim&&f.mask&&!half&&angle==0?filmMask(id,f):nullptr;
 // Each strip edge snaps by at most half a panel pixel. At 1:2
 // or larger the three-texel guard also covers both filter neighbours.
 // Upload the full height of every strip, even below the current crop.
 // A rotated, smaller or unrestricted draw restores the entire frame.
 const FilmMask* mask=nullptr;
#ifdef __vita__
 // The idle animation only plays the last six cels of this take.
 // Do not turn normal one-shot films into resident loops. Early
 // frames, the overlay and low-memory playback still use the stream.
 if(id==blinkFace)repeated=n>=blinkFirst&&head.count==blinkFirst+6&&head.keyed&&
    !half&&f.w<=poseWidth&&streamPose(2);
 const bool blinking=repeated&&id==blinkFace;
 if(pieces&&sx>=.5f&&sy>=.5f){
  if(!repeated&&tableClip(id))mask=pieces;
  else if(!grade&&!gpu::captureLayer&&(high==f.h||high<=1)&&f.w==768&&f.h==432&&handAction(id))mask=pieces;
 }
#endif
 bool readyLight=false,solid=false;u8 border=0;
 bool acquire=f.offset!=previous;
#ifdef __vita__
 // A repeated, already lit frame needs no decoder traffic. This lookup
 // and the draw below are on the owner thread. Reacquire the ungraded
 // source if a held frame later needs a different, uncached light.
 if(gpuOnly&&loadedGrade!=grade)acquire=true;
 if(acquire&&(loop||blinking)&&findPose(base+f.offset,f,grade)>=0){
  shared={};gpuOnly=true;acquire=false;
  // A cut may evict just one idle pose. A resident picture catches
  // the next missing one while the current cel is held on the GPU.
  // Never displace a queued relight or an upcoming blink.
  auto* work=static_cast<PictureWorker*>(decoder);
  const bool standby=id==idleFace||id==tag("T_FAM_STANDBY_A_TYPEA_02")||
                     id==tag("T_FAM_STANDBY_A_TYPEA_03");
  if(loop&&standby&&work&&!work->count)work->prefetch(*this,n,true);
 }else if(!acquire&&loadedGrade!=grade&&repeated&&findPose(base+f.offset,f,grade)<0){
  // If the previous raw picture is still valid, take a predicted
  // relight only when it's already published. A late or wrong hint
  // cannot block this frame or replace it with a different source.
  auto* work=static_cast<PictureWorker*>(decoder);
  if(work&&work->count){
   const auto& slot=work->queue[work->head];
   if(slot.once&&slot.film==id&&slot.position==base+f.offset&&work->pop(this,&readyLight,true))++hits;
  }
 }
#endif
 if(acquire){
  bool prefetched=false;shared={};gpuOnly=false;
#ifdef __vita__
  PictureWorker* job=static_cast<PictureWorker*>(decoder);
  bool last=false;
  if(job&&job->take(base+f.offset,*this,readyLight,last,solid,border)){prefetched=true;hits++;}
  else if(preparedPicture(base+f.offset,f,shared,rgba,half)){prefetched=true;prepared++;}
#endif
  if(!prefetched){
   const u8*b=nullptr;
#ifdef __vita__
   if(starts)b=starts->ahead.get(base,f.offset,f.jpeg+f.mask);
#endif
   if(!b&&cache.empty()){
    compressed.resize(f.jpeg+f.mask);
    if(!bank.read(base+f.offset,compressed.data(),f.jpeg+f.mask))return;
    b=compressed.data();
   }else if(!b)b=cache.data()+f.offset;
   CheckedAlpha alpha;
   CheckedAlpha* check=id==tag("T_PLAYER_PUKEYKISS_A")?&alpha:nullptr;
   if(!decodePicture(b,f,rgba,a,half,check,handAction(id)?&border:nullptr)){log("JPEG error %08x/%u",id,n);return;}
   solid=alpha.solid;
   syncs++;
  }
#ifdef __vita__
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
  if(shared.p)linked+=u32(shared.size());
#endif
  if(job&&!last)job->prefetch(*this,n,loop);
#endif
 }
 if(f.offset!=previous||loadedGrade!=grade||(partial&&!mask)){
  Tex* target=nullptr;
  opaqueFrame=partial=false;
#ifdef __vita__
  visible=nullptr;
  const int found=findPose(base+f.offset,f,grade);
  if(found>=0){
   // Recheck on consumption. A queued hint can go stale on a jump
   // or relight, in which case the unchanged CPU source wins.
   visible=&poses[found];
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
   ++reuses;avoided+=u32(width*height*4);
#endif
  }else{
   visible=nextPose(n);
   if(visible)target=&visible->image();
#endif
   if(!target){
#ifdef __vita__
    target=nextStream();
    if(!target){
     // Every upload slot is referenced by this swap. Drop this draw
     // without letting the newly decoded pixels alias an old frame.
     previous=0xffffffffu;loadedGrade=-1;index=-1;return;
    }
#else
    buf=(buf+1)%3;target=&buffers[buf];
#endif
    if(!target->handle&&!gpu::create(*target,streamWidth,streamHeight))return;
   }
#ifdef __vita__
   if(grade){if(readyLight)++gradedAhead;else ++gradedHere;}
#endif
   if(grade&&!readyLight){
    a.resize(size_t(width)*height*4);
    applyActorLUT(a.data(),width*height,grade,rawPixels().data());
   }
   const u8* source=grade?a.data():rawPixels().data();
   // Snapshot before either uploader. A successful sparse copy also
   // publishes a new generation and resets the old coverage flags.
   const auto last=target->generation;
#ifdef __vita__
   // Persistent actor poses may be fetched without a CPU source.
   // Keep those surfaces whole. Only a retired stream slot is patched.
   if(mask&&!visible){
    const int saved=uploadMasked(*target,source,*mask);
    partial=saved>0;
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
    if(partial){++trimUploads;trimSaved+=saved;}
#endif
   }
#endif
   if(!partial)gpu::upload(*target,source,width,height);
   target->handBorder=border&&!grade&&!half&&target->generation!=last&&
      head.w==768&&head.h==432&&width==768&&height==432&&!f.x&&!f.y&&
      (!pieces||FilmTransfer::spansInset(*pieces,border))?border:0;
   opaqueFrame=solid&&!grade&&!half&&!partial&&target->generation!=last&&
               !f.x&&!f.y&&width==head.w&&height==head.h;
#ifdef PGST_GXM_AUDIT
   if(opaqueFrame&&!Tex::opaquePixels(source,size_t(width)*height)){
    log("FAIL transfer mask");std::abort();
   }
#endif
   // JCS_EXT_RGBA supplies opaque alpha on unmasked pictures. A partial
   // crop can still sample its neighbour, so only bless a full upload.
#ifdef __vita__
   target->solid=!f.mask&&!grade&&width==target->w&&height==target->h;
#ifdef PGST_GXM_AUDIT
   if(target->solid&&!Tex::opaquePixels(rawPixels().data(),size_t(width)*height)){
    log("FAIL opaque movie alpha");std::abort();
   }
#endif
#endif
#ifdef __vita__
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
   ++writes;
#endif
   if(visible){
    visible->position=base+f.offset;visible->clip=clip;visible->w=width;visible->h=height;
    visible->light=grade;visible->submitted=false;
   }
  }
  if(visible)visible->age=++poseTime;
#endif
  loadedGrade=grade;
  previous=f.offset;
 }
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS) || defined(PGST_STRESS)
 if(elapsed(start)>.03f)log("Movie %08x frame %d opened %.2f decode %.2f ms",id,int(n),(opened-start)*.001f,elapsed(opened)*1000.f);
#endif
 index=n;

#ifndef __vita__
 buffers[buf].sourceID=id;buffers[buf].kind='V';
#endif
 const float sampled=half?high*.5f:high;
 if(sampled<=1)return;
 Tex* picture=&buffers[buf];
#ifdef __vita__
 if(visible)picture=&visible->image();
 if(auto* use=visible?visible:streamPose(buf)){
  use->submitted=true;use->frame=gpu::frameSerial();
 }
#endif
 // A player action may be prepared before the table. Defer just its
 // draw until after the live glasses and focus overlay. The texture is
 // retired by the same frame fence as in the direct path.
 if(pieces||later){
  assert(!later||!angle);
  gpu::Quad q{*picture,tint,x+f.x*sx,y+f.y*sy,sx*f.w,sy*high,0,.49f,.49f,width-.98f,sampled-.98f,0,pieces};
  if(later)*later=q;
  else if(gpu::captureLayer)gpu::captureLayer->push_back(q);
  else drawFilmPieces(q);
  return;
 }
 // The boot animation spins the entire canvas. The JPEG contains only
 // the non-transparent part. Rotate its centre about the authored pivot.
 if(angle!=0){
  float dx=(f.x+f.w*.5f)*sx-w*.5f,dy=(f.y+high*.5f)*sy-h*.5f;
  float c=cosf(angle),s=sinf(angle);
  x+=(c-1)*dx-s*dy;y+=s*dx+(c-1)*dy;
 }
 gpu::quad(*picture,x+f.x*sx,y+f.y*sy,sx*f.w,sy*high,tint,angle,.49f,.49f,width-.98f,sampled-.98f);
}
}
