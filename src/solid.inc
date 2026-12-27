// A fully opaque tint times a fully opaque texture does not need the
// destination colour. Use the same registered shader source and attributes
// as vita2d, with blending disabled. Alpha, additive and unverified materials
// always keep their original program.
struct OpaqueShader {
 SceGxmShaderPatcher* patcher=nullptr;
 SceGxmShaderPatcherId id=nullptr;
 SceGxmFragmentProgram* regular=nullptr;
 SceGxmFragmentProgram* pass=nullptr;
 void init(SceGxmFragmentProgram* input,bool raw=false){
  patcher=vita2d_get_shader_patcher();
  regular=input;
  if(!patcher||!regular||!_vita2d_textureVertexProgram)return;
  auto* frag=sceGxmFragmentProgramGetProgram(regular);
  auto* vertex=sceGxmVertexProgramGetProgram(_vita2d_textureVertexProgram);
  if(!frag||!vertex)return;
  if(raw){
   if(sceGxmProgramGetDefaultUniformBufferSize(frag))return;
   bool source=false;
   for(unsigned i=0;i<sceGxmProgramGetParameterCount(frag);++i){
    auto* parameter=sceGxmProgramGetParameter(frag,i);
    if(!parameter)return;
    if(sceGxmProgramParameterGetCategory(parameter)==SCE_GXM_PARAMETER_CATEGORY_SAMPLER){
     if(source||sceGxmProgramParameterGetResourceIndex(parameter)!=0)return;
     source=true;
    }
   }
   if(!source)return;
  }
  SceGxmShaderPatcherId registered=nullptr;
  if(sceGxmShaderPatcherRegisterProgram(patcher,frag,&registered)<0||!registered)return;
  id=registered;
  SceGxmFragmentProgram* shader=nullptr;
  if(sceGxmShaderPatcherCreateFragmentProgram(patcher,id,SCE_GXM_OUTPUT_REGISTER_FORMAT_UCHAR4,
     SCE_GXM_MULTISAMPLE_NONE,nullptr,vertex,&shader)>=0&&shader)pass=shader;
 }
 void close(){
  if(pass)checked("solid program release",sceGxmShaderPatcherReleaseFragmentProgram(patcher,pass));
  if(id)checked("solid unregister",sceGxmShaderPatcherUnregisterProgram(patcher,id));
  *this={};
 }
};
static struct SolidProgram:OpaqueShader {
 bool enabled=false;
 OpaqueShader copy;
 void init(){
  OpaqueShader::init(_vita2d_textureTintFragmentProgram);
  if(pass)copy.init(_vita2d_textureFragmentProgram,true);
 }
 void close(){
  copy.close();
  OpaqueShader::close();enabled=false;
 }
 SceGxmFragmentProgram* select(bool opaque)const{
  if(opaque&&enabled&&pass&&_vita2d_textureTintFragmentProgram==regular){
#if defined(PGST_PROBE)||defined(PGST_GXM_AUDIT)
   ++solidDraws;
#endif
   return pass;
  }
  return _vita2d_textureTintFragmentProgram;
 }
} solid;
