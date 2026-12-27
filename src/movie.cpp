#include "render.hpp"
#ifdef __vita__
#include <setjmp.h>
#include <vitasdk.h>
#include <arm_neon.h>
#include <atomic>
#include <new>
#include "action_window.hpp"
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
#ifdef __vita__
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
#endif
#ifdef __vita__
void Movie::preparePoses(){
 // Optional and actor-only. Allocate once outside play and keep at least
 // as much free user memory as the shared movie preloader reserves.
 constexpr u32 reserve=175u*1024u*1024u;
 constexpr u32 bytes=768u*432u*4u;
 SceKernelFreeMemorySizeInfo mem{};mem.size=sizeof(mem);
 if(poses[0].tex.handle||sceKernelGetFreeMemorySize(&mem)<0||
    mem.size_user<int(reserve+sizeof(poses)/sizeof(poses[0])*bytes))return;
 unsigned n=0;
 for(auto& p:poses){
  if(!gpu::create(p.tex,768,432))break;
  ++n;
 }
 if(n<6){
  for(auto& p:poses)gpu::destroy(p.tex);
  return;
 }
 log("Actor loop surfaces: %u, %.2f MiB",n,n*bytes/1048576.f);
}
int Movie::findPose(u32 pos,const Frame& f,int light)const{
 if(!repeated)return -1;
 for(const auto& p:poses)if(p.position==pos&&p.clip==clip&&p.light==light&&
   p.w==f.w&&p.h==f.h&&p.tex.handle)return int(&p-poses);
 return -1;
}
Movie::Pose* Movie::nextPose(){
 if(!repeated)return nullptr;
 Pose* oldest=nullptr;
 for(auto& p:poses){
  if(!p.tex.handle)continue;
  if(!p.position)return &p;
  // Captured table quads can refer to a surface before beginScene.
  // Only a completed swap advances the global retirement counter.
  if(p.submitted&&p.frame==gpu::frameSerial())continue;
  if(!oldest||poseTime-p.age>poseTime-oldest->age)oldest=&p;
 }
 return oldest;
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
 if(!decoder){
  auto* work=new PictureWorker;
  if(work->init())decoder=work;else{delete work;log("Falling back to synchronous video");}
 }else static_cast<PictureWorker*>(decoder)->clear();
#endif
 shared={};
#ifdef __vita__
 visible=nullptr;repeated=false;
#endif
 auto e=bank.find(id);partial=false;clip=0;previous=0xffffffffu;index=-1;head={};cache.clear();
 bool indexed=false;
#ifdef __vita__
 if(e&&starts)if(const auto* info=starts->lookup(*e)){
  head=info->header;entries=info->entries;indexed=true;
 }
#endif
 if(!e||(!indexed&&!bank.read(e->off,&head,16))||!head.w||!head.h||head.w>768||head.h>432||!head.count||head.count>4096||!head.rate){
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
  if(!f.w||!f.h||f.w+f.x>head.w||f.h+f.y>head.h||!f.jpeg||f.offset>=size||f.jpeg>size-f.offset||f.mask>size-f.offset-f.jpeg)return false;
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
  repeated=count<=8&&head.count>=u32(count*2);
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
 if(job&&!job->count&&previous!=entries[startFrame].offset)job->prefetch(*this,startFrame,false,true,nextGrade,actionPrime);
 for(auto&t:buffers)if(!t.handle&&!gpu::create(t,768,432))return false;
#endif
 return true;
}
void Movie::close(){
#ifdef __vita__
 delete static_cast<PictureWorker*>(decoder);decoder=nullptr;
 visible=nullptr;repeated=false;
 for(auto& p:poses){gpu::destroy(p.tex);p={};}
#endif
 shared={};partial=false;for(auto&t:buffers)gpu::destroy(t);
 clip=0;head={};previous=0xffffffffu;
}
#include "film_coverage.inc"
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
// All vertices use the same immutable coverage data as the copy. Leave
// three texels for bilinear sampling and float rounding, then round each
// horizontal write out to a cache line. Always keep the full CPU source.
static int uploadMasked(Tex& t,const u8* pixels,const FilmMask& m){
 if(!t.generation||m.w!=768||m.h!=432||!handAction(m.id))return 0;
 gpu::FilmRect boxes[20];int area=0;
 for(int i=0;i<m.n;++i){
  const auto& r=filmPieces[m.begin+i];
  auto& q=boxes[i];
  q={max(0,(4*r.left-3)&~15),max(0,4*r.top-3),
     min(int(m.w),(4*r.right+3+15)&~15),min(int(m.h),4*r.bottom+3)};
  area+=(q.x1-q.x0)*(q.y1-q.y0);
 }
 const int full=m.w*m.h;
 if(area*100>=full*85||!gpu::uploadRects(t,pixels,m.w,m.h,boxes,m.n))return 0;
 return 4*(full-area);
}
#endif
static bool drawFilmMask(Tex& t,const FilmMask* at,const Movie::Frame& f,int width,int height,float x,float y,float w,float h,u32 tint){
 Vtx pts[20*6];int n=0;
 const float iw=1.f/f.w,ih=1.f/f.h,tw=1.f/t.w,th=1.f/t.h;
 for(int k=0;k<at->n;k++){
  auto& r=filmPieces[at->begin+k];
  float l=r.left*4*iw,top=r.top*4*ih;
  float right=min(1.f,r.right*4*iw),bottom=min(1.f,r.bottom*4*ih);
  auto point=[&](float a,float b){
   return Vtx{x+w*a,y+h*b,.5f,(.49f+(width-.98f)*a)*tw,(.49f+(height-.98f)*b)*th};
  };
  pts[n]=point(l,top);pts[n+1]=point(right,top);pts[n+2]=point(l,bottom);
  pts[n+3]=pts[n+2];pts[n+4]=pts[n+1];pts[n+5]=point(right,bottom);
  n+=6;
 }
#ifndef __vita__
 gpu::measureSpans(pts,n);
#endif
 gpu::glyphs(t,pts,n,tint);return true;
}
void Movie::play(Bank&bank,u32 id,float sec,bool loop,float x,float y,float w,float h,u32 tint,float angle,bool trim){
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
 const FilmMask* mask=trim&&f.mask&&angle==0&&!gpu::captureLayer&&
                     (high==f.h||high<=1)?filmMask(id,f):nullptr;
 bool readyLight=false;
 if(f.offset!=previous){
  bool prefetched=false;shared={};
#ifdef __vita__
  PictureWorker* job=static_cast<PictureWorker*>(decoder);
  if(job&&job->take(base+f.offset,*this,readyLight)){prefetched=true;hits++;}
  else if(preparedPicture(base+f.offset,f,shared,half)){prefetched=true;prepared++;}
#endif
  if(!prefetched){
   const u8*b=nullptr;
   if(cache.empty()){
    compressed.resize(f.jpeg+f.mask);
    if(!bank.read(base+f.offset,compressed.data(),f.jpeg+f.mask))return;
    b=compressed.data();
   }else b=cache.data()+f.offset;
   if(!decodePicture(b,f,rgba,a,half)){log("JPEG error %08x/%u",id,n);return;}
   syncs++;
  }
#ifdef __vita__
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
  if(shared.p)linked+=u32(shared.size());
#endif
  if(job)job->prefetch(*this,n,loop);
#endif
 }
 if(f.offset!=previous||loadedGrade!=grade||(partial&&!mask)){
  Tex* target=nullptr;
  partial=false;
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
   visible=nextPose();
   if(visible)target=&visible->tex;
#endif
   if(!target){
    buf=(buf+1)%3;target=&buffers[buf];
    if(!target->handle&&!gpu::create(*target,768,432))return;
   }
#ifdef __vita__
   if(grade){if(readyLight)++gradedAhead;else ++gradedHere;}
#endif
   if(grade&&!readyLight){
    a.resize(size_t(width)*height*4);
    applyActorLUT(a.data(),width*height,grade,rawPixels().data());
   }
   const u8* source=grade?a.data():rawPixels().data();
#ifdef __vita__
   if(mask&&!visible&&!half&&!grade){
    const int saved=uploadMasked(*target,source,*mask);
    partial=saved>0;
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE) || defined(PGST_GXM_AUDIT)
    if(partial){++trimUploads;trimSaved+=saved;}
#endif
   }
#endif
   if(!partial)gpu::upload(*target,source,width,height);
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
 if(visible){
  visible->submitted=true;visible->frame=gpu::frameSerial();
  picture=&visible->tex;
 }
#endif
 if(mask&&drawFilmMask(*picture,mask,f,width,height,x+f.x*sx,y+f.y*sy,sx*f.w,sy*high,tint))return;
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
