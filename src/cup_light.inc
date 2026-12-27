// The emissive T_MAT_CIRCLE is about 62 x 18 pixels on the front-facing
// table. Prepare an isotropic mask so it can turn before being projected.
// Keep the engraved lines and their halo in one upload and one draw.
static void prepareCupLight(u8* rgba,int& w,int& h){
 constexpr int source=290,side=80,core=56,pad=(side-core)/2,n=side*side;
 if(w!=source||h!=source)return;
 static_assert(7*n<=4*source*source,"room for filtered masks");
 std::array<u8,n> ink{};
 for(int y=0;y<core;y++){
  int y0=(y*source+core/2)/core,y1=((y+1)*source+core/2)/core;
  for(int x=0;x<core;x++){
   int x0=(x*source+core/2)/core,x1=((x+1)*source+core/2)/core;
   int sum=0,count=(x1-x0)*(y1-y0);
   for(int row=y0;row<y1;row++){
    const u8* scan=rgba+4*row*source;
    for(int col=x0;col<x1;col++)sum+=scan[col*4+3];
   }
   ink[(y+pad)*side+x+pad]=u8((sum+count/2)/count);
  }
 }
 // Reuse the tail of the decoded CPU image after reading its last texel.
 // The transparent margin exceeds the radius of all six filter passes.
 auto* fine=rgba+4*n;auto* soft=fine+n;auto* row=soft+n;
 memset(fine,0,3*n);
 for(int pass=0;pass<6;pass++){
  const u8* src=pass==0?ink.data():pass==1?fine:soft;
  u8* dst=pass==0?fine:soft;
  for(int i=1;i<n-1;i++)row[i]=u8((src[i-1]+2*src[i]+src[i+1]+2)/4);
  for(int i=side;i<n-side;i++)dst[i]=u8((row[i-side]+2*row[i]+row[i+side]+2)/4);
 }
 for(int y=0;y<side;y++)for(int x=0;x<side;x++){
  int i=y*side+x;
  float u=(x-39.5f)/28.f,v=(y-39.5f)/28.f;
  float d=(sqrtf(u*u+v*v)-.78f)/.64f,falloff=max(0.f,1.f-d*d);
  int a=min(255,(30*fine[i]+36*soft[i]+16)/32+int(31.f*falloff*falloff+.5f));
  u8* out=rgba+4*i;
  out[0]=255;out[1]=250;out[2]=255;out[3]=u8(a);
 }
 w=side;h=side;
}
