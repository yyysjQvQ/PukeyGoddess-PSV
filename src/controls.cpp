#include "game.hpp"
namespace pg {
void Game::mapInput(Input&in,Repeat& rep,float dt){
 const u32 raw=in.held&4095u;
 if(waitForRelease){
  rep=Repeat{};in.held=in.pressed=in.raw=0;
  if(!raw)waitForRelease=false;
  return;
 }
 in.raw=raw;
 if(bindingTime>0){rep=Repeat{};in.held=in.pressed=0;return;}
 in.held=device.pad.decode(raw);
 // Navigate with the left stick even if the D-pad was reassigned.
 if(screen!=Screen::Explore||layer!=Layer::None){
  if(in.lx<-.65f)in.held|=Left;
  if(in.lx>.65f)in.held|=Right;
  if(in.ly<-.65f)in.held|=Up;
  if(in.ly>.65f)in.held|=Down;
 }
 rep.apply(in,dt);
}
static int tileOf(u32 key){
 switch(key){
  case Ok:return 0;case Back:return 1;case Square:return 2;case Tri:return 3;
  case Left:return 4;case Right:return 5;case Up:return 6;case Down:return 7;
  case L:return 8;case R:return 9;case Start:return 10;case Select:return 11;
  default:return -1;
 }
}
string Game::keyName(u32 action)const{
 static const char* const legend[]={"×","○","□","△","←","→","↑","↓","L","R","START","SELECT"};
 int tile=tileOf(device.pad.physical(action));
 return tile<0?"?":legend[tile];
}
int Game::padIndex(u32 action)const{
 if((!keyHints&&panel!=SettingsPanel::Bindings)||cleanView||leaving||loadPending)return -1;
 return tileOf(device.pad.physical(action));
}
u32 Game::palmKey(int side)const{
 if(!keyHints||cleanView||leaving||loadPending||layer!=Layer::None)return 0;
 if(screen==Screen::Battle){
  switch(phase){
  case Phase::Bottle:
   if(bottleFocus>=0)return 0; // the button now closes the detail view
   break;
  case Phase::Rules:
   if(ruleIntro())return 0;
   break;
  case Phase::Hand:return side?(duelReady?Ok:Square):0u;
  case Phase::Discard:
   if(!side||discarding()||d.count<=d.handMax||discardCount!=d.count-d.handMax)return 0;
   return duelReady?Ok:Square;
  default:return 0;
  }
  // Square is a direct reroll. Confirm follows the actual focus. Never
  // put Confirm on accepting while pressing it would spend coins instead.
  if(!side)return Square;
 }else if(screen==Screen::Ending){
  if(!started||endAction>=0||endingReadyAge()<0)return 0;
  if(ending>=9)return side?0u:u32(Ok);
 }else if(screen!=Screen::Soul&&screen!=Screen::Script)return 0;
 return sel==side?Ok:(side?Right:Left);
}
namespace {
constexpr int pitch=32,count=10;
float segment(float x,float y,float a,float b,float c,float d){
 x-=a;y-=b;c-=a;d-=b;
 float t=sat((x*c+y*d)/(c*c+d*d));
 x-=c*t;y-=d*t;return sqrtf(x*x+y*y);
}
float stroke(int tile,float x,float y,float r){
 if(tile==0)return min(segment(x,y,-6,-6,6,6),segment(x,y,-6,6,6,-6))-1.65f;
 if(tile==1)return fabsf(r-7.65f)-1.48f;
 if(tile==2)return fabsf(max(fabsf(x),fabsf(y))-6.72f)-1.40f;
 if(tile==3)return min(segment(fabsf(x),y,0,-8.6f,8.35f,6.1f),segment(x,y,-8.35f,6.1f,8.35f,6.1f))-1.36f;
 if(tile>=6)std::swap(x,y);
 if(tile==4||tile==6)x=-x;
 return min(segment(x,y,-7.2f,0,7.2f,0),segment(x,fabsf(y),.6f,6.45f,7.2f,0))-1.58f;
}
}
// Gold cup and closed lock share the controls atlas. The artwork is
// independent of button mappings and does not depend on font coverage.
static u32 badgePixel(float x,float y,bool earned){
 const float u=fabsf(x),r=sqrtf(x*x+y*y);
 const float line=sat(1.13f-fabsf(r-13.35f));
 float shape;
 if(earned){
  const float bowl=max(max(y-2.8f,-8.6f-y),u-6.15f+.073f*(y+8)+.39f*max(0.f,y+2.9f));
  const float foot=min(segment(x,y,0,2,0,8),segment(u,y,0,8,4,8))-1.22f;
  const float handle=max(max(fabsf(sqrtf((u-5.3f)*(u-5.3f)+(y+3)*(y+3))-4.f)-.92f,4.6f-u),-7.9f-y);
  shape=min(min(bowl,foot),handle);
  shape=max(shape,.67f-fabsf(y+5.7f));
 }else{
  const float shackle=max(fabsf(sqrtf(x*x+min(0.f,y+4)*min(0.f,y+4))-4.3f)-1.12f,y+1);
  shape=min(shackle,max(u-6.35f,fabsf(y-3)-4.95f));
  shape=max(shape,1.35f-segment(x,y,0,2,0,4.4f));
 }
 const float light=max(line*.79f,sat(.5f-shape));
 const u32 fg=earned?rgb(255,218,139):rgb(189,166,193);
 const u32 bg=earned?rgb(65,32,28):rgb(28,18,33);
 auto ch=[&](int bit){return int(mix(float((bg>>bit)&255),float((fg>>bit)&255),light)+.5f);};
 return rgb(ch(0),ch(8),ch(16),int(255*sat(15.6f-r)));
}
// All glyphs live on one immutable 40 KiB surface.
void Game::setupMarks(){
 if(padAtlas.handle||!gpu::create(padAtlas,count*pitch,pitch))return;
 constexpr u32 cap[]={rgb(131,207,255),rgb(255,116,137),rgb(255,155,221),rgb(94,255,194)};
 vector<u32> pixels(count*pitch*pitch);
 for(int i=0;i<count;i++)for(int y=0;y<pitch;y++)for(int x=0;x<pitch;x++){
  const float a=x-15.5f,b=y-15.5f,r=sqrtf(a*a+b*b);
  if(i>=8){pixels[y*count*pitch+i*pitch+x]=badgePixel(a,b,i==8);continue;}
  const float solid=sat(15.45f-r),rim=sat(r-12.72f);
  const float pen=sat(.5f-stroke(i,a,b,r));
  u32 tint=i<4?cap[i]:paper;
  auto channel=[&](int bit){
   float base=float((rgb(19,12,25)>>bit)&255)+max(0.f,-b)*1.5f;
   float edge=float((rgb(222,212,222)>>bit)&255)-b*1.95f;
   return int(mix(mix(base,edge,rim),float((tint>>bit)&255),pen)+.5f);
  };
  pixels[y*count*pitch+i*pitch+x]=rgb(channel(0),channel(8),channel(16),int(255*solid+.5f));
 }
 gpu::upload(padAtlas,reinterpret_cast<const u8*>(pixels.data()),padAtlas.w,padAtlas.h);
}
void Game::medal(bool unlocked,float x,float y,float size,float opacity){
 if(!padAtlas.handle||opacity<=0)return;
 gpu::quad(padAtlas,x-size*.5f,y-size*.5f,size,size,alpha(white,opacity),0,(unlocked?8:9)*pitch,0,pitch,pitch);
}
void Game::padMark(u32 action,float cx,float cy,float size,float opacity){
 const int tile=padIndex(action);
 if(tile<0||opacity<=0)return;
 if(tile>=8){
  // Short rectangular keycaps remain legible on either palm.
  float w=tile<=9?size:1.55f*size,h=.76f*size;
  p.rect(cx-w*.5f,cy-h*.5f,w,h,alpha(paper,opacity));
  p.rect(cx-w*.5f+1,cy-h*.5f+1,w-2,h-2,alpha(ink,opacity));
  const float z=tile<=9?size*.57f:size*.39f;
  p.text(keyName(action),cx,cy-z*.56f,z,alpha(white,opacity),1,w-2);
  return;
 }
 if(!padAtlas.handle){
  label(keyName(action),cx,cy-size*.48f,size*.83f,alpha(white,opacity),1,size);
  return;
 }
 float x=floorf(cx-size*.5f+.5f),y=floorf(cy-size*.5f+.5f);
 gpu::quad(padAtlas,x,y,size,size,alpha(white,opacity),0,tile*pitch,0,pitch,pitch);
}
}
