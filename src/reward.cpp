#include "game.hpp"
#include "flipbooks.inc"
#include "reward_text.hpp"
#include "item_layout.inc"
namespace pg {
namespace {
// Keep the selected cell and its touch area on the same grid. Up to 22
// distinct souls can be carried, including the two mirror souls.
void soulCell(int i,int n,float&x,float&y){
 int row=i/11,cols=min(11,n-row*11);
 x=n<=7?357+45*i:480+(i%11-(cols-1)*.5f)*57;
 y=n>11?231+51*row:289;
}
}
void Game::readSoulStats(int* values)const{
 values[0]=run.maxDrunk(profile);values[1]=run.candles;
 values[2]=run.startCards(profile);values[3]=run.maxHand(profile);
}
int Game::rewardChoices(int* ids)const{
 int id=soulId<0?Dareka:soulId;
 const auto& reward=soulDetail(id,acquiredRank);
 if(reward.count){
  for(int i=0;i<reward.count;++i)ids[i]=reward.skill+i;
  return reward.count;
 }
 ids[0]=id;int n=1;
 for(int i=0;i<SoulCount;++i)if(i!=id&&run.soul[i])ids[n++]=i;
 return n;
}
void Game::updateSoulResult(const Input&in){
 if(cueTime<.13f)return;
 if(receivedCard()){useCatalog(in);return;}
 int ids[SoulCount],n=rewardChoices(ids),old=sel;
 float y=bookDetail>=0?(n>11?465.f:357.f):(n>11?428.f:345.f);
 if(in.hit(Ok|Back)||in.tap(353,int(y-25),254,50)||in.tap(353,449,254,58)){
  if(bookDetail>=0){bookDetail=-1;sound.se("CancelSelected");return;}
  sound.se("ClickButton");nextCue();return;
 }
 if(in.hit(Square)){bookDetail=bookDetail>=0?-1:sel;sound.se("ClickButton");return;}
 if(in.horizontal())sel=cycle(sel,in.horizontal(),n);
 else if(in.vertical()){
  if(n>11)sel=sel<11?min(n-1,sel+11):sel-11;
  else sel=cycle(sel,in.vertical(),n);
 }
 for(int i=0;i<n;++i){
  float x,sy;soulCell(i,n,x,sy);
  if(in.tap(int(x)-28,int(sy)-25,56,51)){
   sel=i;bookDetail=bookDetail==i?-1:i;break;
  }
 }
 if(sel!=old){if(bookDetail>=0)bookDetail=sel;sound.se("MoveSlider",70);}
}
void Game::drawSoulResult(){
 viewExplore();
 if(cleanView)return;
 if(receivedCard()){drawTrickGrid(page+1,true);return;}
 int ids[SoulCount],n=rewardChoices(ids),index=clamp(sel,0,n-1),id=ids[index];
 auto menu=[&](int no){return get(fmt("SYS_05BTN_MNU_%03d",no));};
 p.rect(0,0,W,H,rgb(0,0,0,185));
 p.img("cutin",0,2,W,540);
 int stats[4];readSoulStats(stats);
 bool compact=n>11;
 float top=compact?95.f:169.f,btnY=compact?428.f:345.f;
 for(int k=0;k<4;++k){
  float y=top+24*k;
  p.text(menu(20+k),331,y,15,white,0,215);
  int was=beforeSoul[k],now=stats[k];
  p.text(fmt("%d",was),576,y,15,white,2,68,true);
  if(was!=now){
   p.text("→",589,y,15,white,1,18);
   p.text(fmt("%d",now),619,y,16,now>was?mint:blush,1,46,true);
  }
  p.center("ruleDivider",488,y+22,329,1.3f,alpha(white,.72f));
 }
 for(int i=0;i<n;++i){
  float x,y;soulCell(i,n,x,y);bool active=i==index;
  if(active)p.center("soft",x,y,81,75,alpha(mint,.39f+.06f*sinf(time*4)));
  int who=ids[i];
  const auto& anim=flips::soulMenu[soulDetail(who).sprite];
  if(p.art.worker){
   p.art.anticipate(tag(anim.at(time+.12f,true)));
   p.art.anticipate(tag(anim.at(time+.24f,true)));
  }
  p.pic(anim.at(time,true),x,y-(active?2:0),active?61:54);
 }
 if(bookDetail>=0){
  int rank=index==0?acquiredRank:(id<=Gluttony&&(run.boost&(1<<id)))?5:run.soul[id];
  string key=run.soulKey(id,rank);
  const string& detail=get(key+"_TEXT");
  RewardBody block(p.body,detail,RewardBody::Owned);
  const float bottom=compact?441:333,h=max(120.f,block.height()+47.f),y=bottom-h;
  box(150,y,660,h);
  p.center("cardObi",480,y+20,366,26,rgb(0,200,163));
  p.text(get(key+"_NAME"),480,y+9,20,black,1,332,true);
  block.draw(p.body,y+39,bottom-7,rgb(0,211,148));
  btnY=bottom+24;
 }
 button(menu(60),480,btnY,191,28,bookDetail<0,true,16);
 label(keyName(Square)+"  "+get("PSV_DETAILS"),100,460,18,white,0,250);
}

}


