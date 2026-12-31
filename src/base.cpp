#include "base.hpp"
#include "save_io.hpp"
#include <cerrno>
#ifdef __vita__
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#include <atomic>
#endif
#if defined(__vita__) && defined(PGST_ENDURANCE)
#include <vitasdk.h>
#endif
namespace pg {
#if defined(__vita__) && defined(PGST_ENDURANCE)
// Construct the owner ID on the first startup log, before creating any
// worker threads. A worker cannot access the frame counters.
IoTiming& mainTiming(){static IoTiming costs;return costs;}
static bool onMainThread(){
 static const auto owner=sceKernelGetThreadId();
 return owner==sceKernelGetThreadId();
}
#endif
#if defined(__vita__) && !defined(PGST_CHECK) && !defined(PGST_METER) && !defined(PGST_SAVE_PROBE)
static FILE* openRunLog(){
 const char* current="ux0:data/PGST00001/run.log";
 const char* backup="ux0:data/PGST00001/run-prev.log";
 FILE* last=fopen(current,"rb");
 if(last){
  bool useful=fgetc(last)!=EOF;
  fclose(last);
  if(useful){
   std::remove(backup);
   if(std::rename(current,backup)!=0)return fopen(current,"a");
  }
 }
 return fopen(current,"w");
}
#endif
void log(const char *s,...){
#ifdef __vita__
 // The loader and main thread share one stdio buffer. Keep an entire
 // line, including its flush, together. Yield only on contention.
 static std::atomic_flag busy=ATOMIC_FLAG_INIT;
 while(busy.test_and_set(std::memory_order_acquire))sceKernelDelayThread(250);
#endif
 char msg[1024]; va_list a;va_start(a,s);vsnprintf(msg,sizeof(msg),s,a);va_end(a);
#ifdef __vita__
#if defined(PGST_SAVE_PROBE)
 FILE *f=fopen("ux0:data/PGST90002/run.log","a");
#elif defined(PGST_METER)
 static FILE *f=fopen("ux0:data/PGST90001/run.log","w");
#elif defined(PGST_CHECK)
 static FILE *f=fopen("ux0:data/PGST00001/run.log","w");
#else
 static FILE *f=openRunLog();
#endif
#if defined(__vita__) && defined(PGST_ENDURANCE)
 const bool main=onMainThread();
 const u64 stamp=main?micros():0;
#endif
 if(f){fprintf(f,"%llu %s\n",(unsigned long long)(micros()/1000),msg);fflush(f);}
#ifdef PGST_SAVE_PROBE
 if(f)fclose(f);
#endif
 busy.clear(std::memory_order_release);
#if defined(__vita__) && defined(PGST_ENDURANCE)
 if(main){auto& io=mainTiming();io.logTime+=micros()-stamp;++io.messages;}
#endif
#else
 fprintf(stderr,"%s\n",msg);fflush(stderr);
#endif
}
bool FileReader::open(const string&path,bool* missing,int* error){
 close();
#ifdef __vita__
 file=sceIoOpen(path.c_str(),SCE_O_RDONLY,0);
 // SCE_ERROR_ERRNO_ENOENT. Treat every other open error as an I/O
 // failure, including a temporarily unavailable mount or full fd table.
 if(missing)*missing=u32(file)==0x80010002u;
 if(error&&file<0)*error=file;
#else
 file=fopen(path.c_str(),"rb");
 if(missing)*missing=!file&&errno==ENOENT;
 if(error&&!file)*error=-errno;
#endif
 return bool(*this);
}
void FileReader::close(){
 if(!*this)return;
#ifdef __vita__
 sceIoClose(file);file=-1;
#else
 fclose(file);file=nullptr;
#endif
}
bool FileReader::read(u32 at,void* ptr,u32 n,int* error)const{
 if(!*this||(!ptr&&n))return false;
 if(!n)return true;
#ifdef __vita__
 auto* out=static_cast<u8*>(ptr);
 SceOff offset=at;
 while(n){
  int done=sceIoPread(file,out,n,offset);
  if(done<=0||u32(done)>n){if(error&&done<0)*error=done;return false;}
  n-=done;out+=done;offset+=done;
 }
 return true;
#else
 if(fseek(file,long(at),SEEK_SET)==0&&fread(ptr,1,n,file)==n)return true;
 if(error&&ferror(file))*error=-errno;
 return false;
#endif
}
int64_t FileReader::size(int* error)const{
 if(!*this)return -1;
#ifdef __vita__
 const auto n=sceIoLseek(file,0,SCE_SEEK_END);
 if(error&&n<0)*error=int(n);
 return n;
#else
 long n=fseek(file,0,SEEK_END)?-1:ftell(file);
 if(error&&n<0)*error=-errno;
 return n;
#endif
}
namespace {
struct OutputFile {
 const string& path;
#ifdef __vita__
 SceUID file=-1;
 int open(bool truncate){
  file=sceIoOpen(path.c_str(),SCE_O_WRONLY|SCE_O_CREAT|(truncate?SCE_O_TRUNC:0),0666);
  return file<0?file:0;
 }
 int64_t seekEnd(){return sceIoLseek(file,0,SCE_SEEK_END);}
 int seekStart(){return int(sceIoLseek(file,0,SCE_SEEK_SET));}
 int put(const u8* src,u32 n){return sceIoWrite(file,src,n);}
 int flush(){return 0;} // no stdio buffer in the kernel I/O path
 int close(){return sceIoClose(file);}
#else
 FILE* file=nullptr;
 static int error(){return errno?-errno:-EIO;}
 int open(bool truncate){
  errno=0;
  file=fopen(path.c_str(),truncate?"wb":"r+b");
  if(!file&&!truncate&&errno==ENOENT)file=fopen(path.c_str(),"wb");
  return file?0:error();
 }
 int64_t seekEnd(){
  errno=0;
  if(fseek(file,0,SEEK_END))return error();
  auto n=ftell(file);
  return n<0?error():n;
 }
 int seekStart(){errno=0;return fseek(file,0,SEEK_SET)?error():0;}
 int put(const u8* src,u32 n){
  errno=0;
  auto done=fwrite(src,1,n,file);
  if(done<n&&ferror(file))return error();
  return int(done);
 }
 int flush(){errno=0;return fflush(file)?error():0;}
 int close(){errno=0;return fclose(file)?error():0;}
#endif
};
}
bool writeFileExact(const string& path,const void* ptr,u32 n){
 OutputFile out{path};FileFault fault;
 return saveio::writeExact(out,static_cast<const u8*>(ptr),n,false,fault);
}
bool saveio::writeJournal(const string& path,const void* ptr,u32 n,FileFault& fault){
 OutputFile out{path};
 return writeExact(out,static_cast<const u8*>(ptr),n,true,fault);
}
bool Bank::open(const char* name){
 close();string path=string(content)+name+".bin";u32 header[2];
 if(!file.open(path)||!read(0,header,8)||header[0]!=0x31564750||!header[1]||header[1]>32768){log("Missing or corrupt %s",path.c_str());close();return false;}
 list.resize(header[1]);if(!read(8,list.data(),u32(list.size()*12))){close();return false;}
 return true;
}
bool Bank::read(u32 at,void* ptr,u32 n){
#if defined(__vita__) && defined(PGST_ENDURANCE)
 const bool main=onMainThread();
 const u64 stamp=main?micros():0;
#endif
 bool ok=file.read(at,ptr,n);
#if defined(__vita__) && defined(PGST_ENDURANCE)
 if(main){auto& io=mainTiming();io.bank+=micros()-stamp;++io.reads;if(ok)io.bytes+=n;}
#endif
 return ok;
}
const Bank::Entry* Bank::find(u32 id)const{
 auto it=std::lower_bound(list.begin(),list.end(),id,[](Entry e,u32 k){return e.id<k;});
 return it!=list.end()&&it->id==id?&*it:nullptr;
}
bool Bank::bytes(u32 id,Bytes& out){
 auto e=find(id);if(!e||!e->sz||e->sz>(64u<<20))return false;
 out.resize(e->sz);return read(e->off,out.data(),e->sz);
}
bool decompress(const u8* src,size_t len,u8* dest,size_t size){
 // Raw LZ4 blocks. All reads and writes are bounded by the bank entry.
 const u8* end=src+len;u8* limit=dest+size,*out=dest;
 while(src<end){
  unsigned token=*src++;size_t n=token>>4;
  if(n==15){unsigned more;do{if(src==end)return false;more=*src++;n+=more;}while(more==255);}
  if(n>size_t(end-src)||n>size_t(limit-out))return false;
  // Short literal runs dominate the movie masks. Copy exactly their
  // length, including when a block ends on an unaligned byte.
  if(n<4){
   if(n)out[0]=src[0];
   if(n>1)out[1]=src[1];
   if(n>2)out[2]=src[2];
  }else memcpy(out,src,n);
  out+=n;src+=n;
  if(src==end)break;
  if(end-src<2)return false;
  unsigned back=get16(src);src+=2;if(!back||back>unsigned(out-dest))return false;
  n=4+(token&15);
  if(n==19){unsigned more;do{if(src==end)return false;more=*src++;n+=more;}while(more==255);}
  if(n>size_t(limit-out))return false;
  if(back>=n){
   if(n<=8){
    memcpy(out,out-back,4);
    memcpy(out+n-4,out-back+n-4,4);
   }else memcpy(out,out-back,n);
  }
  else if(back==1)memset(out,out[-1],n);
  else if(back==2||back==4){
   // A two-byte repeat is common on the edges of the alpha layers.
   // Load it once and expand in registers, preserving alternating values.
   const u32 pat=back==2?u32(get16(out-2))*0x10001u:get32(out-4);
   size_t i=0;
   for(;i+16<=n;i+=16){
    memcpy(out+i,&pat,4);memcpy(out+i+4,&pat,4);
    memcpy(out+i+8,&pat,4);memcpy(out+i+12,&pat,4);
   }
   for(;i+4<=n;i+=4)memcpy(out+i,&pat,4);
   if(i<n)memcpy(out+i,&pat,n-i);
  }
  else{size_t i=back;memcpy(out,out-back,back);while(i<n){size_t step=min(i,n-i);memcpy(out+i,out,step);i+=step;}}
  out+=n;
 }
 return out==limit;
}
void Camera::set(Vec p,float y,float a,float f){
 pos=p;yaw=y;pitch=a;fov=f;
 float c=cosf(y*Deg),s=sinf(y*Deg),ca=cosf(a*Deg),sa=sinf(a*Deg);
 dir={c*ca,s*ca,sa};right={-s,c,0};up={-c*sa,-s*sa,ca};
 focal=.5f*W/tanf(f*.5f*Deg);
 Vec u=right*(focal/(W*.5f)),v=up*(focal/(H*.5f));
 constexpr float nearZ=3.5f,farZ=2600.f;
 const float A=farZ/(farZ-nearZ),B=-nearZ*A;
 Vec z=dir*A;
 float m0[16]={u.x,v.x,z.x,dir.x,u.y,v.y,z.y,dir.y,u.z,v.z,z.z,dir.z,-u.dot(p),-v.dot(p),B-z.dot(p),-dir.dot(p)};
 memcpy(m,m0,sizeof(m));
}
bool Camera::project(Vec p,float&x,float&y,float&scale)const{
 Vec r=p-pos;float d=dir.dot(r);if(d<4)return false;
 scale=focal/d;x=W*.5f+right.dot(r)*scale;y=H*.5f-up.dot(r)*scale;
 return true;
}
}
