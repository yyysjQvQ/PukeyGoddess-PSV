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
  gpu::quad(*t,-dx,-dy,W+2*dx,H+2*dy,tint,0,0,0,t->w,t->h);
#else
  gpu::quad(*t,-dx,-dy,W+2*dx,H+2*dy,tint,0,0,t->h,t->w,-t->h);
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
// Only the authored drink and score transitions use the panel-sized
// lens. Card actions are drawn directly with no resampling.
void Paint::compose(float push){
 auto* t=gpu::resolveLens();
 if(push>0){sipLens(t,push);return;}
 if(!t)return;
 if(push<0){
  // The cut to the board has a short radial streak. Bottle labels and
  // dialogue are drawn after this pass, as in the original score cut.
  constexpr int taps=2;
  for(int j=0;j<taps;j++){
   // The PC board starts about 8 percent larger and returns to its
   // final size before the last of the motion streak has faded.
   float k=-.086f*push*push*push+(j-.5f*(taps-1))*push*.052f;
   float x=W*.5f*k,y=H*.5f*k;
   u32 weight=rgb(255,255,255,255/(j+1));
#ifdef __vita__
   gpu::quad(*t,-x,-y,W+2*x,H+2*y,weight,0,0,0,t->w,t->h);
#else
   gpu::quad(*t,-x,-y,W+2*x,H+2*y,weight,0,0,t->h,t->w,-t->h);
#endif
  }
  return;
 }
}