namespace pg {
void Game::drawFireflies(float age,float tail,float cx,float cy){
 // NS_Firefly_Fam uses Niagara's default sprite. Re-use the two radial
 // masks for its point and halo. Do not advance the deck or voice RNG.
 if(!opts.effects||!opts.animation||age<0||tail<=0)return;
 Random r{9417};
 for(int i=0;i<80;i++){
  float start=i/45.f,life=1.3f+r.pick(95)*.01f;
  float u=fmodf(max(0.f,age-start),life)/life;
  float vx=r.pick(322)-161,vy=135+r.pick(218);
  float x=cx+vx*u+14*sinf(9*u+i),y=cy-u*vy;
  float w=(r.pick(55)+22)*.1f,opacity=sat(9*u)*sat(3-3*u)*tail;
  if(opacity<=0)continue;
  u32 tint=i%9==0?rgb(146,127,245):rgb(255,209,246);
  p.center("soft",x,y,w*4.5f,w*4.5f,alpha(tint,.37f*opacity));
  p.center("shadow",x,y,w*2,w*2,alpha(tint,opacity));
  p.center("shadow",x,y,w,w,alpha(white,opacity));
 }
}
void Game::keyBackdrop(){
 const bool doubleDrop=!soloFragment;
 bool over=doubleDrop&&d.over;
 backdropScene(0,1,over?"T_FAM_PUKE_A_04":"pair:event2",9.f,false,1.30f);
 if(over)resultBoard(9);else drawBoard(769.5f,233,1.10f);
 if(doubleDrop&&backdrop!="fragment-hold")p.rect(0,0,W,H,alpha(black,.50f));
}
void Game::drawCounterKey(int n,bool selected){
 namespace ui=itemLayout;
 const auto& pose=ui::counter[n];
 float progress=opts.animation?sat(viewTime/ui::touchDown):1;
 float fall=ui::dropDistance*(1-progress)*(.96f+.11f*progress);
 float x=pose.x,y=pose.y-fall;
 // The falling object crosses the warm upper light and comes to rest
 // in the cooler light at the front of the counter. Its popup is unlit.
 u32 tint=y<288||selected?white:rgb(151,161,176);
 if(selected)y-=4;
 p.pic(fmt("key%d",n),x,y,pose.height,tint,pose.rotation);
 if(layer==Layer::None&&progress>=1.f&&(selected||n==2))padMark(Ok,x+57,y+2,26);
}
void Game::drawRitual(const string&v){
 bool silver=story==Story::SilverSoul;
 auto dim=[&](float opacity){if(opacity>0)p.rect(0,0,W,H,alpha(black,opacity));};
 if(v.compare(0,9,"fragment-")==0||v=="pair-hold"){
  keyBackdrop();
  if(v=="fragment-pick")drawCounterKey(2);
  if(v=="fragment-hold")drawFireflies(3.43f+viewTime,1-sat(viewTime/itemLayout::hold));
  return;
 }
 if(v=="T_PRERENDER_CRIME"||v=="T_PRERENDER_PUNISHMENT"){
  p.film(v,viewTime);
  // Color stored in both commands is opaque black (00 00 00 ff).
  if(opts.effects)dim(ease((viewTime-(silver?5.50f:5.65f))/.65f));
  return;
 }
 if(v=="key-settle"||v=="key-black"){
  bool fading=v=="key-black";
  float fade=fading?ease(viewTime/.35f):1.f-ease((viewTime-1.f)/.65f);
  if(fade<1){
   viewExplore();p.img(flips::Player_Drink.at(fading?2.f:0),0,0,W,H);
  }
  dim(fade);return;
 }
 // CS_Search_GetKey: the original shot looks down 60 degrees. Do not
 // overwrite the exploration camera or save a temporary view direction.
 bool hand=v=="key-hand0"||v=="key-hand1",clear=v=="key-clear";
 float at=hand?2.10f+viewTime:clear?2.875f:viewTime;
 Camera down;
 down.set(camera.pos,camera.yaw,clamp(camera.pitch-60.f,-87.f,80.f),camera.fov);
 p.world.draw(down,min(3,run.paintings+1),opts.effects?run.look:0);
 p.film("T_PLAYER_BLOODVOMIT_A",at);
 if(hand||clear){
  // The key rotates around the centre of its 900 x 1600 source canvas.
  const auto& pose=itemLayout::palm[silver?0:1];
  p.pic(silver?"key0":"key1",pose.x,pose.y,pose.height,white,pose.rotation);
  if(hand&&layer==Layer::None&&cueTime>=.13f)padMark(Ok,pose.x+63,pose.y,26);
 }
 if(clear)dim(ease(viewTime/.35f));
 else if(!hand)dim(1.f-ease((viewTime-1.20f)/.50f));
}
void Game::searchDescription(const string& title,const string& body,bool help){
 namespace ui=itemLayout;
 if(screen==Screen::Soul&&layer!=Layer::ItemRead){
  // Keep the original question icon, hand targets and title anchored.
  // Longer translations can grow down between the two hands.
  RewardBody block(p.body,body,RewardBody::Soul);
  const float height=max(ui::height,block.height()+62.f);
  p.center("box",480,ui::top+height*.5f,ui::width,height);
  p.center("turnStrip",480,ui::top+18.5f,344,26);
  p.title.draw(title,480,ui::top+8,19,black,1,314,1.04f);
  if(help)p.pic("helpIcon",698,ui::top+18.5f,23);
  block.draw(p.body,ui::top+36,ui::top+height-18,rgb(0,235,139));
  p.center("ruleDivider",480,ui::top+height-14,ui::lineW,ui::lineH,alpha(white,.82f));
  return;
 }
 p.center("box",480,ui::top+ui::height*.5f,ui::width,ui::height);
 p.center("turnStrip",480,ui::top+18.5f,ui::ribbonW,ui::ribbonH);
 p.title.draw(title,480,ui::top+11.5f,ui::heading*.94f,black,1,ui::ribbonW-22,1.066f);
 if(help)p.pic("helpIcon",698,ui::top+18.5f,23);
 const float x=480.f-ui::textWidth*.5f;
 // The widget centres its body vertically. Long translated descriptions
 // have more room above the divider when the three-line layout is needed.
 int lines=p.paragraph(body,x,0,ui::label,ui::textWidth,6,0);
 const float leading=lines>3?1.18f:1.5f;
 const float y=ui::top+52.5f-(lines-1)*ui::label*leading*.5f;
 p.paragraph(body,x,y,ui::label,ui::textWidth,6,rgb(0,235,139),0,leading);
 p.center("ruleDivider",480,ui::top+(lines>3?97.f:87.85f),ui::lineW,ui::lineH,alpha(white,.82f));
}
void Game::drawItemGet(int n){
 namespace ui=itemLayout;
 const bool reviewing=layer==Layer::ItemRead;
 if(!reviewing){if(n==2)keyBackdrop();else viewExplore();}
 p.rect(0,0,W,H,alpha(black,ui::shade));
 const auto& pose=ui::popup[n];
 p.pic(fmt("key%d",n),pose.x,pose.y,pose.height,white,pose.rotation);
 if(!cleanView){
  searchDescription(get(fmt("SYS_00KEY_%02d_00",n+1)),get(fmt("SYS_00KEY_%02d_01",n+1)),false);
  p.center(held&Ok?"pickDown":touchChoice?"pickNormal":"pickFocus",480,ui::confirmY,ui::confirmW,ui::confirmH);
  p.price.draw(get("SYS_05BTN_MNU_060"),480,ui::confirmY-8.5f,16,touchChoice?ink:white,1,87);
  if(layer==Layer::None||reviewing)padMark(Ok,439,ui::confirmY,24);
 }
 if(!reviewing&&opts.animation&&opts.effects&&n!=2&&viewTime<.30f)p.rect(0,0,W,H,alpha(black,1-ease(viewTime/.30f)));
}
}
