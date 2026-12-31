#pragma once
#include "render.hpp"
#include "audio.hpp"
#include "wave_cache.hpp"
namespace pg {
// Compare with the original compressed bytes, including a failed first
// transfer. A short read must not publish a half-filled image.
static bool verifyWaveCache(Bank& bank){
 WaveCache warm,incomplete;
 warm.plan(bank);incomplete.plan(bank);
 FileReader handle;bank.file.swap(handle);
 incomplete.readNext(bank);bank.file.swap(handle);
 unsigned ticks=0;
 while(warm.pending()&&ticks<28){
  warm.readNext(bank);incomplete.readNext(bank);
  ++ticks;
 }
 unsigned failed=0,exact=0,bytes=0;
 Bytes raw;
 for(int k=0;k<28;k++){
  const u32 id=tag(fmt("wave%d",k));
  const auto* a=warm.find(id);
  const auto* b=incomplete.find(id);
  if(!a||!bank.bytes(id,raw)||*a!=raw||(b&&*b!=raw))return false;
  ++exact;bytes+=u32(a->size());
  if(!b)++failed;
 }
 log("Entrance data: %u exact, %u bytes, %u failed reads kept unavailable",exact,bytes,failed);
 return ticks==28&&!warm.pending()&&!incomplete.pending()&&failed==1&&bytes==379995&&
   !warm.find(tag("wave28"))&&!incomplete.find(tag("wave28"));
}
static bool verifyShortAudio(Sound& sound){
 u32 count=0,total=0,last=0;
 Bytes data;
 bool sorted=true;
 for(const auto& item:sound.effects){
  if(item.id<=last)sorted=false;
  last=item.id;
  const auto* cached=sound.effect(item.id);
  if(cached&&sound.bank.bytes(item.id,data)&&*cached==data)++count;
  total+=u32(item.bytes.size());
 }
 const auto* level=sound.effect(tag("ExpGauge_Stop"));
 log("Resident sounds: %u exact, %u bytes, gauge stop %u bytes, sorted %d",count,total,
     level?unsigned(level->size()):0,int(sorted));
 return sorted&&count==88&&count==sound.effects.size()&&total==1099808&&
     total==sound.effectBytes&&level&&level->size()==3084;
}
// Force texture eviction before each request. The source bank stays
// detached during get(). Compare with the direct decoder, including alpha.
static bool verifyInterfaceArt(Art& temp){
 int seen=0,exact=0;u32 total=0;
 FileReader saved;Bytes original,raw;
 for(auto name:{"focusOld","baseNormal","baseDown","boxCheck","cardCheck",
  "cardObi","vignette","ruleDivider","pink","frameMenu","green",
  "button","turnStrip","barpos","menuGlyph","glass","key0",
  "key1","key2","T_TRICKEFFECT_SMOKE_A_0001","T_TRICKEFFECT_SMOKE_A_0003","T_TRICKEFFECT_SMOKE_A_0004","T_TRICKEFFECT_SMOKE_A_0005",
  "T_TRICKEFFECT_SMOKE_A_0007","T_TRICKEFFECT_SMOKE_A_0008","T_TRICKEFFECT_SMOKE_A_0011"}){
  u32 id=tag(name);
  temp.releaseImages();
  temp.bank.file.swap(saved);
  auto* fromCache=temp.get(id);
  temp.bank.file.swap(saved);
  if(!fromCache||!fromCache->handle)continue;
  ++seen;
  Tex direct;
  if(!unpackTex(temp.bank,id,direct,original,raw))return false;
  auto it=temp.retained.find(id);
  if(it!=temp.retained.end()&&it->second==original&&raw==temp.pixels&&
     direct.w==fromCache->w&&direct.h==fromCache->h)++exact;
  total+=u32(original.size());
  gpu::destroy(direct);
 }
 log("Interface art: %d available, %d identical with file detached, %u bytes",seen,exact,total);
 return seen==26&&seen==exact&&total==652508&&!temp.missing;
}
// Exercise a real texture eviction, with the original file detached for
// the second pass. Keep compressed bytes only. All cels must go through
// the same decoder even after the first GPU texture has been released.
static bool verifyEffectArt(){
 Art temp;
 if(!temp.init())return false;
 temp.warm(false);
 if(!verifyWaveCache(temp.bank)||!verifyInterfaceArt(temp)){temp.close();return false;}
 vector<u32> ids;
 for(int n:{1,4,7,10})ids.push_back(tag(fmt("T_GLASS_A_TYPEA_LOOP_%04d",n)));
 for(int n=1;n<=9;n++)ids.push_back(tag(fmt("T_GLASS_A_TYPEA_SELECT_%04d",n)));
 for(int n:{1,2,4,7,9,12,14,17,20,22,24,26,28,29,30,32,35})
  ids.push_back(tag(fmt("T_TRICKEFFECT_FIRE_A_%04d",n)));
 ids.push_back(tag("bonusCoin"));
 const size_t initial=temp.retained.size();
 FileReader original;
 int cold=0,repeat=0,same=0;
 size_t bytes=0;
 for(u32 id:ids){
  auto* a=temp.get(id);
  if(!a||!a->handle)break;
  ++cold;
  Bytes compare=temp.pixels;
  if(auto found=temp.retained.find(id);found!=temp.retained.end())bytes+=found->second.size();
  // This fresh Art never submits any draw to GXM.
  temp.releaseImages();
  temp.bank.file.swap(original);
  auto* b=temp.get(id);
  if(b&&b->handle){
   ++repeat;
   if(compare==temp.pixels)++same;
  }
  temp.bank.file.swap(original);
 }
 const bool ok=cold==31&&repeat==cold&&same==repeat&&!temp.missing&&
  temp.retained.size()==initial+ids.size()&&bytes==551075;
 log("Effect art: %d cold, %d ready without file, %d identical, %u bytes",
     cold,repeat,same,unsigned(bytes));
 temp.close();
 return ok;
}
// Use a fresh cache and detach the main art file before requesting all
// 24 mouths under six lighting setups. A decoder may still need a new
// surface at a change of light, but it should need no storage access.
static bool verifySmallArt(){
 if(!verifyEffectArt())return false;
 Art temp;
 if(!temp.init())return false;
 temp.warm(false);
 FileReader original;temp.bank.file.swap(original);
 int requested=0,ready=0;
 auto request=[&](const string& name){
  ++requested;
  if(auto* t=temp.get(tag(name));t&&t->handle)++ready;
 };
 for(int grade:{0,1,2,4,5,6}){
  temp.grade=grade;
  for(int face:{1,2,3,4,5,6,8,9,10,13})for(int level=1;level<=2;++level){
   const string base=fmt("T_FamMouth_STANDBY_A_TYPEA_%02d_A%d",face,level);
   request(base);
   if(face==3)for(int variant:{1,2})request(base+fmt("_V%d",variant));
  }
 }
 for(int n:{1,3,5,8,11,14})request(fmt("T_GLASS_A_TYPEA_START_%04d",n));
 int values=0;
 for(int n=0;n<10;n++){
  u32 id=tag(fmt("digit%d",n));auto* score=temp.get(id);
  auto* value=temp.get(id,Art::Variant::GlassValue);
  if(score&&value&&score->handle&&value->handle&&score->handle!=value->handle&&
     score->w==value->w&&score->h==value->h&&temp.get(id)==score)++values;
 }
 temp.bank.file.swap(original);
 const bool ok=ready==requested&&requested==150&&values==10&&!temp.missing;
 log("Glass labels: %d / 10 distinct from score digits with file detached",values);
 log("Small art: %d / %d mouth and shuffle images ready with file detached",ready,requested);
 temp.close();
 return ok;
}
}
