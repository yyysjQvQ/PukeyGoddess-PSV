// Cache the default uniform bytes produced by GXM, not approximated
// colours. The texture shaders use the same tint parameter for additive,
// alpha and opaque draws. Published cells are never changed or recycled.
// The ordinary per-draw ring remains the fallback on a bucket collision.
namespace fixedData{
constexpr unsigned bits=10,sets=1u<<bits,ways=4,stride=64;
constexpr unsigned capacity=sets*ways;
constexpr unsigned bytes=capacity*stride+4096;
struct Key{
 u32 word[4];
 bool operator==(const Key& k)const{return !memcmp(word,k.word,sizeof(word));}
};
struct Set{
 Key keys[ways];
 unsigned used;
};
static Set table[sets]{};
static SceUID uid=-1;
static u8* data=nullptr;
static float ortho[16];
static bool enabled=false;
#ifdef PGST_GXM_AUDIT
static unsigned hits=0,entries=0,misses=0;
#endif
static void init(){
 if(!_vita2d_textureVertexProgram||!_vita2d_textureTintFragmentProgram||
    !_vita2d_textureWvpParam||!_vita2d_textureTintColorParam)return;
 const auto* v=sceGxmVertexProgramGetProgram(_vita2d_textureVertexProgram);
 const auto* f=sceGxmFragmentProgramGetProgram(_vita2d_textureTintFragmentProgram);
 if(!v||!f)return;
 const unsigned iv=sceGxmProgramGetDefaultUniformBufferSize(v);
 const unsigned ic=sceGxmProgramGetDefaultUniformBufferSize(f);
 if(!iv||!ic||iv>64||ic>stride/4)return;
 void* base=nullptr;
 SceUID block=sceKernelAllocMemBlock("PGST.uniforms",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE,bytes,nullptr);
 if(block<0)return;
 if(sceKernelGetMemBlockBase(block,&base)<0||!base||(uintptr_t(base)&4095)||
    sceGxmMapMemory(base,bytes,SCE_GXM_MEMORY_ATTRIB_READ)<0){
  sceKernelFreeMemBlock(block);return;
 }
 uid=block;data=static_cast<u8*>(base);
 memset(data,0,bytes);
 memcpy(ortho,_vita2d_ortho_matrix,sizeof(ortho));
 enabled=sceGxmSetUniformDataF(data,_vita2d_textureWvpParam,0,16,ortho)>=0;
 log("GXM constant storage: %d, projection=%u tint=%u",int(enabled),iv,ic);
}
static void close(){
#ifdef PGST_GXM_AUDIT
 log("GXM constant colors: hits=%u cells=%u collisions=%u",hits,entries,misses);
#endif
 enabled=false;
 if(data){
  checked("uniform unmap",sceGxmUnmapMemory(data));
  sceKernelFreeMemBlock(uid);
  data=nullptr;uid=-1;
  for(auto& bucket:table)bucket.used=0;
 }
}
static void projection(){
 if(enabled&&!memcmp(ortho,_vita2d_ortho_matrix,sizeof(ortho))){
  if(sceGxmSetVertexDefaultUniformBuffer(ctx,data)>=0)return;
  enabled=false;
 }
 void* block=nullptr;
 sceGxmReserveVertexDefaultUniformBuffer(ctx,&block);
 checked("projection",sceGxmSetUniformDataF(block,_vita2d_textureWvpParam,0,16,_vita2d_ortho_matrix));
}
static inline void unpack(u32 c,float* out){
 for(unsigned j=0;j<4;j++)out[j]=float((c>>(8*j))&255)/255.f;
}
// An exact four-word key keeps lighting values above 1.0 as well as
// subtle differences between the shelves. Never quantize an exposure.
static void tint(const float* light,u32 rgba=0){
 float value[4];
 if(enabled){
  Key k{};
  unsigned hash=rgba;
  if(light){
   memcpy(k.word,light,sizeof(k.word));
   hash=k.word[0]^(k.word[1]*0x9e3779b1u)^(k.word[2]*0x85ebca6bu)^(k.word[3]*0xc2b2ae35u);
  }else{
   // Distinguish packed colour from finite floating-point exposures.
   k.word[0]=rgba;k.word[1]=0xffffffffu;
  }
  unsigned index=(hash*0x9e3779b1u)>>(32-bits);
  Set* bucket=&table[index];
  auto find=[&](){
   unsigned i=0;
   while(i<bucket->used&&!(bucket->keys[i]==k))++i;
   return i;
  };
  unsigned i=find();
  if(i==ways){
   // The first bucket never shrinks, so a displaced key always has
   // the same two candidate sets. Bound worst-case search on long runs.
   index=((hash^(hash>>16))*0x85ebca6bu)>>(32-bits);
   bucket=&table[index];i=find();
  }
  if(i<ways){
   u8* cell=data+4096+(index*ways+i)*stride;
   if(i==bucket->used){
    if(!light)unpack(rgba,value);
    if(sceGxmSetUniformDataF(cell,_vita2d_textureTintColorParam,0,4,light?light:value)<0){
     enabled=false;
     return tint(light,rgba);
    }
    bucket->keys[i]=k;++bucket->used;
#ifdef PGST_GXM_AUDIT
    ++entries;
#endif
   }
#ifdef PGST_GXM_AUDIT
   else ++hits;
   alignas(64) u8 expected[stride]{};
   if(!light)unpack(rgba,value);
   checked("reference tint",sceGxmSetUniformDataF(expected,_vita2d_textureTintColorParam,0,4,light?light:value));
   if(memcmp(expected,cell,stride))fault("changed uniform",-1);
#endif
   if(sceGxmSetFragmentDefaultUniformBuffer(ctx,cell)>=0)return;
   enabled=false;
  }
#ifdef PGST_GXM_AUDIT
  else ++misses;
#endif
 }
 if(!light)unpack(rgba,value);
 void* block=nullptr;
 sceGxmReserveFragmentDefaultUniformBuffer(ctx,&block);
 checked("tint",sceGxmSetUniformDataF(block,_vita2d_textureTintColorParam,0,4,light?light:value));
}
}
