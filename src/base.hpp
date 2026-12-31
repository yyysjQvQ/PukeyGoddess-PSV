#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <cstdarg>
#include <array>
#include <algorithm>
#include <string>
#include <vector>
#include <utility>
#include <memory>
#include <cassert>
namespace pg {
using u8=uint8_t;using u16=uint16_t;using u32=uint32_t;using u64=uint64_t;
using Bytes=std::vector<u8>;
using std::string;
using std::vector;
using std::min;using std::max;
constexpr float Pi=3.14159265358979323846f;
constexpr float Deg=Pi/180.f;
constexpr int W=960,H=544;
template<typename T> inline T clamp(T v,T a,T b){return v<a?a:v>b?b:v;}
inline float sat(float a){return clamp(a,0.f,1.f);}
inline float ease(float t){t=sat(t);return t*t*(3-2*t);}
inline float mix(float a,float b,float t){return a+(b-a)*t;}
constexpr u32 rgb(int r,int g,int b,int a=255){return u32(r)|u32(g)<<8|u32(b)<<16|u32(a)<<24;}
constexpr u32 white=0xffffffffu,black=0xff000000u,paper=rgb(255,244,225),mint=rgb(3,237,165),pink=rgb(249,1,86),blush=rgb(255,130,172),gold=rgb(248,192,109),muted=rgb(187,167,182),ink=rgb(29,15,28);
inline u32 alpha(u32 c,float k){return (c&0xffffffu)|u32(sat(k)*float(c>>24)+.5f)<<24;}
constexpr u32 tag(const char* txt){
 u32 h=2166136261u;
 while(*txt){unsigned ch=(u8)*txt++; if(ch>='A'&&ch<='Z')ch+=32;h=(h^ch)*16777619u;}
 return h;
}
inline u32 tag(const string& s){return tag(s.c_str());}
inline string fmt(const char *s,...){
 char temp[768];va_list a;va_start(a,s);int n=vsnprintf(temp,sizeof(temp),s,a);va_end(a);
 return string(temp,n>0?min(n,int(sizeof(temp)-1)):0);
}
inline u32 get32(const void* p){u32 n;memcpy(&n,p,4);return n;}
inline u16 get16(const void* p){u16 n;memcpy(&n,p,2);return n;}
inline u32 checksum(const void* data,size_t n){
 const u8* b=(const u8*)data;u32 h=2166136261u;
 for(size_t i=0;i<n;++i)h=(h^b[i])*16777619u;
 return h;
}
#ifdef __vita__
#ifdef PGST_EXTERNAL_DATA
constexpr const char* content="ux0:data/PukeyGoddess/";
#else
constexpr const char* content="app0:assets/";
#endif
#if defined(PGST_SAVE_PROBE)
constexpr const char* userdir="ux0:data/PGST90002/";
#elif defined(PGST_METER)
constexpr const char* userdir="ux0:data/PGST90001/";
#else
constexpr const char* userdir="ux0:data/PGST00001/";
#endif
#else
constexpr const char* content="assets/";
constexpr const char* userdir="build/save/";
#endif
#if defined(__vita__) && defined(PGST_ENDURANCE)
struct IoTiming {
 u64 bank=0,logTime=0;
 u32 reads=0,bytes=0,messages=0;
};
IoTiming& mainTiming();
#endif
void log(const char *s,...);
u64 micros();
inline float elapsed(u64 before){return float(micros()-before)*.000001f;}
void sleepUs(unsigned n);
struct FramePacer {
 u64 due=0;
 static constexpr unsigned span=33367u;
 static constexpr unsigned period(int cap){return cap==60?16683u:span;}
 static constexpr u64 schedule(u64 previous,u64 start,int cap=30){
  // Never try to compensate for a slow frame with a burst of submissions.
  return (previous&&start<=previous+700&&start+700>=previous?previous:start)+period(cap);
 }
 void finish(u64 start,int cap=30){
#ifdef __vita__
  // present() retires the previous vsynced display callback before it
  // queues this one. Sleeping a second time can miss the next refresh.
  if(cap==60){due=0;return;}
#endif
  due=schedule(due,start,cap);
  const u64 now=micros();
  if(due>now+700)sleepUs(unsigned(due-now-390));
 }
};
// Each reader owns its handle. On Vita the journal, media and streaming
// workers bypass the process-wide C descriptor table. Positional reads
// also avoid a separate seek for each archive request.
class FileReader{
#ifdef __vita__
 int file=-1;
#else
 FILE* file=nullptr;
#endif
public:
 FileReader()=default;
 FileReader(const FileReader&)=delete;
 FileReader& operator=(const FileReader&)=delete;
 ~FileReader(){close();}
 void swap(FileReader&other){std::swap(file,other.file);}
 explicit operator bool()const{
#ifdef __vita__
  return file>=0;
#else
  return file!=nullptr;
#endif
 }
 bool open(const string&,bool* missing=nullptr,int* error=nullptr);
 void close();
 bool read(u32 at,void* ptr,u32 n,int* error=nullptr)const;
 int64_t size(int* error=nullptr)const;
};
bool writeFileExact(const string& path,const void* ptr,u32 n);
struct Bank {
 struct Entry{u32 id,off,sz;};
 FileReader file;vector<Entry> list;
 bool open(const char *name);
 const Entry *find(u32 id)const;
 bool read(u32 at,void* ptr,u32 n);
 bool bytes(u32 id,Bytes& out);
 void close(){file.close();list.clear();}
};
bool decompress(const u8* src,size_t len,u8* dest,size_t size);
struct Vec {float x=0,y=0,z=0;
 Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};}
 Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};}
 Vec operator*(float k)const{return{x*k,y*k,z*k};}
 float dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
 float norm()const{return std::sqrt(dot(*this));}
};
struct Camera{
 Vec pos,dir,right,up;
 float yaw=-90,pitch=0,fov=68,focal=690;
 float m[16]{};
 void set(Vec p,float y,float a,float f);
 bool project(Vec p,float&x,float&y,float&scale)const;
};
enum Key:u32{Up=1,Down=2,Left=4,Right=8,Ok=16,Back=32,Square=64,Tri=128,L=256,R=512,Start=1024,Select=2048};
struct Input{
 u32 pressed=0,held=0,raw=0;
 float lx=0,ly=0,rx=0,ry=0;
 int tx=-1,ty=-1,dragX=0,dragY=0;
 bool hit(u32 buttons)const{return (pressed&buttons)!=0;}
 bool tap(int x,int y,int w,int h)const{return tx>=x&&tx<x+w&&ty>=y&&ty<y+h;}
 int vertical()const{return int(hit(Down))-int(hit(Up));}
 int horizontal()const{return int(hit(Right))-int(hit(Left));}
};
struct FrontTouch{
 int id=-1,x=0,y=0,originX=0,originY=0;
 bool exploring=false,drag=false;
 void sample(Input& in,bool freeLook,int contact=-1,int px=0,int py=0){
  if(contact<0){
   if(id>=0&&exploring&&freeLook&&!drag){in.tx=x;in.ty=y;}
   id=-1;return;
  }
  if(id!=contact){
   exploring=freeLook;drag=false;id=contact;x=originX=px;y=originY=py;
   if(!exploring){in.tx=x;in.ty=y;}
   return;
  }
  if(!freeLook)exploring=false;
  if(!exploring)return;
  int dx=px-originX,dy=py-originY;
  if(!drag&&dx*dx+dy*dy>=81)drag=true;
  if(drag){in.dragX=px-x;in.dragY=py-y;}
  x=px;y=py;
 }
};
struct Repeat{
 u32 prev=0;float timer=0;u32 arrows=0;
 void apply(Input& in,float dt){
  const u32 dir=in.held&15;
  in.pressed=in.held&~prev;prev=in.held;
  if(arrows!=dir){arrows=dir;timer=.38f;}
  if(arrows&&(timer-=dt)<=0){timer+=.114f;in.pressed|=arrows;}
 }
};
inline int cycle(int v,int d,int n){return n?(v+d+n)%n:0;}
constexpr char appVersion[]="0.9.38";
}
