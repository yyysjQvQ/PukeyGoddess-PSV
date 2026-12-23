#include "game.hpp"
#include "panel_layout.inc"
#include "board_mesh.inc"
namespace pg {
using P=Phase;
#include "board.inc"

namespace {
// The board counts each side independently. Very large changes (e.g. 99)
// use the same timeline with a shorter interval between ticks.
float scoreExtra(int delta){return .1375f*clamp(abs(delta)-1,0,8);}
float scoreInterval(int count){return count<=5?.21f:min(.2f,(.8f+scoreExtra(count)*.44f)/max(1,count-1));}
float scoreTick(int from,int to,float clock){
 if(clock<0||from==to)return float(from);
 int n=abs(to-from);
 int step=min(n,1+int((clock+.0001f)/scoreInterval(n)));
 return float(from+(to>from?step:-step));
}
int boardIcon(int rule){
 switch(rule){
  case Twice:return 1;case Triple:return 2;case Water:return 3;
  case Spirit:return 5;case Astar:return 6;case Ban:return 8;
  case EndTimes:return 9;case Limit:return 10;default:return 0;
 }
}
// Coordinates are in the projected area of SM_Board01. The right edge
// sits nearer the camera, with the skull in front of the wooden frame.
struct Board {
 Paint& p;
 float cx,cy,k,slope,rock,sx=1;
 const Camera* mesh=nullptr;bool rear=false;
 Vtx point(float x,float y,float u=0,float v=0)const{
  if(mesh){
   float px=0,py=0,scale=0;
   Vec plane={(x-152.f)*(rear?-.153f:.153f),rear?boardMesh::rear:boardMesh::front,5.f+(200.f-y)*.151f};
   mesh->project(plane,px,py,scale);
   return {px,py+1.f,.5f,u,v};
  }
  float a=x/304.f;
  float zoom=1.f/(1.f+slope*(.5f-a));
  float px=(x-152.f-76.f*slope)*k*zoom*sx;
  float py=(y-200.f)*k*zoom;
  return {cx+px-rock*py,cy+py+rock*px,.5f,u,v};
 }
 void area(const char* key,float l,float t,float r,float b,u32 tint,
           float u=0,float v=0,float right=1,float bottom=1){
  if(!(tint>>24)||b<=t||r<=l)return;
  auto* tex=p.art.get(tag(key));if(!tex)return;
  Vtx a=point(l,t,u,v),q=point(r,t,right,v),d=point(r,b,right,bottom),s=point(l,b,u,bottom);
  Vtx verts[]={a,q,d,a,d,s};
  gpu::glyphs(*tex,verts,6,tint);
 }
 void dark(float l,float t,float r,float b,u32 tint){
  // The white centre of the game's BoardTube bake is also a solid mask.
  area("tube",l,t,r,b,tint,.48f,.48f,.52f,.52f);
 }
 void wood(bool dark=false,bool warm=false){
  // Follow the same perspective on the wood and the carving. A second
  // full-width overlay previously doubled the edges of the eye sockets.
  for(int j=0;j<8;j++){
   float u=j*.125f,r=u+.125f;
   area("meterHead",u*304,0,r*304,116,dark?rgb(4,2,4):warm?rgb(40,8,32):rgb(71,47,75),u,0,r,116.f/120.f);
   area("meter",u*304,116,r*304,400,dark?rgb(5,2,4):warm?rgb(34,3,11):rgb(74,46,66),u,.29f,r,1);
  }
 }
};
} // namespace

float Game::playerScoreAt()const{return .75f+scoreExtra(d.femme-beforeF);}
float Game::scoreDuration()const{return playerScoreAt()+1.70f+scoreExtra(d.player-beforeP);}
float Game::scoreClock()const{return pt*(phaseLen>.01f?scoreDuration()/phaseLen:1.f);}
void Game::updateScore(){
 float seconds=scoreClock(),playerAt=playerScoreAt();
 visualF=scoreTick(beforeF,d.femme,seconds);
 visualP=scoreTick(beforeP,d.player,seconds-playerAt);
 for(int i=0;i<2;++i){
  if((scoreSound&(1<<i))||(i&&seconds<playerAt))continue;
  scoreSound|=1<<i;
  if(i?d.drinkP:d.drinkF)sound.se("JudgeBottleSlotin",70);
  int delta=i?d.player-beforeP:d.femme-beforeF;
  if(delta)sound.se(fmt(delta>0?"Baccuhs_NumberUp_%d":"Baccuhs_NumberDown_%d",clamp(abs(delta),1,9)),72);
 }
}
void Game::boardNumber(int value,float cx,float cy,float height,float width,bool glow,u32 tint,float sx,float angle){
 string s=fmt("%d",value);
 float sz=height*(4.f/3);
 float maxw=width;
 float fit=min(1.f,width/max(1.f,p.score.width(s,sz)));
 // Keep the cap and the current value on their own baselines. When a
 // third digit arrives, only the horizontal bearings need tightening.
 if(glow&&value>=100){sx*=fit;maxw=0;}else sz*=fit;
 float y=cy-sz*.5f;
 if(glow&&opts.effects){
  float spread=max(.75f,sz*.026f);
  p.center("soft",cx,cy,width*1.36f*sx,sz*1.5f,rgb(255,244,251,20));
  u32 halo=rgb(255,248,255,36);
  for(float sign:{-1.f,1.f}){
   p.score.draw(s,cx+sign*spread*sx,y,sz,halo,1,maxw,sx,0,angle);
   p.score.draw(s,cx,y+sign*spread,sz,halo,1,maxw,sx,0,angle);
  }
 }
 p.score.draw(s,cx,y,sz,tint,1,maxw,sx,0,angle);
}
void Game::drawBoard(float cx,float cy,float scale,float preview,const Camera* mesh,float angle){
 namespace l=panelLayout;
 const bool judging=screen==Screen::Battle&&phase==P::Judge&&preview<0;
 const bool result=afterMatchScene()&&preview<0;
 const bool red=run.look==2&&opts.effects;
 const bool redResult=result&&red;
 const bool warmResult=result&&opts.effects&&run.look==1;
 if(result&&angle)cx+=1.35f*sat(angle/.249f);
 const float seconds=judging?scoreClock():8.f;
 const float right=judging?seconds-playerScoreAt():8.f;
 float k=scale/1.8f;
 bool live=screen==Screen::Battle&&preview<0;
 bool closeGlass=live&&phase==Phase::Glass&&!seeTable();
 float nearShot=closeGlass?1.f:live&&phase==Phase::Reveal?1-pickupBlend():0;
 float rock=-.052f*nearShot;
 if(angle){rock=tanf(angle);k*=cosf(angle);}
 if(live){
  // Separate the centre of the physical frame from the face of the dial.
  // The cut to a glass tilts the mounting more than the other table shots.
  cx-=judging?1.f:mix(1.75f,.5f,nearShot);
  cy+=judging?1.6f:phase==Phase::Hand&&!seeTable()?2.35f:mix(.8f,4.f,nearShot);
 }
 if(judging&&opts.effects&&opts.animation){
  float beat=right>=0?right:seconds;
  int points=abs(right>=0?d.player-beforeP:d.femme-beforeF);
  float limit=min(1.25f,points*scoreInterval(points)+.12f);
  if(beat<limit)rock=sinf(beat*Pi*9.5f)*.029f*sat((limit-beat)*4);
 }
 // During a turn the board mesh has already been drawn. Project the
 // two labels, cap, icon and tubes onto that same moving surface.
 float sx=mesh?clamp(mesh->pos.y/213.5f,.01f,1.05f):(result?1.084f:1.f);
 Board board{p,cx,cy,k,judging?.076f:.094f,rock,sx,mesh};
 if(!mesh){
  p.center("shadow",cx,cy+31*k,422*k*sx,431*k,alpha(black,.52f));
  board.wood(red,warmResult);
 }
 // UI sits behind the carved nose. Keep its silhouette instead of
 // drawing the entire black field over the bottom of the skull.
 u32 backing=redResult?black:warmResult?rgb(8,0,2,254):rgb(8,5,10,250);
 board.dark(43,100,131,301,backing);
 board.dark(131,115,173,301,backing);
 board.dark(173,100,261,301,backing);
 board.area("barDivide",149.5f,116,154.5f,284,white);
 for(int i=0;i<2;++i){
  float q=preview>=0?preview:i?visualP:visualF;
  int lim=preview>=0?(i?run.maxDrunk(profile):run.famLimit()):i?d.cap:d.fcap;
  float level=q,pulse=0;
  if(judging&&opts.animation){
   int from=i?beforeP:beforeF,to=i?d.player:d.femme;
   float beat=i?right:seconds;
   if(beat>=0&&from!=to){
    // The test tubes fill in one pour. Only the numerical readout
    // increases step by step, with a brief expansion on each tick.
    float remain=1.f-sat(beat/.181f);
    level=mix(float(from),float(to),1-remain*remain*remain);
    float interval=scoreInterval(abs(to-from));
    float tick=beat-(abs(int(q)-from)-1)*interval;
    pulse=.29f*(1.f-sat(tick/min(.178f,interval)));
   }
  }
  float progress=sat(level/max(1,lim));
  float x=result?(i?274.5f:18.f):judging?(i?283.4f:25.f):(i?281.f:23.f);
  float tilt=result?sat(angle/.249f):0.f;
  x+=tilt*(i?-2.5f:2.f);
  float base=result?(i?354.f:363.f):judging?356.f:357.f;
  const float span=result?(i?254.f:263.f):judging?(i?258.5f:264.f):265.f;
  float top=base-progress*span;
  // Recesses run the full height of both wooden side pieces.
  board.dark(x-9,88,x+9,368,rgb(11,5,11));
  board.dark(x-7.5f,90,x+7.5f,366,redResult?black:rgb(54,36,39));
  board.area("tube",x-10,81,x+10,373,redResult?rgb(5,3,6,150):rgb(58,38,44,183));
  if(progress>.001f){
   // The second table's result camera clips the white in both tubes.
   // Preserve the original material and compensate its exposure here.
   const u32 glow=warmResult?(i?rgb(202,249,238):rgb(255,182,222)):liquidGlow[i];
   const u32 ink=warmResult?(i?rgb(31,199,150):rgb(255,46,163)):liquidInk[i];
   board.dark(x-6.75f,top,x+6.75f,base,red?l::redInk[i]:glow);
   if(!red){
    // MI_BoardLiquid uses the tube's fixed coordinates, not the height
    // of the current pour. The first drink stays in the pale lower band.
    // Ramp the original ink over its glow using the existing squared
    // alpha ramp. Clip at the free surface so a short fill never
    // introduces the strong colour of a full glass.
    const float deep=base-span*(i?.491f:.545f);
    const float clear=base-span*(i?.299f:.13f);
    const float head=max(deep,top);
    if(top<deep)board.dark(x-6.75f,top,x+6.75f,deep,ink);
    if(head<clear)board.area("shade",x-6.75f,head,x+6.75f,clear,ink,
                             .1f,sat((clear-head)/(clear-deep)),.9f,0.f);
   }
   if(opts.effects){
    float angle=time*barFlowSpeed+Pi*i,source=progress*barFlowScale*.71f;
    float u=.14f+.134f*sinf(angle*.36f),v=(.50f+.48f*cosf(angle*.41f))*(1-source);
    u32 vein=red?l::redVein[i]:i?liquidGlow[i]:liquidVein[i];
    board.area("flowField",x-6.5f,top,x+6.5f,base,alpha(vein,barFlowStrength*(red?.68f:i?.90f:1.04f)),u,v,u+.72f,v+source);
    for(int b=0;b<3;b++){
     float z=fmodf(time*.52f+b/barWaveLength+i*.21f,1.f);
     auto a=board.point(x+sinf(z*6.28f*barWaveFreq+b)*3.f,base-z*(base-top));
     p.center("shadow",a.x,a.y,4*k*sx,6*k,alpha(liquidInk[i],sinf(Pi*z)*.52f));
    }
   }
   // The lower end catches light even when the top has gone dark.
   if(red){
    if(i)board.dark(x-6.75f,top,x+6.75f,base,alpha(black,.11f));
    board.area("shade",x-6.75f,top,x+6.75f,base,alpha(l::redGlow[i],.94f),.1f,.02f,.9f,.975f);
   }
   else{
    // At the normal table distance the green side is in shadow.
    u32 glass=warmResult?(i?rgb(17,7,5,54):rgb(255,63,151,5)):
              i?(result?rgb(0,16,12,80):rgb(3,14,9,46)):
                result?rgb(188,53,162,28):rgb(76,55,43,54);
    board.dark(x-6.75f,top,x+6.75f,base,glass);
   }
   board.dark(x-6.5f,top,x+6.5f,min(base,top+2.6f),alpha(white,red?.18f:.14f));
   auto a=board.point(x,top);p.center("soft",a.x,a.y,k*23*sx,k*17,alpha(liquidGlow[i],red?.41f:.19f));
  }
  float gx=(i?206.f:98.f)-(live?(i?1.1f:2.f):0)+(result?(i?.04f:1.75f):0.f);
  float z=(angle?scale/1.8f:k)*(i?1.025f:.984f);
  auto labelAt=board.point(gx+tilt*2.7f,result?128.f:129.f);
  auto now=board.point(gx+tilt*(i?.7f:1.75f),179.6f),cap=board.point(gx,result&&!i?256.9f:255.7f);
  const char* text=i?"YOU":"FEMME";
  float labelScale=sx*(result?.947f:1.f);
  if(opts.effects){
   for(float d:{-.85f,.85f})p.title.draw(text,labelAt.x+d*z*sx,labelAt.y-10.1f*z,l::sideSize*z,rgb(255,255,255,150),1,76*z,labelScale,0,angle);
  }
  p.title.draw(text,labelAt.x,labelAt.y-10*z,l::sideSize*z,white,1,76*z,labelScale,0,angle);
  float size=q>=99.5f?l::boxW*1.358f:91.f;
  boardNumber(int(q+.5f),now.x,now.y,l::scoreSize*.75f*z*(1+pulse),size*z,true,white,sx,angle);
  const float lineW=mesh?70.f:l::lineW;
  board.area("barLine",gx-lineW*.5f,mesh?219:220,gx+lineW*.5f,mesh?231:220+l::lineH,redResult&&!i?rgb(255,154,168):white);
  boardNumber(lim,cap.x,cap.y,l::limitSize*.75f*z,82*z,true,white,sx,angle);
 }
 // BP_Board subscribes to OnFamRuleGaugeChanged. The three eye sockets
 // light in order right, left, centre. A new rule clears the gauge.
 bool offer=live&&(phase==P::Rules||phase==P::RulesPick||phase==P::Cutin);
 int eyes=preview>=0||offer?0:clamp(d.drinks,0,3);
 for(int n=0;n<eyes;++n){
  // Match the timed sphere events on BP_Board. At the end of the first,
  // second and third drink the flash occurs at successively later beats.
  constexpr float start[]={.14f,.30f,.49f};
  float x=n==0?175.f:n==1?129.8f:150.3f;
  float y=n<2?58.2f:31.6f;
  float dt=seconds-start[n];
  bool appearing=judging&&n>=beforeEyes&&opts.animation;
  if(appearing&&dt<0)continue;
  float flash=0,zoom=1;
  if(appearing&&dt<eyeTimes[2]){
   int j=dt<eyeTimes[0]?0:dt<eyeTimes[1]?1:2;
   float t0=j?eyeTimes[j-1]:0;
   zoom=mix(eyeScale[j],eyeScale[j+1],sat((dt-t0)/(eyeTimes[j]-t0)));
   if(opts.effects)flash=dt<haloTimes[0]?sat(dt/haloTimes[0]):dt<haloTimes[1]?1.f:
       powf(sat((haloTimes[2]-dt)/(haloTimes[2]-haloTimes[1])),3.f);
  }
  auto a=board.point(x,y);
  if(mesh){float scale;mesh->project(boardMesh::eyes[n],a.x,a.y,scale);}
  float ew=k*zoom*sx*(n==1?10:12.5f),eh=k*zoom*(n==2?12.5f:17.f);
  p.center("shadow",a.x,a.y,1.14f*ew,1.09f*eh,eyeEdge);
  p.center("shadow",a.x,a.y,ew,eh,eyeCentre);
  p.center("shadow",a.x,a.y+.15f*eh,ew*.82f,eh*.67f,alpha(eyeCore,.56f));
  p.center("shadow",a.x-.135f*ew,a.y-.22f*eh,ew*.34f,eh*.315f,eyeLight);
  if(flash>0){
   p.center("soft",a.x,a.y,83*k,88*k,alpha(eyeGlow,.94f*flash));
   p.center("soft",a.x,a.y,49*k,49*k,alpha(eyeCentre,.72f*flash));
   p.center("soft",a.x,a.y,11*k,14*k,alpha(eyeLight,.79f*flash));
  }
 }
 auto badge=board.point(live?94.f:result?92.f:95.f,live?342.f:result?344.f:338.f);
 if(mesh&&opts.effects)p.center("soft",badge.x,badge.y,83*k*sx,83*k,rgb(253,219,114,80));
 if(judging){badge.x-=.4f;badge.y-=.55f;}
 p.pic("ruleicon",badge.x,badge.y,(result?65.f:judging?65.6f:63.f)*k,mesh?rgb(255,244,198):white,(-.29f+(angle?angle:rock))*sx,sx);
 if((judging||result)&&!red&&opts.effects)
  p.center("soft",badge.x,badge.y,103*k*sx,95*k,rgb(255,238,126,48));
 if(preview<0)for(int j=0;j<2&&d.rules[j];++j){
  int icon=boardIcon(d.rules[j]);if(!icon)continue;
  auto slot=board.point(209,d.rules[1]?322.f+j*31:338.f);
  p.pic(fmt("RuleIcon_%02d",icon),slot.x,slot.y,(d.rules[1]?31.f:48.f)*k,white,(.1f+(angle?angle:rock))*sx,sx);
 }
}

void Game::drawBottleBack(){
 // GamePlay mounts the board on a fixed pivot. Leaving a bottle starts
 // the next half-turn in the SAME direction, rather than playing the
 // previous turn backwards. Rotate the camera into the prop's frame.
 const float half=ease(boardFlip);
 const float yaw=boardMesh::yaw+180.f*(bottleFocus<0&&boardFlip>0?2.f-half:half);
 float c=cosf(yaw*Deg),s=sinf(yaw*Deg);
 Vec eye=Vec{0,40,170}-boardMesh::pivot;
 Camera view;
 view.set({c*eye.x+s*eye.y,c*eye.y-s*eye.x,eye.z},-90.f-yaw,0.f,70.f);
 // Re-map the depth of this foreground object. Keep its own z test
 // but place it in front of the virtual screen used by the actor.
 for(int i=0;i<16;i+=4)view.m[i+2]=.55f*view.m[i+3];
 view.m[14]-=207.f;
 auto* map=p.art.get(tag("board"));
 if(!map||!p.world.boardVertices){drawBoard(713,256,.9f);return;}
 const float width=clamp(fabsf(view.pos.y)/213.5f,.01f,1.05f);
 p.center("shadow",711,277,205*width+10,235,alpha(black,.48f));
 gpu::begin3D(view);
 Vec lamp={.43f*c+.77f*s,-.43f*s+.77f*c,.57f};
 for(const auto& part:boardMesh::parts){
  float gain=.85f+.49f*max(0.f,lamp.dot(part.normal));
  u32 color=rgb(int(74*gain),int(46*gain),int(66*gain));
  Chunk shape={tag("board"),color,sizeof(boardMesh::vertices)/sizeof(Vtx),part.count,0,{},0};
  gpu::geometry(*map,shape,p.world.boardVertices,p.world.boardIndices+part.first);
 }
 gpu::end3D();
 if(view.pos.y>boardMesh::front+3.f){drawBoard(713,256,.9f,-1.f,&view);return;}
 if(view.pos.y>boardMesh::rear-3.f)return;
 Board back{p,711,256,.5f,.094f,0,width,&view,true};
 const auto centre=back.point(152,278);
 const float x=centre.x;
 back.dark(42,99,262,366,rgb(9,5,8));
 int id=clamp(d.bottles[boardIndex],1,12);
 float h=.286f*bottleHeight(id);
 p.pic(fmt("bottle%d",id),x,292-h*.5f,h,rgb(229,212,221),0,width);
 if(opts.effects)p.center("soft",x,292-h*.5f,h*.8f*width,h*1.35f,rgb(251,127,162,63));
 // WB_MainGame_Board_Drink.Image_Line0 turns line_alcohol upside down.
 back.area("line",50,271,254,287,rgb(242,236,226),1,1,0,0);
 p.center("soft",x,310,94*width,28,alpha(rgb(255,230,149),.17f));
 p.body.draw(drinkName(id),x,303,13.3f,rgb(255,254,208),1,99,width);
}
float bottleHeight(int id){
 constexpr float h[]={0,118,163,132,165,126,122,128,152,152,152,152,129};
 return h[clamp(id,1,12)];
}
void Game::drawDrinkResult(float at){
 // WB_MainGame_DrinkResult has two slots per side. The individual powers
 // belong to the drinks, even if a passive alters the score increment.
 int total[3]={},placed[3]={};
 for(const auto& cup:d.cups)if(cup.side==1||cup.side==2)++total[cup.side];
 float timeline=at>=0?at:scoreClock();
 for(const auto& cup:d.cups){
  int who=cup.side;
  if((who!=1&&who!=2)||cup.kind<1||cup.kind>12||placed[who]>=2)continue;
  int i=placed[who]++;
  // Bottle motion starts independently of the count tick. Register the
  // first visible frame on each side to the beginning of that slot.
  float since=timeline-(who==1?playerScoreAt()-.032f:.018f)-.12f*i;
  if(since<0)continue;
  float x=total[who]>1?55.f+90*i:101.f;
  if(who==1)x=W-x;
  float y=537+choice::slotY*(1-ease(since/choice::slotIn));
  float h=bottleHeight(cup.kind);
  p.pic(fmt("bottle%d",cup.kind),x,y-h*.5f,h);
  float k=ease((since-choice::digitDelay)/choice::digitFade);
  if(k>0)numbers(cup.power,x+(who==1?1.f:-1.f),318,
                  total[who]>1&&abs(cup.power)>9?38.f:49.f,alpha(white,k),false,NumberArt::Widget);
 }
}
} // namespace pg
