#include "render.hpp"
#ifdef __vita__
#include <setjmp.h>
#include <vitasdk.h>
#include <atomic>
extern "C" {
#include <jpeglib.h>
}
struct DecodeErr{jpeg_error_mgr base;jmp_buf env;};
static void jpegError(j_common_ptr d){longjmp(reinterpret_cast<DecodeErr*>(d->err)->env,1);}
static void jpegMessage(j_common_ptr,int){}
static bool decodeJpeg(const unsigned char *src,int bytes,unsigned char *out,int w,int h){
 jpeg_decompress_struct j{};DecodeErr e{};j.err=jpeg_std_error(&e.base);
 e.base.error_exit=jpegError;e.base.emit_message=jpegMessage;
 if(setjmp(e.env)){jpeg_destroy_decompress(&j);return false;}
 jpeg_create_decompress(&j);jpeg_mem_src(&j,src,bytes);
 if(jpeg_read_header(&j,TRUE)!=JPEG_HEADER_OK||int(j.image_width)!=w||int(j.image_height)!=h){jpeg_destroy_decompress(&j);return false;}
 j.dct_method=JDCT_IFAST;j.do_fancy_upsampling=FALSE;j.out_color_space=JCS_EXT_RGBA;
 jpeg_start_decompress(&j);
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
#ifdef PGST_VIDEO_TEST
#include "../tests/video.hpp"
#endif
static_assert(sizeof(Movie::Frame)==20&&sizeof(Movie::Header)==16,"Movie layout");
bool Movie::open(Bank&bank,u32 id,bool priming){
#ifdef __vita__
 if(!decoder){
  auto* work=new PictureWorker;
  if(work->init())decoder=work;else{delete work;log("Falling back to synchronous video");}
 }else static_cast<PictureWorker*>(decoder)->clear();
#endif
 auto e=bank.find(id);clip=0;previous=0xffffffffu;index=-1;head={};cache.clear();
 bool indexed=false,stream=false;
#ifdef __vita__
 if(e&&starts)if(const auto* info=starts->lookup(*e)){
  head=info->header;entries=info->entries;indexed=true;
  stream=priming&&decoder&&info->canStream;
 }
#else
 (void)priming;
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
  if(!f.w||!f.h||f.w+f.x>head.w||f.h+f.y>head.h||f.offset>=size||f.jpeg>size-f.offset||f.mask>size-f.offset-f.jpeg)return false;
 }
 if(!stream&&size<=1100u*1024){
  cache.resize(size);if(!bank.read(base,cache.data(),size))return false;
 }
 clip=id;return true;
}
bool Movie::prime(Bank&bank,u32 id,u32 startFrame){
 if(clip!=id&&!open(bank,id,true))return false;
#ifdef __vita__
 // On the notice screen there is time to decode the first title and bar
 // images and reserve their upload slots. The working decoder stays in use.
 auto* job=static_cast<PictureWorker*>(decoder);
 startFrame=min(startFrame,head.count-1);
 if(job&&!job->count&&previous!=entries[startFrame].offset)job->prefetch(*this,startFrame,false,true);
 for(auto&t:buffers)if(!t.handle&&!gpu::create(t,768,432))return false;
#endif
 return true;
}
void Movie::close(){
#ifdef __vita__
 delete static_cast<PictureWorker*>(decoder);decoder=nullptr;
#endif
 for(auto&t:buffers)gpu::destroy(t);
 clip=0;head={};previous=0xffffffffu;
}
void Movie::play(Bank&bank,u32 id,float sec,bool loop,float x,float y,float w,float h,u32 tint,float angle){
 if(!(tint>>24)||w<=0||h<=0)return;
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS) || defined(PGST_STRESS)
 u64 start=micros();
#endif
 if(clip!=id&&!open(bank,id))return;
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS) || defined(PGST_STRESS)
 u64 opened=micros();
#endif
 unsigned n=unsigned(max(0.f,sec)*(.001f*head.rate));
 if(loop)n%=head.count;else n=min(n,head.count-1);
 Frame& f=entries[n];
 if(f.offset!=previous){
  bool prefetched=false;
#ifdef __vita__
  PictureWorker* job=static_cast<PictureWorker*>(decoder);
  if(job&&job->take(base+f.offset,rgba)){prefetched=true;hits++;}
  else if(preparedPicture(base+f.offset,f,rgba)){prefetched=true;prepared++;}
#endif
  if(!prefetched){
   const u8*b=nullptr;
   if(cache.empty()){
    compressed.resize(f.jpeg+f.mask);
    if(!bank.read(base+f.offset,compressed.data(),f.jpeg+f.mask))return;
    b=compressed.data();
   }else b=cache.data()+f.offset;
   if(!decodePicture(b,f,rgba,a)){log("JPEG error %08x/%u",id,n);return;}
   syncs++;
  }
#ifdef __vita__
  if(job)job->prefetch(*this,n,loop);
#endif
 }
 if(f.offset!=previous||loadedGrade!=grade){
  buf=(buf+1)%3;Tex&t=buffers[buf];
  if(!t.handle&&!gpu::create(t,768,432))return;
  // Retain the source until the next distinct frame. A change of light
  // must not flush the three queued JPEGs or relight a previously tinted
  // face. Reuse the mask scratch space for the upload, including alpha.
  if(grade){
   a.resize(size_t(f.w)*f.h*4);
   applyActorLUT(a.data(),int(f.w)*f.h,grade,rgba.data());
  }
  loadedGrade=grade;gpu::upload(t,uploadedPixels().data(),f.w,f.h);
  previous=f.offset;
 }
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS) || defined(PGST_STRESS)
 if(elapsed(start)>.03f)log("Movie %08x frame %d opened %.2f decode %.2f ms",id,int(n),(opened-start)*.001f,elapsed(opened)*1000.f);
#endif
 index=n;
 float sx=w/head.w,sy=h/head.h;
 float high=min(float(f.h),(bottom-y)/sy-f.y);
#ifndef __vita__
 buffers[buf].sourceID=id;buffers[buf].kind='V';
#endif
 if(high<=1)return;
 // The boot animation spins the entire canvas. The JPEG contains only
 // the non-transparent part. Rotate its centre about the authored pivot.
 if(angle!=0){
  float dx=(f.x+f.w*.5f)*sx-w*.5f,dy=(f.y+high*.5f)*sy-h*.5f;
  float c=cosf(angle),s=sinf(angle);
  x+=(c-1)*dx-s*dy;y+=s*dx+(c-1)*dy;
 }
 gpu::quad(buffers[buf],x+f.x*sx,y+f.y*sy,sx*f.w,sy*high,tint,angle,.49f,.49f,f.w-.98f,high-.98f);
}
}

