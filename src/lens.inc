// The PC drink effect is tied to the player's served alcohol, independent
// of the bartender's reaction. Screen offsets are measured on the board
// 250 px to the right of centre at 960 x 540. The subsequent warm wash lasts
// longer than the colour separation, and does not cover the player's hand.
struct SipKey {float frame,r,g,b,glow;};
static SipKey sipLight(float seconds){
 static constexpr SipKey keys[]={
  {21,0,0,0,0},{22,9.3f,14.8f,21,.07f},{23,4.8f,12.9f,21.8f,.08f},
  {25,0,10.3f,21.6f,.12f},{27,-4.2f,7.2f,19.9f,.23f},
  {29,-7.2f,4.2f,16.9f,.44f},{31,-6.3f,2.8f,12.9f,.60f},
  {34,-3.5f,.8f,5.2f,1},{37,-1.2f,0,1.7f,1},{40,0,0,0,.98f},
  {45,0,0,0,.85f},{49,0,0,0,.68f},{53,0,0,0,.45f},{59,0,0,0,.1f},{61,0,0,0,0}
 };
 float n=seconds*30;
 for(unsigned i=1;i<sizeof(keys)/sizeof(*keys);i++){
  const auto& l=keys[i-1];const auto& r=keys[i];
  if(n<=r.frame){
   float t=sat((n-l.frame)/(r.frame-l.frame));
   return {n,mix(l.r,r.r,t),mix(l.g,r.g,t),mix(l.b,r.b,t),mix(l.glow,r.glow,t)};
  }
 }
 return {};
}
static void sipLens(Tex* t,float seconds){
 auto e=sipLight(seconds);
 if(!t){
  // Fallback when no offscreen surface was allocated.
  gpu::rect(0,0,W,H,alpha(rgb(137,101,108),e.glow*.40f));return;
 }
 auto layer=[&](float offset,u32 tint){
  float dx=offset*W/500.f,dy=offset*H/500.f;
#ifdef __vita__
  gpu::quad(*t,-dx,-dy,W+2*dx,H+2*dy,tint,0,0,0,W,H);
#else
  gpu::quad(*t,-dx,-dy,W+2*dx,H+2*dy,tint,0,0,H,W,-H);
#endif
 };
 // Approximate the original filmic response using one tint and a small
 // black-level lift. The long tail needs only one sample per pixel.
 float k=e.glow;
 int red=255-int(65*k),green=255-int(119*k),blue=255-int(105*k);
 if(e.frame<40){
  layer(e.g,rgb(0,green,0));
  gpu::additive(true);
  layer(e.r,rgb(red,0,0));
  layer(e.b,rgb(0,0,blue));
 }else{
  layer(0,rgb(red,green,blue));
  gpu::additive(true);
 }
 gpu::rect(0,0,W,H,rgb(int(51*k),int(46*k),int(49*k)));
 gpu::additive(false);
}
// Keep the text, first-person hands and action film at panel resolution.
// Only the view through the lens includes the world, board, actor and cups.
void Paint::compose(float push,float focus,float blur){
 auto* t=gpu::resolveLens();
 if(push>0){sipLens(t,push);return;}
 if(!t){
  if(push==0)rect(0,0,W,H,alpha(rgb(4,0,9,65),focus));
  return;
 }
 if(push<0){
  // The cut to the board has a short radial streak. Bottle labels and
  // dialogue are drawn after this pass, as in the original score cut.
  for(int j=0;j<8;j++){
   float k=(j-3.5f)*push*.035f;
   float x=W*.5f*k,y=H*.5f*k;
   u32 weight=rgb(255,255,255,255/(j+1));
#ifdef __vita__
   gpu::quad(*t,-x,-y,W+2*x,H+2*y,weight,0,0,0,W,H);
#else
   gpu::quad(*t,-x,-y,W+2*x,H+2*y,weight,0,0,H,W,-H);
#endif
  }
  return;
 }
 // Draw the reduced image on a curved grid. The middle of the
 // lens magnifies slightly and the windows bend inwards near the corners.
 constexpr int nx=32,ny=18;
 constexpr float scale=.5f;
 float rim=.55f/scale+1.67f*blur;
 auto point=[&](int col,int row){
  float x=float(col)/nx-.5f,y=float(row)/ny-.5f;
  float k=mix(1.f,.873f+2.91f*(x*x+y*y*(H*H/float(W*W))),focus);
  float u=clamp(.5f+x*k,rim/W,1.f-rim/W);
  float v=clamp(.5f+y*k,rim/H,1.f-rim/H);
#ifndef __vita__
  v=1.f-v;
#endif
  return Vtx{W*(.5f+x),H*(.5f+y),.5f,u*scale,v*scale};
 };
 const int tone=int(255-53*focus);
 // Preserve all four bilinear samples, including the original accumulated
 // offsets and blend weights, on both backends.
 constexpr float offset[4][2]={{-.67f,-1.62f},{1.62f,-.67f},{.67f,1.62f},{-1.62f,.67f}};
 const int taps=blur>.05f?4:1;
 gpu::LensTap pass[4]{};
 for(int n=0;n<taps;n++){
  pass[n].du=blur*scale*(offset[n][0]-(n?offset[n-1][0]:0.f))/W;
  pass[n].dv=blur*scale*(offset[n][1]-(n?offset[n-1][1]:0.f))/H;
  pass[n].color=rgb(tone,tone,min(255,tone+2),255/(n+1));
 }
#ifdef __vita__
 Vtx points[(nx+1)*(ny+1)];
 for(int j=0;j<=ny;++j)for(int i=0;i<=nx;++i)points[j*(nx+1)+i]=point(i,j);
 gpu::lensGrid(*t,points,nx,ny,pass,taps);
#else
 Vtx strip[nx*6];
 for(int j=0;j<ny;j++){
  Vtx a=point(0,j),b=point(0,j+1);
  for(int i=1,n=0;i<=nx;i++){
   Vtx c=point(i,j),d=point(i,j+1);
   strip[n++]=a;strip[n++]=c;strip[n++]=d;
   strip[n++]=a;strip[n++]=d;strip[n++]=b;
   a=c;b=d;
  }
  for(int n=0;n<taps;n++){
   for(auto&v:strip){v.u+=pass[n].du;v.v+=pass[n].dv;}
   gpu::glyphs(*t,strip,nx*6,pass[n].color);
  }
 }
#endif
 img("vignette",0,0,W,H,alpha(rgb(0,0,0,248),focus));
 center("shade",145,272,548,291,alpha(rgb(0,0,0,240),focus),.5f*Pi);
 center("shade",815,272,548,291,alpha(rgb(0,0,0,240),focus),-.5f*Pi);
}
