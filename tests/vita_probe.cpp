#include "render.hpp"
#include <vitasdk.h>
#include <vita2d.h>
extern "C"{ unsigned int _newlib_heap_size_user=96*1024*1024; }
using namespace pg;
extern "C" bool pgstValidateOrder(unsigned);
static bool checkMasks(Paint& p){
 unsigned checked=0,bytes=0,pixels=0,wide=0;
 for(const char* key:{"soft","focusEdge","shade","vignette","shadow","drunkEdge"}){
  auto* t=p.art.get(tag(key));
  Bytes packed;
  if(!t||!t->handle||!p.art.bank.bytes(tag(key),packed)||packed.size()<=8||
     t->w!=get16(packed.data())||t->h!=get16(packed.data()+2))return false;
  Bytes ref(t->w*t->h*4);
  if(!decompress(packed.data()+8,packed.size()-8,ref.data(),ref.size()))return false;
  auto* img=reinterpret_cast<vita2d_texture*>(t->handle);
  const auto format=sceGxmTextureGetFormat(&img->gxm_tex);
  bool dark=tag(key)==tag("focusEdge");
  const unsigned stride=vita2d_texture_get_stride(img);
  const auto* src=static_cast<const u8*>(vita2d_texture_get_datap(img));
  if(!src||stride!=((t->w+7u)&~7u)||
     format!=(dark?SCE_GXM_TEXTURE_FORMAT_U8_R000:SCE_GXM_TEXTURE_FORMAT_U8_R111))continue;
  const u8 rgb=dark?0:255;
  for(int y=0;y<t->h;++y)for(int x=0;x<t->w;++x){
   const u8* a=&ref[4*(y*t->w+x)];
   if(a[0]!=rgb||a[1]!=rgb||a[2]!=rgb||a[3]!=src[y*stride+x])return false;
  }
  bytes+=stride*t->h;wide+=4*stride*t->h;pixels+=t->w*t->h;++checked;
 }
 log("Mask textures: %u exact, %u pixels, %u bytes instead of %u",checked,pixels,bytes,wide);
 return checked==6&&pixels>0&&bytes*4==wide;
}
static bool checkAtmosphere(Paint& p){
 const u8 coloured[]={36,36,37,255},translucent[]={180,180,180,254};
 Tex wrong{};
 if(gpu::createLuma(wrong,coloured,1,1,true)||gpu::createLuma(wrong,translucent,1,1,false)){
  gpu::destroy(wrong);return false;
 }
 unsigned checked=0,pixels=0,bytes=0;
 for(const char* key:{"lookSmoke","lookGrain"}){
  auto* t=p.art.get(tag(key));Bytes packed;
  if(!t||!t->handle||!p.art.bank.bytes(tag(key),packed)||packed.size()<=8||
     t->w!=get16(packed.data())||t->h!=get16(packed.data()+2))return false;
  Bytes ref(t->w*t->h*4);
  if(!decompress(packed.data()+8,packed.size()-8,ref.data(),ref.size()))return false;
  auto* img=reinterpret_cast<vita2d_texture*>(t->handle);
  const bool smoke=tag(key)==tag("lookSmoke");
  const auto format=sceGxmTextureGetFormat(&img->gxm_tex);
  const unsigned stride=vita2d_texture_get_stride(img),bpp=smoke?2:1;
  const auto* src=static_cast<const u8*>(vita2d_texture_get_datap(img));
  if(!src||stride!=bpp*((t->w+7u)&~7u)||
     format!=(smoke?SCE_GXM_TEXTURE_FORMAT_U8U8_GRRR:SCE_GXM_TEXTURE_FORMAT_U8_1RRR))continue;
  for(int y=0;y<t->h;++y)for(int x=0;x<t->w;++x){
   const u8* a=&ref[4*(y*t->w+x)],*b=&src[y*stride+x*bpp];
   if(a[0]!=b[0]||a[1]!=b[0]||a[2]!=b[0]||a[3]!=(smoke?b[1]:255))return false;
  }
  pixels+=t->w*t->h;bytes+=stride*t->h;++checked;
 }
 log("Atmosphere: %u exact, %u pixels, %u bytes instead of %u",checked,pixels,bytes,pixels*4);
 return checked==2&&pixels>0&&bytes<=pixels*2;
}
int main(){
 sceIoMkdir("ux0:data",0777);
 sceIoMkdir("ux0:data/PGST00001",0777);
 log("Starting scene probe");
 if(!gpu::init(false)){log("GPU init failed");return 1;}
 Paint p;log("GPU ready");
 if(!p.init()||!p.world.load()){log("data failed");return 2;}
 unsigned fontBytes=0,compact=0;
 for(auto* f:{&p.body,&p.title,&p.score,&p.price}){
  auto* img=reinterpret_cast<vita2d_texture*>(f->atlas.handle);
  unsigned stride=vita2d_texture_get_stride(img);
  bool mask=sceGxmTextureGetFormat(&img->gxm_tex)==SCE_GXM_TEXTURE_FORMAT_U8_R111;
  if(mask&&stride==((f->atlas.w+7u)&~7u))++compact;
  fontBytes+=stride*f->atlas.h;
 }
 log("Font textures: %u single channel, %u bytes",compact,fontBytes);
 p.art.warm(false);
 const bool masksOK=checkMasks(p)&&checkAtmosphere(p);
 unsigned cardChecks=0;
 log("Scene ready");
 Camera c;
 u64 begin=micros(),step=0,commands=0,pass=0,done=0,flip=0;
 for(int i=0;i<140;++i){
  if(i%10==0){p.world.quality=Quality::Fast;gpu::prepareLens(Quality::Fast);}
  u64 t0=micros();
  const gpu::Lens modes[]={gpu::Lens::None,gpu::Lens::Sip,gpu::Lens::Score,gpu::Lens::Scene};
  auto lens=modes[i%4];
  p.begin(lens);u64 t1=micros();
  c.set({0,-20,170},-90,-4,68);
  p.world.draw(c);
  p.fam("T_FAM_STANDBY_A_TYPEA_01",i*.02f,40,-15,880,495);
  u64 t2=micros();
  if(lens==gpu::Lens::Scene)p.finishTable();
  else if(lens!=gpu::Lens::None)p.compose(lens==gpu::Lens::Sip?.9f:-.7f);
  u64 t3=micros();
  p.img("box",225,353,510,118);p.center("pink",480,374,300,23);
  p.text("挑战加成",480,362,20,black,1);
  p.text("地狱之酒　酒诡卡　梵·醺儿　12345",480,396,21,paper,1);
  if(i>=60){
   // Test adjacent frames, repeated ticks, two different prints and
   // another instance of the first one before retiring this scene.
   const float at=float((i-60)%40)/40;
   uintptr_t prior[3]{};u32 rev[3]{};
   for(unsigned j=0;j<3;j++){
    if(auto* t=p.art.burnCard(tag(j==1?"card2_1":"card1_1"),at)){
     prior[j]=t->handle;rev[j]=t->generation;
     gpu::quad(*t,216+j*176,148,120,204,white,.05f,0,0,t->w,t->h);
    }
   }
   if(prior[0]&&prior[1]&&prior[0]!=prior[1]&&prior[0]==prior[2]&&rev[0]==rev[2])++cardChecks;
  }
  u64 t4=micros();p.finish();u64 t5=micros();gpu::present();u64 t6=micros();
  step+=t1-t0;commands+=t2-t1+t4-t3;pass+=t3-t2;done+=t5-t4;flip+=t6-t5;
  if(i>=30&&i<60&&i%10<5)gpu::capture(fmt("ux0:data/PGST00001/probe-lens-%d.ppm",i).c_str());
  if(i%30==0)log("Frame %d, draws %d, meshes %d",i,p.world.calls,p.world.tris);
 }
 log("Solid material draws: %u",gpu::opaqueDraws());
 log("Opaque composite draws: %u",gpu::opaqueComposites());
 log("Probe 140 fps=%.2f start=%.2f draw=%.2f lens=%.2f finish=%.2f swap=%.2f ms",140/elapsed(begin),step/140000.,commands/140000.,pass/140000.,done/140000.,flip/140000.);
 log("Burn: %u checks, %u surfaces",cardChecks,unsigned(p.art.burnTargets.size()));
 bool cardOK=cardChecks==80&&p.art.burnTargets.size()==2;
 p.close();gpu::shutdown();
 bool ok=pgstValidateOrder(140)&&gpu::opaqueDraws()>1000&&gpu::opaqueComposites()==105&&masksOK&&cardOK&&compact==4&&fontBytes<8*1024*1024;
 log("Probe complete, result=%s",ok?"PASS":"FAIL");
 sceKernelExitProcess(ok?0:4);
 return ok?0:4;
}
