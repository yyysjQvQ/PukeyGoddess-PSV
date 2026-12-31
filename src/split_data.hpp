#pragma once
#include "base.hpp"
#include <zlib.h>

// Only the small executable needs to resolve banks outside its VPK.
// Check the two ends of each file, without hashing 609 MiB at every start.
// Both packages are fully hashed when built.
namespace pg::split {
struct Required {const char* name;u32 bytes,first,last;};
constexpr Required banks[]={
#include "split_banks.inc"
};
struct Strip{unsigned offset;int w,h;};
#include "split_labels.inc"
static_assert(std::size(banks)==11&&std::size(banks)==std::size(filenames));
inline bool valid(const Required& bank,const string& path,int& error){
 FileReader file;u8 sample[256];
 return file.open(path,nullptr,&error)&&file.size(&error)==bank.bytes&&
        file.read(0,sample,sizeof(sample),&error)&&checksum(sample,sizeof(sample))==bank.first&&
        file.read(bank.bytes-sizeof(sample),sample,sizeof(sample),&error)&&checksum(sample,sizeof(sample))==bank.last;
}
// The error path must also work if fonts.bin, strings.bin or all data is missing.
inline bool drawNotice(u32* pixels,size_t index){
 if(index>=std::size(banks)||!pixels)return false;
 Bytes mask(maskBytes);
 uLongf amount=maskBytes;
 if(uncompress(mask.data(),&amount,packed,sizeof(packed))!=Z_OK||amount!=maskBytes)return false;
 constexpr u32 bg=rgb(23,19,30),panel=rgb(44,34,49),cream=rgb(255,244,222),
               rose=rgb(255,131,154),soft=rgb(206,188,209),sand=rgb(254,207,129);
 auto box=[=](int x,int y,int w,int h,u32 c){
  for(int j=0;j<h;++j)std::fill_n(pixels+(j+y)*W+x,w,c);
 };
 auto label=[&](const Strip& a,int x,int y,u32 c){
  if(x<0||y<0||x+a.w>W||y+a.h>H||a.offset+u32(a.w*a.h)>amount)return;
  auto p=mask.data()+a.offset;
  for(int j=0;j<a.h;++j)for(int i=0;i<a.w;++i){
   const unsigned alpha=*p++;if(!alpha)continue;
   auto& b=pixels[(y+j)*W+x+i];
   auto blend=[=](int n){return (((b>>n)&255)*(255-alpha)+((c>>n)&255)*alpha+127)/255;};
   b=rgb(blend(0),blend(8),blend(16));
  }
 };
 box(0,0,W,H,bg);box(0,0,W,5,rose);
 label(banner,52,39,sand);
 label(headline,52,87,cream);label(sub,53,137,soft);
 box(52,190,W-104,95,panel);box(52,190,5,95,rose);
 label(target,79,222,cream);label(filenames[index],79+target.w,224,rose);
 label(hint,52,321,cream);label(english,53,361,soft);
 box(52,425,W-104,1,rgb(75,57,79));
 label(safe,52,465,soft);label(exit,789,464,cream);
 for(int i=-9;i<=9;i++){
  box(751+i,473+i,4,4,sand);box(751+i,473-i,4,4,sand);
 }
 return true;
}
#ifdef __vita__
inline void showNotice(size_t index){
 // A single, static page until exit. No game GPU context or assets exist yet.
 const auto block=sceKernelAllocMemBlock("PGST.data",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,2*1024*1024,nullptr);
 void* buffer=nullptr;
 if(block<0||sceKernelGetMemBlockBase(block,&buffer)<0||!drawNotice(static_cast<u32*>(buffer),index))return;
 SceDisplayFrameBuf fb{};fb.size=sizeof(fb);fb.base=buffer;fb.pitch=W;
 fb.pixelformat=SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;fb.width=W;fb.height=H;
 if(sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME)<0)return;
 log("Data notice displayed for %s",banks[index].name);
 bool released=false;
 for(;;){
  sceDisplayWaitVblankStart();
  SceCtrlData pad{};
  if(sceCtrlPeekBufferPositive(0,&pad,1)<=0)continue;
  if(!(pad.buttons&SCE_CTRL_CROSS))released=true;
  else if(released)return;
 }
}
inline bool ready(){
 for(size_t i=0;i<std::size(banks);++i){
  const auto& b=banks[i];int error=0;
  const auto path=string(content)+b.name;
  if(!valid(b,path,error)){
   // A storage driver may still be mounting the volume.
   sceKernelDelayThread(120000);error=0;
   if(!valid(b,path,error)){
    log("External data unavailable %s expected=%u code=0x%08X",path.c_str(),b.bytes,u32(error));
    showNotice(i);return false;
   }
  }
 }
 log("External data ready: %s (%u banks)",content,unsigned(std::size(banks)));
 return true;
}
#endif
}
