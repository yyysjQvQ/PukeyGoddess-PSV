// Combine the fixed parts of the wine-red table at their original
// 480 x 272 sampling grid. No character, HUD, card or text is baked.
// The moving smoke, drunk tint and independent top shade remain live.
// Missing, differently shaped or trimmed assets keep the original path.
void Art::prepareRedEdge(){
 if(redEdge.handle)return;
 auto read=[&](Bytes& out,const char* name,int w,int h){
  if(!bank.bytes(tag(name),packed)||packed.size()<=8||get16(packed.data())!=w||
     get16(packed.data()+2)!=h||get32(packed.data()+4))return false;
  out.resize(4*w*h);
  return decompress(packed.data()+8,packed.size()-8,out.data(),out.size());
 };
 Bytes grain,screen,edge,veins,shade;
 if(!read(grain,"lookGrain",256,256)||!read(screen,"lookScreen",480,270)||
    !read(edge,"stageEdge1",480,272)||!read(veins,"lookEdge",480,270)||
    !read(shade,"shade",256,256))return;
 for(int y=0;y<256;++y)for(int x=0;x<256;++x)
  if(shade[4*(y*256+x)+3]!=shade[4*y*256+3]||grain[4*(y*256+x)+3]!=255)return;
 for(int j=0;j<480*270;++j){
  const u8* a=&screen[j*4],*b=&veins[j*4];
  if(a[0]!=248||a[1]!=61||a[2]!=163||b[0]!=206||b[1]!=133||b[2]!=250)return;
 }
 for(int y=0;y<272;++y){
  const float v=clamp((y+.5f)*270.f/272.f-.5f,0.f,269.f);
  const int row=int(v),next=min(row+1,269);
  const int sy=clamp(int((y*2+1)*256.f/(H+28)),0,255);
  float lower=0;
  if(y*2+1>H-142){
   const float k=clamp((y*2+1-H+142)*256.f/142.f-.5f,0.f,255.f);
   const int a=int(k);
   lower=mix(float(shade[a*1024+3]),float(shade[min(a+1,255)*1024+3]),k-a)*41.f/65025.f;
  }
  for(int x=0;x<480;++x){
   auto opacity=[&](const Bytes& f){
    return mix(float(f[(480*row+x)*4+3]),float(f[(480*next+x)*4+3]),v-row);
   };
   u8* p=&edge[(480*y+x)*4];
   const u8* g=&grain[(sy*256+int((2*x+1)*256.f/(W+32)))*4];
   float a=7.f/255.f,r=a*g[0],green=a*g[1],b=a*g[2];
   auto over=[&](float t,float cr,float cg,float cb){
    r+=t*(cr-r);green+=t*(cg-green);b+=t*(cb-b);a+=t*(1.f-a);
   };
   over(opacity(screen)*48.f/65025.f,248.f*251/255,61.f*104/255,163.f*121/255);
   over(p[3]/255.f,p[0],p[1],p[2]);
   over(opacity(veins)*58.f/65025.f,206.f*226/255,133.f*168/255,250.f*188/255);
   over(lower,16,0,12);
   auto value=[&](float c){return u8(min(255.f,c/a+.5f));};
   p[0]=value(r);p[1]=value(green);p[2]=value(b);p[3]=u8(a*255+.5f);
  }
 }
 if(!gpu::create(redEdge,480,272,false,true))return;
 gpu::upload(redEdge,edge.data(),480,272);
#ifndef __vita__
 redEdge.sourceID=tag("stageEdge1");redEdge.kind='A';
#endif
 bytes+=480*272*4;peak=max(bytes,peak);
}
