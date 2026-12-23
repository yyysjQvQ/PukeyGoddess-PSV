#include "game.hpp"
namespace pg {
int Game::padIndex(u32 action)const{
 if(!keyHints||cleanView||leaving||loadPending)return -1;
 switch(action){
 case Ok:return opts.swap?1:0;
 case Back:return opts.swap?0:1;
 case Square:return 2;
 case Tri:return 3;
 case Left:return 4;
 case Right:return 5;
 case Up:return 6;
 case Down:return 7;
 default:return -1;
 }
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
constexpr int pitch=32,count=8;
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
// All eight system glyphs live on one immutable 32 KiB surface. A simple
// signed-distance stroke gives a crisp mark after scaling to the menu.
void Game::setupMarks(){
 if(padAtlas.handle||!gpu::create(padAtlas,count*pitch,pitch))return;
 constexpr u32 cap[]={rgb(131,207,255),rgb(255,116,137),rgb(255,155,221),rgb(94,255,194)};
 vector<u32> pixels(count*pitch*pitch);
 for(int i=0;i<count;i++)for(int y=0;y<pitch;y++)for(int x=0;x<pitch;x++){
  const float a=x-15.5f,b=y-15.5f,r=sqrtf(a*a+b*b);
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
void Game::padMark(u32 action,float cx,float cy,float size,float opacity){
 const int tile=padIndex(action);
 if(tile<0||opacity<=0)return;
 if(!padAtlas.handle){
  static const char* const legend[]={"×","○","□","△","←","→","↑","↓"};
  label(legend[tile],cx,cy-size*.48f,size*.83f,alpha(white,opacity),1,size);
  return;
 }
 float x=floorf(cx-size*.5f+.5f),y=floorf(cy-size*.5f+.5f);
 gpu::quad(padAtlas,x,y,size,size,alpha(white,opacity),0,tile*pitch,0,pitch,pitch);
}
}

