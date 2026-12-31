#include "game.hpp"
#include "flipbooks.inc"
#include "score_pose.hpp"
#include "table_motion.inc"
#include "rack_beam.inc"
#include "item_layout.inc"
#include "panel_layout.inc"
#include "drink_motion.inc"
namespace pg {
using P=Phase;
#include "shuffle.inc"
#include "glass_poses.inc"

const char* actionMovie(int);
void Game::turnText(const string&s,float y,float opacity){
 float w=clamp(p.title.width(s,32)+173.f,417.f,870.f);
 p.center("turnStrip",480,y,w,54,alpha(white,opacity));
 p.text(s,480,y-19,32,alpha(black,opacity),1,w-95,true);
}
static bool closeUp(P phase){return phase==P::Cheers||phase==P::Drink||phase==P::Judge;}
static bool onTable(P phase){return phase==P::Hand||phase==P::Glass||phase==P::Target||phase==P::Discard||phase==P::Shuffle||phase==P::Reveal||phase==P::DrawCards||phase==P::Skill||phase==P::FlipCoin;}
string Game::roundTitle(){
  return (run.challenge?get("SYS_05BTN_TTL_005"):numberText("SYS_05BTN_TURN_000",run.tier))+"   "+numberText("SYS_05BTN_TURN_010",run.displayRound());
}
Game::CoinDisplay Game::coinDisplay(int before,int after,float age){
 // Only the presentation is timed. Payment is committed exactly once by
 // the action. A delay, a skipped frame or a reopened screen must never
 // affect the actual balance.
 if(before==after||age>=choice::coinEnd)return {after,1.f,0.f};
 if(age<choice::coinTick-.00001f)return {before,1.f,0.f};
 int delta=abs(after-before);
 int step=(delta+choice::coinMaxTicks-1)/choice::coinMaxTicks;
 int ticks=min(int((age+.00001f)/choice::coinTick),(delta+step-1)/step);
 int moved=min(delta,ticks*step);
 float tail=max(0.f,age-ticks*choice::coinTick);
 float zoom=mix(choice::coinScale,1.f,ease(tail/choice::coinSettle));
 float lift=choice::coinKick*(1.f-ease(tail/choice::coinReturn));
 return {before+(after<before?-moved:moved),zoom,lift};
}
void Game::drawWallet(int before,int after,float age,float dx,float opacity,bool help){
 if(opacity<=0)return;
 u32 tint=alpha(white,opacity);
 float x=99.f+dx,y=225.f;
 if(!opts.animation)age=choice::coinEnd;
 p.img("money",x-choice::coinW*.5f,y-choice::coinH*.5f,choice::coinW,choice::coinH,tint);
 if(help)p.pic("helpIcon",198+dx,205,20,tint);
 CoinDisplay frame=coinDisplay(before,after,age);
 const float size=choice::coinSize*frame.scale;
 p.score.draw(fmt("%d",frame.amount),x,y+frame.dy-size*.5f,size,tint,1,111);
 if(before==after||age<=0||age>=choice::coinEnd)return;
 float up=ease(age/choice::coinRaise);
 float fade=up*(1-ease((age-choice::coinHold)/(choice::coinEnd-choice::coinHold)));
 float bottom=y+choice::coinAmountY+choice::coinOffset*(1-up);
 p.score.draw(fmt("%+d",after-before),x+choice::coinAmountX,bottom-choice::coinSize*.5f,
              choice::coinSize,alpha(tint,fade),1,112);
}
void Game::drawRackHeading(){
 // Left and right have disjoint text boxes after the counters land.
 // Keep the title above the ribbon, in the same order as during arrival.
 auto& h=rackHeading;
 const int round=run.displayRound();
 if(h.lang!=device.language||h.level!=run.tier||h.round!=round||
    h.turn!=d.turn||h.challenge!=bool(run.challenge)||
    h.rules[0]!=d.rules[0]||h.rules[1]!=d.rules[1]){
  h.lang=device.language;h.level=run.tier;h.round=round;h.turn=d.turn;
  h.challenge=bool(run.challenge);
  h.tier=roundTitle();h.number=fmt("TURN  %d",d.turn);
  h.ruleLabel=get("SYS_05BTN_ING_060");
  for(int j=0;j<2;++j){h.rules[j]=d.rules[j];h.ruleName[j]=ruleText(d.rules[j]);}
 }
 const int n=!h.rules[0]?0:h.rules[1]?2:1;
 const int count=n?2:1;
 Font::Run text[]={{&h.number,807,130,17,188,1,0},{&h.ruleLabel,150,18,15,193,1,0}};
 Font::Run shadow[2];
 for(int i=0;i<count;i++){shadow[i]=text[i];shadow[i].centerX+=1;shadow[i].baseline+=1.6f;}
 p.title.drawRuns(shadow,count,alpha(black,.86f));
 p.title.drawRuns(text,count,white);
 const Paint::Stamp ribbon[]={{150,49,249,21},{150,89,249,21}};
 if(n)p.stamps("pink",ribbon,n,white);
 p.center("white",810,116,250,18);
 Font::Run ink[]={{&h.tier,810,109,12,180,1,0},{&h.ruleName[0],148,36,20,153,1,0},
                  {&h.ruleName[1],148,76,20,153,1,0}};
 p.title.drawRuns(ink,n+1,black);
 drawWallet(profile.coins,profile.coins,0,0,1,false);
 const Paint::Stamp marks[]={{908,116,0,20},{198,205,0,20},{242,48,0,19},{242,88,0,19}};
 p.stamps("helpIcon",marks,n+2,white);
}
bool Game::settleScore(bool shareLiquid){
 // Only at these stops are the two liquid strips clear of the letters,
 // labels and icons. All motion, impact, fades and pauses draw in order.
 if(!p.deferred||layer!=Layer::None||transition>0)return false;
 int mode=0,bottle=0;
 if(phase==P::Bottle){
  if(!d.changes&&opts.animation&&opts.effects&&
     (pt<.01f+choice::turnEnter||pt<choice::coinDelay+max(choice::coinDuration,choice::coinFade)))return false;
  if(boardFlip==0.f&&bottleFocus<0)mode=1;
  else if(boardFlip==1.f&&boardIndex>=0&&boardIndex<3){
   mode=2;bottle=d.bottles[boardIndex];
  }else return false;
 }else if(phase==P::Hand&&camTilt==1.f&&seatTilt()==1.f&&p.handInset)mode=3;
 else{
  // Restrict the projected dial to exact, stable endpoints. Never
  // bake a moving payment, a camera cut, the impact or a reveal.
  switch(phase){
  case P::Start:case P::Cheers:case P::Drink:break;
  case P::Skill:
   if(closingTarget()||skillFocus()!=1.f)return false;
   break;
  case P::Target:
   if(leavingHand())return false;
   break;
  case P::FlipCoin:case P::CoinResult:case P::SkillEffect:
   if(d.tax)return false;
   break;
  case P::Glass:
   if(intoGlass()!=1.f)return false;
   break;
  case P::Reveal:
   // The lower camera also holds while the chosen cup bounces.
   // Include the shadows only with a stationary pair of liquid strips.
   if(!d.breakCup&&shareLiquid&&pickupCamera()==0.f&&pickupBlend()==0.f){
    mode=4; // lower pickup, distinct from the upper view
    break;
   }
   if(awaitingSmashChoice()||pickupCamera()!=1.f||pickupBlend()!=1.f)return false;
   break;
  default:return false;
  }
  if(!mode)mode=8+int(phase);
 }
 auto& a=p.recording.panel;
 a.mode=mode;a.flow=shareLiquid;a.look=run.look;a.effects=opts.effects;a.bottle=bottle;
 a.limitP=d.cap;a.limitF=d.fcap;a.lights=d.drinks;a.ruleA=d.rules[0];a.ruleB=d.rules[1];
 a.coins=profile.coins;a.tier=run.tier;a.round=run.displayRound();a.turn=d.turn;
 a.challenge=run.challenge;a.language=int(device.language);
 // The three number planes and every prompt remain live. Once the rail
 // is down, its shadows, light cone and fog can share a lamp tick with
 // the table. Draw any bouncing bottles (and their shadows) live.
 if(phase==P::Bottle&&shareLiquid&&(d.changes||!opts.animation||pt>=choice::travel)){
  bool steady=true;
  for(int i=0;i<3;i++)if(d.bottles[i]<=0||rackLift(i)!=0.f)steady=false;
  if(steady){
   for(int i=0;i<3;i++)a.rack[i]=d.bottles[i];
   a.rackTime=opts.animation?lampClock():-1.f-lampClock();
  }
 }
 // During a stationary film the three unrevealed glasses and the
 // full-strength shadow can share the completed table. Check the actual
 // glass cels because their loop is independent of the candle clock.
 // A picked, labelled or multiplying cup always keeps its live layers.
 if(shareLiquid&&!landing&&
    ((phase==P::Skill&&p.art.trickShade.handle)||phase==P::FlipCoin||phase==P::CoinResult)){
  bool idle=true;
  for(const auto& cup:d.cups)if(cup.side||cup.known||cup.factor>1)idle=false;
  if(idle){
   a.falloff=phase==P::Skill?p.art.trickShade.generation:0;
   for(int i=0;i<3;++i)a.cups[i]=tag(flips::GLASS_A_TYPEA_LOOP.at(time+i*.125f,true));
  }
 }
 // A separately drawn tube can be partway through a pour while the
 // numeral is unchanged. Match the rounding used by drawBoard. When
 // the liquid itself is captured its full level still belongs in the key.
 a.player=shareLiquid?visualP:float(int(visualP+.5f));
 a.femme=shareLiquid?visualF:float(int(visualF+.5f));
 a.body=p.body.atlas.generation;a.title=p.title.atlas.generation;a.score=p.score.atlas.generation;a.price=p.price.atlas.generation;
 return true;
}
void Game::drawHud(BoardPart part){
 if(part==BoardPart::Liquid&&(phase==P::Bottle||phase==P::Hand)){
  if(phase==P::Bottle)drawBottleBack(part);
  else drawBoard(744,47,1.04f,-1,nullptr,0,part);
  return;
 }
 if(phase==P::Start){drawBoard(713,256,.9f,-1,nullptr,0,part);return;}
 if(phase==P::Judge){drawScoreGlass();drawBoard(555,273,1.79f);return;}
 if(phase==P::Rules||phase==P::RulesPick||phase==P::Cutin){
  drawBoard(713,256,.9f);
  if((phase==P::Rules&&!ruleIntro())||(phase==P::RulesPick&&(!sel||pt<.92f))){
   drawWallet(profile.coins,profile.coins,0,0,1,true);
  }
  return;
 }
 if(leavingHand()){drawBoard(744,47,1.04f);return;}
 if(closingTarget()){drawBoard(713,256,.9f);return;}
 if(phase==P::Skill){float k=skillFocus();drawBoard(mix(713,691,k),mix(256,259,k),mix(.9f,.80f,k),-1,nullptr,0,part);return;}
 if(phase==P::SkillEffect||phase==P::Target||phase==P::FlipCoin||phase==P::CoinResult||awaitingSmashChoice()){
  drawBoard(713,256,.9f,-1,nullptr,0,part);
  if(d.tax&&(phase==P::FlipCoin||phase==P::CoinResult||phase==P::SkillEffect||awaitingSmashChoice())){
   // The debit runs from the moment the card takes effect. Keep its
   // clock across the transition from flying shards to the empty slot.
   float age=awaitingSmashChoice()?trickEffectDuration()+pt:pt;
   if(phase==P::CoinResult||(used==Flip&&phase!=P::FlipCoin))age=choice::coinEnd;
   float t=opts.effects&&opts.animation?age-choice::coinDelay:choice::coinDuration;
   drawWallet(profile.coins+d.tax,profile.coins,age,choice::coinX*(1-ease(t/choice::coinDuration)),
              ease(t/choice::coinFade),true);
  }
  return;
 }
 bool table=onTable(phase)&&phase!=P::Shuffle,close=closeUp(phase);
 float k=camTilt;
 if(phase==P::Bottle||phase==P::BottlePick)drawBottleBack(part);
 else if(phase==P::Glass||pickupCamera()<1){
  float k=phase==P::Glass?0.f:pickupCamera();
  float approach=intoGlass();
  bool low=phase==P::Glass&&duelLead>0;
  drawBoard(mix(low?744:713,mix(800,765,k),approach),mix(low?47:256,mix(132,233,k),approach),mix(low?1.04f:.9f,mix(1.28f,1.1f,k),approach),-1,nullptr,0,part);
  // These shadows can cover the tubes. Keep them after the live
  // liquid, or include everything when the whole dial is stationary.
  if(part==BoardPart::Panel)return;
  if(opts.effects){
   p.img("shade",659,223,301,-223,alpha(rgb(0,0,0,187),approach*(1-k)));
   p.center("shade",874,162,326,172,alpha(rgb(0,0,0,155),approach*(1-k)),-.5f*Pi);
  }
 }
 else if(phase==P::Reveal||close)drawBoard(765,233,1.1f,-1,nullptr,0,part);
 else if(phase==P::DrawCards&&d.drawn){
  float back=dealExit();
  drawBoard(mix(mix(765,713,back),744,k),mix(mix(233,256,back),47,k),mix(mix(1.1f,.9f,back),1.04f,k));
 }else drawBoard(mix(713,744,k),mix(256,47,k),mix(.9f,1.04f,k),-1,nullptr,0,part);
 if(phase==P::Skill||phase==P::Target||phase==P::FlipCoin||close||phase==P::Reveal||phase==P::DrawCards||phase==P::Discard)return;
 const bool rackIntro=phase==P::Bottle&&!d.changes&&opts.animation&&opts.effects;
 if(phase==P::Bottle&&(!rackIntro||(pt>=.01f+choice::turnEnter&&
    pt>=choice::coinDelay+max(choice::coinDuration,choice::coinFade)))){
  drawRackHeading();return;
 }
 float ox=table?55:0,oy=table?54:0;
 if(d.rules[0]){
  for(int i=0;i<2&&d.rules[i];++i){
   float base=oy+47+i*40;
   if(!i)label(get("SYS_05BTN_ING_060"),ox+150,base-29,15,white,1,193,true);
   p.center("pink",ox+150,base+2,249,21);
   p.text(ruleText(d.rules[i]),ox+148,base-11,20,black,1,153,true);
   p.pic("helpIcon",ox+242,base+1,19);
  }
 }
 // The counters stay over the first part of the shuffle. Their help
 // buttons disappear first, then the widgets leave on opposite edges.
 const bool shuffle=phase==P::Shuffle;
 float out=shuffle?(opts.animation&&opts.effects?pt-.770f:1.f):-1.f;
 if(!table&&out<choice::turnFade&&(!rackIntro||pt>.01f)){
  float shift=rackIntro?choice::turnX*(1-ease((pt-.01f)/choice::turnEnter)):choice::turnOutX*ease(out/choice::turnLeave);
  float opacity=1-ease(out/choice::turnFade);
  p.center("white",810+shift,116,250,18,alpha(white,opacity));
  p.text(roundTitle(),810+shift,109,12,alpha(black,opacity),1,180,true);
  if(out<0)p.pic("helpIcon",908+shift,116,20);
  label(fmt("TURN  %d",d.turn),807+shift,130,17,alpha(white,opacity),1,188,true);
 }
 if(!table&&out<.16f){
  float enter=pt-choice::coinDelay;
  float dx=shuffle?choice::coinX*ease((out-.0615f)/.108f):rackIntro?choice::coinX*(1-ease(enter/choice::coinDuration)):0;
  float opacity=rackIntro?ease(enter/choice::coinFade):1.f;
  bool paying=phase==P::BottlePick&&sel==1;
  // Measure from the same clock while the bottles disappear and the
  // glasses arrive. A capped wallet may receive less than the offer.
  constexpr float payout=.864f; // 1.0.2, between the rack's exit and board turnover
  float count=paying?rackClock()-payout:shuffle?pt+rackKeep-payout:0.f;
  int change=paying||shuffle?clamp(profile.coins-rackBalance,0,max(0,d.bonus)):0;
  if(phase==P::BottlePick&&!sel){count=rackClock();change=profile.coins-rackBalance;}
  drawWallet(profile.coins-change,profile.coins,count,dx,opacity,out<0);
 }
}
void Game::drawBothHands(const string&left,const string&right,int index,int cost,float move,bool payRight){
 for(int i=0;i<2;i++){
  if((i?right:left).empty())continue;
  bool active=index==i&&layer!=Layer::Guide;
  float m=active?move:0;
  float x=i?859.f:100.f;
  float y=325+3*sinf(time*2.35f+i*1.8f)-(active?26.f:0)-m*17;
  bool rack=screen==Screen::Battle&&(phase==P::Bottle||phase==P::BottlePick);
  const bool retry=screen==Screen::Ending&&started;
  const bool decided=retry&&endAction>=0;
  float raise=active?choice::lift:0,arrive=0;
  if(retry){
   float focused=opts.animation?endFocus[i]:float(active);
   if(decided)focused=mix(focused,active?1.f:0.f,ease(endAction/choice::focus));
   arrive=choice::arrive*(1-ease(endingReadyAge()/choice::enter));
   raise=choice::lift*ease(focused);
   y=328.f-raise+arrive;
  }
  if(rack){
   if(opts.animation){
    if(phase==P::Bottle&&!d.changes)arrive=choice::arrive*(1-ease(pt/choice::enter));
    raise=choice::lift*ease(rackFocus[i]);
   }
   y=328.f-raise+arrive;
  }
  using namespace flips;
  bool pick=screen==Screen::Battle&&(phase==P::BottlePick||phase==P::RulesPick);
  // The rejection hand continues as the replacement bottles come down.
  // The final drawing is held in the sheet. The PC widget returns
  // to idle before all repeats of that last drawing have elapsed.
  bool follow=screen==Screen::Battle&&phase==P::Bottle&&!i&&d.changes&&pt+rackChange<rejectRest;
  bool action=opts.animation&&(m>0||follow||(pick&&active));
  if(rack&&action&&!follow&&pt<(i?yesStart:noStart))action=false;
  if(decided)action=active&&endAction>=(i?yesStart:noStart);
  if(!rack&&pick&&sel==1&&!i&&move>.20f)continue;
  const auto& sheet=action?(i?Choise_Yes:Choise_No):Choise_Wait;
  float seconds=action?(follow?pt+rackChange:pick?pt:m*sheet.duration()):time+i*.5f;
  if(rack&&action)seconds=max(0.f,seconds-(i?yesLead:noLead));
  if(decided&&action)seconds=max(0.f,endAction-(i?yesLead:noLead));
  string key=sheet.at(seconds,!action);
  const auto& box=(action?(i?Choise_Yes_rects:Choise_No_rects):Choise_Wait_rects)[key.back()-'0'];
  bool mirror=!i&&!action;
  float scale=action&&i?.475f:.45f;
  float hx=i?864.f:action?104.f:96.f;
  float top=action?231.f:active?223.f:251.f;
  if(pick&&!sel&&!i)top-=6*ease(pt/.18f);
  if(pick&&sel&&i)top+=238*ease((move-.70f)/.171f);
  if(rack){
   scale=.490f;hx=i?871.f:89.f;top=251.f-raise+arrive;
   if(pick&&sel&&!i)top+=choice::drop*ease((rackClock()-.018f)/choice::leave);
   if(action&&i)top=251.f-raise+choice::lift*ease((rackClock()-.61f)/choice::focus)+choice::drop*ease((rackClock()-.86f)/choice::leave);
  }
  if(retry){
   scale=.490f;hx=i?871.f:89.f;top=251.f-raise+arrive;
   if(decided&&!active)top+=choice::drop*ease(endAction/choice::leave);
   if(decided&&active&&endAction>.75f)
    top+=choice::lift*ease((endAction-.75f)/choice::focus);
  }
  float sign=mirror?-scale:scale;
  p.img(key,hx+(box.x-960)*sign,top+box.y*scale,box.w*sign,box.h*scale);
  float opacity=1;
  if(decided){
   if(!active)opacity=1.f-ease(endAction/choice::otherFade);
   else{
    const auto& slide=i?choice::right:choice::left;
    float k=ease((endAction-slide.start)/slide.span);
    x+=slide.x*k;y+=slide.y*k;
    if(k>=1.f)continue;
   }
  }
  if(rack&&pick&&sel==1){
   float t=rackClock();
   // Yes fades the unused strip in place. Only the chosen strip slides.
   if(!i)opacity=1.f-ease((t-.015f)/choice::otherFade);
   else{
    const auto& slide=choice::right;
    float k=ease((t-slide.start)/slide.span);
    x+=slide.x*k;y+=slide.y*k;
    if(k>=1.f)continue;
   }
  }else if(pick&&sel==1&&move>.305f)continue;
  if(rack&&i&&opts.animation&&((pick&&!sel&&pt>=noStart)||
        (phase==P::Bottle&&d.changes&&pt+rackChange<rejectRest&&!active)))opacity=.56f;
  if(opacity<=0)continue;
  const u32 band=alpha(white,opacity);
  if(i==int(payRight)&&cost>=0){
   if(i)p.img(active?"selL":"handL",x+122,y+67,-254,88,band);
   else p.center(active?"selL":"handL",x+5,y+111,254,88,band);
   label(i?right:left,x+(i?-12:12),y+(rack?86.f:82.f),rack?21:22,band,1,160);
   const float textMid=x+(i?-12.f:12.f);
   padMark(palmKey(i),textMid-min(79.f,p.body.width(i?right:left,rack?21:22)*.5f)-21,y+(rack?98.f:94.f),29,opacity);
   p.pic("coin",x-20,y+126,29,band);
   if(rack)p.price.draw(fmt("%d",cost),x+27,y+117,21.5f,alpha(active?black:rgb(251,8,86),opacity),1,65);
   else label(fmt("%d",cost),x+27,y+117,20,profile.coins>=cost?(active?black:white):blush,1,65);
  }else{
   namespace l=panelLayout;
   const float textX=x+(i?l::rightTextX-55.f:l::leftTextX+40.f);
   const float center=y+(i?106.5f:111.25f);
   p.center(i?(active?"oneRFocus":"oneR"):(active?"oneLFocus":"oneL"),
            textX+(i?17.f:-6.f),center,l::handWidth,l::handHeight,band);
   const u32 shortcut=palmKey(i);
   const float fit=shortcut?151.f:185.f;
   const float half=min(fit,p.body.width(i?right:left,l::handTextSize))*.5f;
   const float tx=textX+(i?0.f:.8f)+(shortcut?max(0.f,half-53.f):0.f);
   p.body.draw(i?right:left,tx,center-(i?8.f:9.f),l::handTextSize,band,1,fit,1,0,i?-l::handSlant:l::handSlant);
   padMark(shortcut,tx-half-21,center+(i?4:-3),29,opacity);
  }
 }
}
namespace drinkMotion {
static float sample(const Key (&keys)[5],float t){
 if(t<=0)return keys[0].value;
 for(int j=1;j<5;++j){
  const Key& a=keys[j-1];const Key& b=keys[j];
  if(t>b.time)continue;
  const float d=b.time-a.time,u=(t-a.time)/d,v=1-u;
  return mix(a.value,b.value,u*u*(3-2*u))+d*u*v*(v*a.slope-u*b.slope);
 }
 return keys[4].value;
}
}
void Game::startRack(){
 // Each spawned BP_Drink samples a separate phase and play rate.
 // Never take a roll from the deal or dialogue streams for this.
 using namespace drinkMotion;
 rackEpoch=time;
 for(int i=0;i<3;i++){
  rackStart[i]=start*rackRandom.pick(65536)/65536.f;
  rackRate[i]=mix(slow,fast,rackRandom.pick(65536)/65536.f);
  poppedAt[i]=time-1;
 }
}
void Game::bounceRack(int i){
 // A brief hover still lets the double bounce run to completion.
 if(i>=0&&i<3&&time-poppedAt[i]>=drinkMotion::refractory)poppedAt[i]=time;
}
float Game::rackLift(int i)const{
 // Five centimetres project to about nineteen pixels on the rack.
 return opts.animation?3.81f*drinkMotion::sample(drinkMotion::popup,time-poppedAt[i]):0.f;
}
void Game::drawRackBase(float center,float y,float movement){
 if(!bareRack())p.center("shadow",center,y-39,301,145,rgb(17,0,15,122));
 p.img("rack",center-118,y-610,236,616,rgb(36,24,33));
 for(int i=0;i<3;i++){
  if(bareRack())break;
  bool old=rackOld()&&priorRack[i]>0;
  int id=old?priorRack[i]:d.bottles[i];
  // Bottle height on the suspended rack is measured independently of
  // the smaller result slots. The thin and square bases sit on the same lip.
  float x=center+(i-1)*57.5f;
  float h=(id==1?115.f:id==2?155.f:bottleHeight(id)*.935f)-11*movement;
  float lift=rackLift(i);
  p.center("shadow",x+3,y-59,87,176,rgb(30,0,16,136));
  if(id>=5){
   p.center("soft",x,y-61-lift,133,203,alpha(mint,.52f));
   if(opts.effects)p.pic("bottleAura",x,y-77-lift,185+7*sinf(atmosphereClock()*3+i),alpha(white,.90f));
  }
  p.pic(fmt("bottle%d",id),x,y-h*.5f-(id==1?1.f:2.f)-lift,h);
 }
 // Bottle strength is drawn by the foreground widget, outside the lamp.
 if(center==480)drawRackLight(y-327);
}
void Game::drawRack(float center,float y,float movement,bool selected,bool baseReady){
 if(!baseReady)drawRackBase(center,y,movement);
 for(int i=0;i<3&&!bareRack();++i){
  bool old=rackOld()&&priorRack[i]>0,active=selected&&i==bottleFocus;
  int id=old?priorRack[i]:d.bottles[i];
  using namespace drinkMotion;
  float at=opts.animation?fmodf(rackStart[i]+(time-rackEpoch)*rackRate[i],period):0.f;
  float m=sample(location,at)*drinkMotion::movement;
  float tilt=sample(pitch,at)*drinkMotion::angle*(Pi/180.f);
  // BP_Drink's tilted number plane is a separate component from
  // the pop-up bottle. Its raised red form has a 1.3x transform.
  float x=center+(i-1)*57.5f+m*6.4f;
  float cy=y-170.f+(active?-13.f:0.f)+m*3.86f;
  numbers((id==12?(old?priorBudget:d.budget):strength[id])*d.multi(),x,cy,38.8f*(active?drinkMotion::focus:1.f),active?white:rgb(252,253,235),active,NumberArt::Array,tilt);
 }
}
void Game::drawRackLight(float rise){
 if(!opts.effects||bareRack())return;
 // T_DrinkDeck_Smoke and the shelf's light remain visible when the
 // card inspection hides the two hands and the bonus information.
 if(rise<-412)return;
 float age=opts.animation?atmosphereClock():0.f;
 // The long lamp variation and shorter highlight above the shelf run
 // continuously. They do not restart with the next offer.
 float pulse=.5f+.5f*cosf((age-6.75f)*.620f);
 float shimmer=cosf((age-1.47f)*Pi);
 p.center("drinksFog",480,199+rise,302,435,alpha(white,.26f+.21f*pulse));
 p.center("soft",480,106+rise,282,172,alpha(rgb(250,247,233),.135f+.16f*pulse+.104f*shimmer));
 p.center("soft",480,171+rise,339,450,alpha(rgb(255,220,217),.06f+.074f*pulse));
 p.center("soft",480,265+rise,421,228,alpha(rgb(251,218,206),.15f-.04f*pulse+.017f*shimmer));
 auto* map=p.art.get(tag("T_CloudNoise"));
 if(!map)return;
 // Original cone and UVs, projected from the DrinkBoard camera.
 // The Vita additive pass sums RGB directly. Bake texture coverage
 // once on upload and include the remaining intensity in RGB too.
 using namespace rackBeam;
 constexpr unsigned count=sizeof(elements)/sizeof(*elements);
 Vtx vertices[count];
 float drift=speed*sinf(age*.79f);
 for(unsigned i=0;i<count;++i){
  const auto& q=rackBeam::points[elements[i]];
  vertices[i]={q.x,q.y+rise,.5f,q.u,q.v+drift};
 }
 const float gain=255*sat(opacity*(.06f+.73f*pulse*brightness/255.f));
 auto lit=[gain](float c){return int(.5f+gain*(.70f+.30f*c));};
 u32 hue=rgb(lit(tint[0]),lit(tint[1]),lit(tint[2]),int(gain+.5f));
 gpu::additive(true);
 gpu::glyphs(*map,vertices,count,hue);
 gpu::additive(false);
}
void Game::drawBottles(bool baseReady){
 bool pick=phase==P::BottlePick,swapping=pick&&!sel;
 float u=pick?sat(pt/max(.01f,phaseLen)):0;
 float rise=0;
 // BP_DrinkBoard has a .25 s linear timeline. At the measured camera
 // height a full translation projects to 586 px, mostly above the frame.
 const float at=rackClock();
 if(phase==P::Bottle&&!d.changes)rise=opts.animation?-586.f*(1-sat(pt/choice::travel)):0.f;
 if(swapping)rise=rackOld()?0.f:-586.f*(sat((at-.024f)/choice::travel)-sat((at-.517f)/choice::travel));
 else if(pick&&bareRack())rise=-586.f*sat((at-.835f)/choice::travel);
 drawRack(480,327+rise,0,phase==P::Bottle||confirmingBottle(),baseReady);
 if(layer==Layer::None&&phase==P::Bottle)padMark(bottleFocus<0?Down:Back,603,320+rise,25);
 // The bonus plate fades independently of the hand's next price.
 int base=d.base,same=d.same,special=d.special,bonus=d.bonus;
 int focus=rackSelection();
 float opacity=1,dy=0;
 if(swapping){
  float seconds=u*rackChange;
  if(u<.5f){
   opacity=1-ease((seconds-.051f)/choice::plateOut);
   Duel old=d;
   memcpy(old.bottles,priorRack,sizeof(priorRack));old.budget=priorBudget;
   old.tallyBottles();
   base=old.base;same=old.same;special=old.special;bonus=old.bonus;
  }else{
   opacity=ease((seconds-.542f)/choice::plateIn);
   dy=(1-opacity)*choice::plateLift;
  }
 }else if(pick)opacity=1-ease((u*rackKeep-.848f)/choice::plateOut);
 else if(d.changes==0&&opts.animation){opacity=ease(pt/choice::plateIn);dy=(1-opacity)*choice::plateLift;}
 if(opacity>0){
  u32 tint=alpha(white,opacity);
  p.img("box",234,347+dy,492,117,tint);
  p.center("pink",480,372+dy,285,20,tint);
  p.text(get("SYS_05BTN_ING_010"),480,364+dy,15,alpha(black,opacity),1,250,true);
  // The three independent labels have non-overlapping line boxes.
  // Cache only text; the score, opacity and slide remain live.
  auto& plate=rackPlate;
  if(plate.base!=base||plate.same!=same||plate.special!=special||plate.bonus!=bonus||
     plate.lang!=device.language){
   plate.base=base;plate.same=same;plate.special=special;plate.bonus=bonus;plate.lang=device.language;
   plate.rows[0]=get("SYS_05BTN_ING_011")+fmt("：%d",base);
   plate.rows[1]=get("SYS_05BTN_ING_012")+(same==1?"：0":same==3?"：× 2":"：× 1.5");
   plate.rows[2]=get("SYS_05BTN_ING_013")+fmt("：%d",special);
   plate.total=fmt("%d",bonus);
  }
  Font::Run labels[]={{&plate.rows[0],285,401+dy,16,114,1,0},{&plate.rows[1],402,401+dy,16,152,1,0},
                      {&plate.rows[2],285,430+dy,16,210,1,0}};
  Font::Run shade[3];
  for(int i=0;i<3;++i){shade[i]=labels[i];shade[i].centerX+=1;shade[i].baseline+=1.6f;}
  const u32 shadow=alpha(black,.86f*(tint>>24)/255.f);
  if(shadow>>24)p.body.drawRuns(shade,3,shadow,0);
  if(tint>>24)p.body.drawRuns(labels,3,tint,0);
  p.pic("helpIcon",698,369+dy,23,tint);
  p.pic("bonusCoin",602,424+dy,40,tint);
  Font::Run price[]={{&plate.plus,642,412+dy,24,16,1,0},{&plate.total,665,413+dy,24,51,1,0}};
  p.price.drawRuns(price,2,tint);
 }
 // The confirming hand passes in front of the plate and its amount.
 drawBothHands(get("SYS_05BTN_ING_050"),get("SYS_05BTN_ING_001"),focus,rackPrice(),u);
}
// The glass material and the emissive digits have different responses
// to the same scalar from LS_GlassShuffle. Map the original curve into
// display colour for the two textures. Linear interpolation avoids steps
// even when the frame rate varies. Both go dark before the symbol swaps.
static void glassLight(float brightness,bool falling,u32&body,u32&letter){
 struct Key{float value;Vec cup,ink;};
 static constexpr Key ramp[]={
  {0.f,  {11,10,13},{10,8,9}},
  {.0065f,{11,10,13},{10,8,9}},
  {.015f,{78,35,52},{166,183,12}},
  {.040f,{126,60,78},{224,242,45}},
  {.074f,{142,80,98},{245,255,70}},
  {.118f,{159,95,118},{255,255,91}},
  {.170f,{190,117,145},{255,255,112}},
  {.228f,{215,145,175},{255,255,138}},
  {.300f,{245,182,214},{255,255,171}},
  {.43f, {255,208,235},{255,255,205}},
  {.65f, {255,244,251},{255,255,222}},
  {1.f,  {255,255,255},{255,255,234}}
 };
 const Key* hi=ramp+1;
 while(hi->value<brightness)++hi;
 const Key& lo=hi[-1];
 const float k=sat((brightness-lo.value)/(hi->value-lo.value));
 Vec c=lo.cup+(hi->cup-lo.cup)*k;
 const Vec ink=lo.ink+(hi->ink-lo.ink)*k;
 // The incoming glasses are backlit as they rise into silhouette.
 if(falling)c=c*(1.f-.34f*sat((.27f-brightness)/.22f)*sat((brightness-.0065f)/.032f));
 body=rgb(c.x,c.y,c.z);letter=rgb(ink.x,ink.y,ink.z);
}
// Rotate in the plane of the table, then apply the two projection scales.
// Rotating an already flattened sprite would tip its long axis upright.
static void cupCircle(Tex& tex,float x,float y,float h,float angle,float strength,float growth,bool seated){
 const float close=sat((h-66.f)/11.f);
 // Both measured rings breathe on a five-second cycle, including on the
 // cut from the close camera to the wider pickup and toast cameras.
 const float pulse=sinf(angle*1.25663706f);
 const float projection=seated?mix(.217f,.128f,close):mix(.175f,.128f,close);
 const float scale=h*(80.f/56.f)*growth*(.966f+.047f*pulse);
 strength*=mix(.967f,.884f,close);
 const float rx=scale*.60f,ry=scale*projection;
 const float co=cosf(angle),si=sinf(angle);
 x+=.375f;y-=seated?3.f:2.42f+.58f*close;
 auto point=[&](float u,float v){
  return Vtx{x+rx*(co*u-si*v),y+ry*(si*u+co*v),.5f,(u+1)*.5f,(v+1)*.5f};
 };
 auto a=point(-1,-1),b=point(1,-1),c=point(-1,1),d=point(1,1);
 const Vtx vertices[]={a,b,c,c,b,d};
 gpu::glyphs(tex,vertices,6,alpha(white,strength));
}
void Game::drawGlasses(bool includeFire){
 const bool peek=seeTable();
 const bool handView=(phase==P::Hand||leavingHand())&&!peek;
 const bool glassView=phase==P::Glass&&!peek;
 const bool beforePick=awaitingSmashChoice()||(d.breakCup&&phase==P::SkillEffect);
 const bool waiting=phase==P::Reveal&&!beforePick;
 const bool seated=waiting||phase==P::Cheers||phase==P::Drink;
 const float sec=shuffleClock();
 const bool shuffling=phase==P::Shuffle||(landing&&sec<shuffleLead+70.f/60);
 float slide=shuffling?ease((sec-.087f)/.043f):1.f;
 if(slide<=0)return;
 float tick=shuffling?clamp((sec-shuffleLead)*60.f,0.f,70.f):70.f;
 int fi=min(69,int(tick));
 float brightness=mix(shuffleBrightness[fi],shuffleBrightness[fi+1],tick-fi);
 u32 glassTone=white,inkTone=rgb(255,255,234);
 if(shuffling)glassLight(sat(brightness),tick<22,glassTone,inkTone);
 float circle=shuffling?1.f-ease((tick-27)/7.f):0.f;
 const float highlight=shuffling?.70f*sat((brightness-.0065f)/.048f)*(1-ease((brightness-.20f)/.23f)):0.f;
 float step=handView?108.f:glassView?146.f:seated?126.f:99.f;
 float base=handView?277.f:glassView?410.f:seated?487.f:461.f;
 float h=handView?55.f:glassView?77.f:seated?66.f:52.f;
 float labelY=handView?171.f:glassView?261.f:seated?361.f:362.f;
 float size=handView?42.f:glassView?60.f:seated?49.f:40.f;
 if(handView&&seatTilt()<1){
  float k=seatTilt();
  step=mix(99,step,k);base=mix(461,base,k);h=mix(52,h,k);
  labelY=mix(362,labelY,k);size=mix(40,size,k);
 }
 if(glassView&&intoGlass()<1){
  float k=intoGlass();
  step=mix(duelLead?108:99,step,k);base=mix(duelLead?277:461,base,k);h=mix(duelLead?55:52,h,k);
  labelY=mix(duelLead?171:362,labelY,k);size=mix(duelLead?42:40,size,k);
 }
 if(phase==P::Skill&&!closingTarget()){
  float k=skillFocus();
  step=mix(99,89,k);base=mix(461,431,k);h=mix(52,47,k);
  labelY=mix(362,343,k);size=mix(40,34,k);
 }
 if(waiting&&!d.breakCup){
  const float k=pickupCamera();
  base=mix(410,base,k);step=mix(146,step,k);h=mix(77,h,k);
  labelY=mix(261,labelY,k);size=mix(60,size,k);
 }
 // These settled glasses are more than a cup width apart. Marks
 // and shadows can be submitted as two layers around the animated
 // cups. Keep the original order as soon as any trick intervenes.
 bool row=phase==P::Hand&&handView&&!shuffling&&seatTilt()==1.f&&!includeFire;
 if(row)for(const auto& cup:d.cups)if(cup.side||cup.known||cup.factor>1)row=false;
 if(row){
  Paint::Stamp shades[3];
  for(int i=0;i<3;++i){
   const Vec& end=shufflePose[70][i];
   if(end.z!=0){row=false;break;}
   shades[i]={480+end.x*(step/26),base,1.3f*h,h*.25f};
  }
  if(row)p.stamps("shadow",shades,3,rgb(0,0,0,184));
 }
 Paint::Stamp unknown[3];
 for(int i=0;i<3;i++){
  const auto&c=d.cups[i];
  if(c.side==3)continue;
  const float picked=opponentPickupTime();
  const bool pickedByMe=picking()&&c.side==1;
  if(seated&&c.side&&!pickedByMe&&(c.side!=2||!waiting||!opts.animation||picked>=flips::GLASS_A_TYPEA_SELECT.duration()))continue;
  const bool opponent=waiting&&c.side==2&&picked>=0;
  bool active=pickedByMe||opponent||(!peek&&!leavingHand()&&((phase==P::Glass&&intoGlass()>.9f)||(phase==P::Target&&!touchBattle)||closingTarget())&&glass==i);
  // Until a trick or the scoring camera reveals a drink, even a spectator
  // sees only the question mark. The public rack stays in its original order.
  // Both front views in the recording clear the target's question mark
  // immediately. The value comes through the fire on frame 18 at 30 Hz.
  bool showing=phase==P::SkillEffect&&used==Check&&c.known&&pt+.00001f<.60f&&!(knownBefore&(1u<<i));
  bool known=c.known&&!shuffling&&!showing;
  Vec pose=shufflePose[fi][i]*(fi+1-tick)+shufflePose[fi+1][i]*(tick-fi);
  float x=480+pose.x*(step/26);
  float lift=pose.z*3.73f-(1-slide)*94;
  if(shuffling)lift-=pose.y*.97f;
  if(c.side&&!beforePick&&!seated)lift+=12;
  float bottom=base-lift;
  if(!row)p.center("shadow",x,bottom,1.3f*h,h*.25f,alpha(rgb(0,0,0,184),1-sat(lift/32)));
  if(opts.effects&&(circle>0||(c.known&&!shuffling))){
   // The two recorded checks rotate independently at about one radian
   // per second. During the shuffle the material starts five ticks later.
   const bool fresh=phase==P::SkillEffect&&used==Check&&!(knownBefore&(1u<<i));
   float age=max(0.f,shuffling?sec-5.f/30:fresh?pt:time-cupLitAt[i]);
   float light=(shuffling||fresh)?ease((age-.246f)/.18f):1.f;
   float a=(shuffling||fresh)?ease((age-.245f)/.112f):1.f;
   if(shuffling)a*=circle;
   if(a>0)if(auto* ring=p.art.get(tag("circleMat")))
    cupCircle(*ring,x,bottom,h,opts.animation?age:0.f,a,.67f+.33f*light,seated);
  }
  if(c.side&&!seated&&!beforePick)p.center("soft",x,bottom-h*.5f,131,144,alpha(c.side==1?mint:pink,.55f+.18f*cosf(time*6)));
  auto key=flips::GLASS_A_TYPEA_LOOP.at(time+i*.125f,true);
  if(shuffling&&sec<flips::GLASS_A_TYPEA_START.duration()+.115f)key=flips::GLASS_A_TYPEA_START.at(max(0.f,sec-.115f));
  else if(pickedByMe){
   if(pt>=.008f)key=flips::GLASS_A_TYPEA_SELECT.at(pt-.008f);
  }else if(opponent)key=flips::GLASS_A_TYPEA_SELECT.at(picked);
  // BP_Glass separates the cursor, Selected and Pick. Hover changes
  // the label. The tumbling sheet belongs to an already selected cup.
  else if(phase==P::Glass&&c.side==1&&d.chosen<d.needed)
   key=flips::GLASS_A_TYPEB.at(focusTime,true);
  // Every frame was cropped separately. Place it back on the common
  // 1200-square canvas. The idle footprint spans (403,473)..(795,1028).
  const u32 id=tag(key);
  for(auto& bounds:glassRects)if(bounds.id==id){
   float px=h*slide/555.f;
   const float left=x+(bounds.x-599)*px,top=bottom+(bounds.y-1028)*px;
   p.img(key,left,top,bounds.w*px,bounds.h*px,glassTone);
   if(highlight>0)if(auto* glint=p.art.get(id,Art::Variant::GlassGlint))
    gpu::quad(*glint,left,top,bounds.w*px,bounds.h*px,alpha(white,highlight),0,0,0,float(glint->w),float(glint->h));
   break;
  }
  // Preserve the sorting seen on the two recorded checks. The blue
  // ribbon crosses the centre number but passes behind the side label.
  const bool ignite=includeFire&&c.known&&!(knownBefore&(1u<<i));
  auto fire=[&](){
   float clock=pt+1.f/30+.00001f;
   p.center(flips::TRICKEFFECT_FIRE_A.at(clock),480+99*(i-1),321,456,342);
  };
  if(ignite&&i!=1)fire();
  if(slide>.85f&&!showing){
   float y=labelY-lift;
   bool charging=phase==P::SkillEffect&&used==Multiply&&i==target&&pt<.48f;
   if(known){
    float labelSize=active?size*1.13f:size*1.025f;
    float adjust=active?0.f:3.f*sat((h-66.f)/11.f)-(handView?2.f:0.f);
    numbers(charging?beforeMultiply:c.power,x+(active?0:.375f),y+adjust,labelSize,
            active?white:rgb(253,253,252),active,NumberArt::Glass);
   }else if(shuffling&&tick<25){
    // The rack feeds centre, right, then left on the mat. Never expose
    // the already shuffled drink identities on these introductory frames.
    int id=d.bottles[(i+2)%3];
    int power=(id==12?d.budget:strength[id])*d.multi();
    numbers(power,x,y,size,inkTone,false,NumberArt::Array);
   }else if(row)unknown[i]={x,y,0,size};
   else p.pic(active?"ink21":"ink10",x,y,size*(active?1.10f:1),active?white:inkTone);
   if(!charging&&c.factor>1&&!known)label(fmt("×%d",c.factor),x+32,y+6,18,gold);
  }
  if(ignite&&i==1)fire();
 }
 if(row)p.stamps("ink10",unknown,3,inkTone);
}
void Game::drawCard(int at,float x,float y,float height,float angle,bool selected,bool concealed,float opacity){
 if(at<0||at>=d.count||opacity<=0)return;
 const auto&c=d.cards[at];int lv=d.levelFor(run,c);
 string key=concealed?"cardback":fmt("card%d_%d",c.id,lv);
 float w=.565f*height;
 if(selected)p.center("soft",x,y,w*2.35f,height*1.6f,alpha(mint,.64f*opacity));
 p.center("shadow",x+5,y+6,w*1.24f,height*1.24f,alpha(black,.82f*opacity),angle);
 // The PC widget dims an unusable card even when it has focus.
 // Never disclose a blind card by tinting the back.
 // The deal overlay shows the original prints. Its cups still belong
 // to the completed round until turnStart() resets them.
 const bool showPrint=concealed||phase==P::Discard||phase==P::DrawCards;
 int state=showPrint?Usable:d.status(profile,run,at);
 if(state==Usable)p.center(key,x,y,w,height,alpha(white,opacity),angle);
 else if(auto* face=p.art.dimCard(tag(key),state==NeedDrunk)){
  gpu::quad(*face,x-w*.5f,y-height*.5f,w,height,alpha(white,opacity),angle,0,0,float(face->w),float(face->h));
 }else{
  const int light=state==NeedDrunk?178:113;
  p.center(key,x,y,w,height,alpha(rgb(light,light,light),opacity),angle);
 }
 if(!concealed&&c.banned)p.pic("ruleicon",x,y-38,42,alpha(white,opacity));
 if(c.ttl&&!concealed)label(fmt("%d",c.ttl),x,y-28,22,alpha(c.id==Liver?mint:blush,opacity));
}
void Game::showCardInfo(int at,bool discard,float opacity){
 if(at<0||at>=d.count)return;
 const auto& c=d.cards[at];int lv=d.levelFor(run,c);
 bool cover=inspectingHidden(at)&&!discard;
 namespace l=panelLayout;
 // Focus can move every frame. Reflow only when the chosen print,
 // translation or font has changed. A blind slot never keys by its face.
 auto& panel=handText[at%5];
 const int id=cover?0:c.id,level=cover?0:lv;
 const u32 atlas=p.body.atlas.generation;
 if(panel.lang!=device.language||panel.atlas!=atlas||
    panel.id!=id||panel.level!=level||panel.hidden!=cover){
  panel.lang=device.language;panel.atlas=atlas;panel.hidden=cover;
  panel.id=id;panel.level=level;panel.need=-1;
  panel.heading=get("SYS_05BTN_ING_020");
  panel.name=cover?"？？？":cardText(id,lv);
  if(!cover&&id<Liver)panel.name+=lv==4?"  MAX":fmt("  Lv. %d",lv);
  const string detail=cover?ruleText(Blind,1):cardText(id,lv,1);
  const auto block=p.body.layout(detail,l::cardBodySize,451,4);
  panel.count=block.count;panel.size=block.size;
  for(int i=0;i<block.count;i++){
   const auto& line=block.rows[i];
   panel.body[i].assign(detail,line.start,line.end-line.start);
  }
 }
 // WB_CommonDialogue anchors the bottom edge. The original size box
 // vertically centres one or two lines, with 16 px between baselines.
 const auto state=d.status(profile,run,at);
 const bool passive=state==Passive;
 const bool unavailable=state!=Usable||discard;
 const u32 ink=passive?rgb(128,128,128):unavailable?rgb(190,190,190):white;
 const int lines=panel.count;
 const float by=537.f-l::cardInfoH-16.f*max(0,lines-2);
 p.img("box",480-l::cardInfoW*.5f,by,l::cardInfoW,537-by,alpha(white,opacity));
 label(panel.heading,480,by+8,l::cardTypeSize,alpha(ink,opacity),1,171);
 p.center("cardObi",480,by+31.5f,l::cardRibbonW,l::cardRibbonH,alpha(ink,opacity));
 p.title.draw(panel.name,480,by+25,l::cardNameSize*l::cardNameScale,alpha(black,opacity),1,243,1.f/l::cardNameScale);
 if(!discard)p.pic("helpIcon",698.5f,by+22.5f,22,alpha(ink,opacity));
 u32 body=passive?rgb(0,118,70):unavailable?rgb(0,177,104):l::cardInk;
 if(auto color=alpha(body,opacity);color>>24){
  const float y=by+(lines>1?50.5f:58.5f),step=panel.size*(16.f/l::cardBodySize);
  Font::Run rows[4];
  for(int i=0;i<lines;i++)rows[i]={&panel.body[i],253.5f,y+i*step,panel.size,451,1,0};
  if(lines)p.body.drawRuns(rows,lines,color,0);
 }
 p.center("ruleDivider",480,505.5f,l::cardDividerW,l::cardDividerH,alpha(white,.7f*opacity));
 // Trick tax has its own coin and figure at the right of the ribbon.
 // The lower row is reserved for the alcohol requirement, even when
 // a passive card shows zero. Its remaining turns stay on the card.
 if(!cover){
  if(d.tax&&!discard&&!passive){
   const string amount=fmt("%d",d.tax);
   const float right=480+l::cardInfoW*.5f-l::taxRight-.5f*l::taxSpace;
   // Font_Main uses Oswald for ASCII digits. Its taller line box
   // also sets the vertical centre of the adjacent coin.
   const float cy=by+l::taxTop+.76f*l::taxSize;
   const float width=p.price.width(amount,l::taxSize);
   p.pic("coin",right-width-l::taxSpace-l::taxCoin*.5f,cy,l::taxCoin,alpha(white,opacity));
   p.price.draw(amount,right,cy-.46f*l::taxSize,l::taxSize,alpha(l::taxColour,opacity),2,42);
  }
  const int need=d.req(run,c.id,lv);
  if(need!=panel.need){
   panel.need=need;panel.cost=get("SYS_05BTN_ING_021")+fmt("：%d",need);
  }
  label(panel.cost,480,514,l::cardNeedSize,alpha(state==NeedDrunk?rgb(164,16,19):ink,opacity),1,445);
 }
}
void Game::drawDiscardFire(int index,float x,float y,float a,float progress){
 if(progress>=1.f)return;
 const auto& c=d.cards[index];
 const u32 id=tag(fmt("card%d_%d",c.id,d.levelFor(run,c)));
 constexpr float w=panelLayout::handCardW,h=panelLayout::handCardH;
 if(opts.effects){
  if(auto* tex=p.art.burnCard(id,progress)){
   // Include the flame fringe without changing the card's original pivot.
   float dx=w*Art::burnW/Art::cardW,dy=h*Art::burnH/Art::cardH;
   gpu::quad(*tex,x-dx*.5f,y-dy*.5f,dx,dy,white,a,0,0,tex->w,tex->h);return;
  }
 }
 drawCard(index,x,y,h,a,false,false,1.f-ease(progress));
}
void Game::discardHand(){
 namespace l=panelLayout;
 bool confirm=discarding(),ready=discardCount==d.count-d.handMax;
 float t=confirm?pt:0.f;
 if(t>=burnStart)return;
 float up=opts.animation?ease(duelRaise):float(duelReady);
 float y=436-choice::lift*up;
 const char* key=confirm?flips::Choise_Yes.at(max(0.f,t-.033f)):flips::Choise_Wait.at(time,true);
 int id=key[strlen(key)-1]-'0';
 const auto& box=confirm?flips::Choise_Yes_rects[id]:flips::Choise_Wait_rects[id];
 float k=.49f;
 u32 color=ready?white:rgb(255,255,255,89);
 p.img(key,871+(box.x-960)*k,y-185+box.y*k,box.w*k,box.h*k,color);
 const auto& slide=choice::duel;
 if(confirm&&t>=slide.start+slide.span)return;
 float f=confirm?ease((t-slide.start)/slide.span):0;
 float x=865+slide.x*f;y+=slide.y*f;
 p.center(duelReady?"selR":"handR",x,y,l::markRibbonW,l::markRibbonH,color);
 p.text(get("SYS_05BTN_ING_081"),x-1,y-25,l::markTextSize,color,1,160);
 padMark(palmKey(1),x-50,y-14,29);
 if(layer==Layer::None&&!confirm&&ready&&!duelReady&&(discardMask&(1u<<hand)))padMark(Ok,x+44,y-14,29);
 p.text(fmt("(%d/%d)",discardCount,d.count-d.handMax),x-1,y+1,l::markTextSize,color,1,160);
}
void Game::drawFan(int focus,bool discard,bool inspect){
 for(int j=0;j<=d.count;j++){
  bool active=j==d.count;
  int i=active?focus:j;
  if((i==focus&&!active)||i<0||i>=d.count)continue;
  const float offset=i-.5f*(d.count-1);
  float angle=clamp(offset*.105f-.02f,-.41f,.4f);
  float y=433+min(28.f,offset*offset*4)-clamp(offset*10.f,-9.f,9.f);
  // A hand kept for a duel sits higher on the first arrival than
  // a card re-entering after a trick. A retained card stays visible.
  if(phase==P::Hand&&!inspect&&!returningHand&&firstHand&&d.count==1&&duelReady)
   y-=10.f*(opts.animation?ease(duelRaise):1.f);
  float raise=inspect?(opts.animation?ease(inspectRaise):float(!inspectBack)):
               phase==P::Hand?(opts.animation?1-ease(duelRaise):float(!duelReady)):1.f;
  if(active)y-=inspect?choice::cardLift*raise+14.f*(!inspectBack):choice::cardLift*raise;
  if(!inspect)y+=2;
  if(d.count==2&&!inspect&&phase==P::Hand)y=424.f-(active?choice::cardLift*raise:0.f);
  if(inspect&&opts.animation)y+=tableMotion::enterY*(1-ease(inspectAge/tableMotion::enterDuration));
  if(!inspect&&firstHand&&phase==P::Hand&&opts.animation)y+=150*(1-ease((handEnter+.03f)/.20f));
  if(discard&&d.count==3){
   // Three cards in the overflow fan are placed independently of the
   // two-card playable hand. Hover lifts a card before it is marked.
   constexpr float tilt[]={-7.45f,-2.35f,5.1f};
   angle=tilt[i]*Deg;
   y=(i==2?433.f:427.5f)-(active?choice::cardLift:0.f);
  }
  if(!inspect)y+=rejectionOffset(i);
  float x=cardX(i);
  bool marked=discard&&(discardMask&(1u<<i));
  if(marked&&discarding()&&pt>=burnStart){
   drawDiscardFire(i,x,y,angle,sat((pt-burnStart)/burnSpan));
   continue;
  }
  drawCard(i,x,y,inspect&&active&&!inspectBack?222:200,angle,false,!discard&&inspectingHidden(i));
  if(active&&layer==Layer::None&&phase==P::Hand&&!duelReady&&!inspect&&d.status(profile,run,i)==Usable)
   padMark(Ok,x-44+97*sinf(angle),y-92-44*sinf(angle),26);
  if(active&&discard&&!discarding()&&!duelReady&&layer==Layer::None&&
     discardCount<d.count-d.handMax)
   padMark(Ok,x-44+97*sinf(angle),y-92-44*sinf(angle),26);
  if(marked){
   namespace l=panelLayout;
   p.center("shadow",x,y,l::handCardW*1.2f,l::handCardH*1.08f,alpha(black,.18f),angle);
   p.center(fmt("card%d_%d",d.cards[i].id,d.levelFor(run,d.cards[i])),x,y,l::handCardW,l::handCardH,alpha(black,l::markShade),angle);
   p.center("cardCheck",x+l::handCardW*.40f+107.f*sinf(angle),y-l::handCardH*.47f,l::markW,l::markH);
  }
 }
}
void Game::drawHand(bool discard){
 if(!d.count)return;
 if(discard){
  bool active=discarding();
  float exit=active?ease((pt-burnStart-burnSpan)/.2f):0.f;
  p.rect(0,0,W,H,alpha(black,.73f*(1.f-exit)));
  float appear=opts.animation&&!active?ease((pt-.08f)/.32f):1.f;
  if(appear>0&&exit<1.f){
   float dx=choice::coinX*(1.f-appear+exit);
   p.img("money",62+dx,124,187,45);
   boardNumber(profile.coins,137+dx,148,19,88,false);
  }
  if(!active||pt<burnStart){
   p.center("box",480,266,326,45);
   label(get("SYS_05BTN_ING_080"),480,256,17,white,1,238);
  }
  bool overHand=duelReady&&(!active||pt<.46f);
  drawFan(overHand?-1:hand,true,false);
  discardHand();
  if(!overHand)showCardInfo(hand,true,1.f-exit);
  return;
 }
 bool ready=duelReady;
 drawFan(hand,false,false);
 float rise=choice::lift*(opts.animation?ease(duelRaise):float(ready));
 // The single Duel choice is already in place on the first frame of
 // the hand. The two-handed rack, above, plays the arrival animation.
 float cy=436-rise;
 auto wait=flips::Choise_Wait.at(time,true);
 const auto& box=flips::Choise_Wait_rects[wait[strlen(wait)-1]-'0'];
 p.img(wait,871+(box.x-960)*.49f,251-rise+box.y*.49f,box.w*.49f,box.h*.49f);
 p.center(ready?"oneRFocus":"oneR",858,cy,234,50);label(get("SYS_05BTN_ING_030"),855,cy-11,19,white,1,179,true);
 padMark(palmKey(1),812,cy+3,29);
 if(!ready)showCardInfo(hand,false);
}
void Game::drawHandExit(){
 // The targeted trick leaves at the top as the other cards slide down.
 // In the recorded two-check sequence the information panel and palm
 // fade together over nine 60 Hz samples, before the cut to the table.
 if(pt>=cardExit||usedAt<0||usedAt>=d.count)return;
 const float k=sat(pt/cardExit),fade=1.f-k;
 for(int i=0;i<d.count;i++)if(i!=usedAt){
  const float off=i-.5f*(d.count-1);
  const float y=435+min(28.f,off*off*4)-clamp(off*10.f,-9.f,9.f);
  drawCard(i,cardX(i),(d.count==2?436.f:y)+42*k*k*k,200,clamp(off*.105f-.02f,-.41f,.4f),false,inspectingHidden(i));
 }
 float off=usedAt-.5f*(d.count-1);
 float y=435+min(28.f,off*off*4)-clamp(off*10.f,-9.f,9.f)-choice::cardLift;
 // PlayCardUseAnim is separate from the Error track. Measure its brief
 // enlargement, upward motion and opacity against both recorded uses.
 if(d.count==2)y=424.f-choice::cardLift;
 float flight=d.count==1?39.f*ease((k-.23f)/.70f):38.f*ease((k-.34f)/.82f);
 float lift=3.8f*ease(k/.22f)*(1-ease((k-.22f)/.25f))-flight;
 float scale=1.f+.057f*ease((k-.17f)/.17f)*(1-ease((k-.35f)/.25f));
 float opacity=1.f-ease((k-.067f)/(d.count==1?.86f:1.04f));
 drawCard(usedAt,cardX(usedAt),y+cardRelease+lift,198.f*scale,
          clamp(off*.105f-.02f,-.41f,.4f),false,false,opacity);
 auto wait=flips::Choise_Wait.at(time,true);
 const auto& box=flips::Choise_Wait_rects[wait[strlen(wait)-1]-'0'];
 p.img(wait,871+(box.x-960)*.49f,251+box.y*.49f,box.w*.49f,box.h*.49f,alpha(white,fade));
 p.center("oneR",858,436,234,50,alpha(white,fade));
 label(get("SYS_05BTN_ING_030"),855,425,19,alpha(white,fade),1,179,true);
 showCardInfo(usedAt,false,fade);
}
void Game::drawDuelHand(){
 // The right hand snaps before the close view of the three glasses.
 // Use the same animated array and canvas registration as confirmation.
 float t=pt/duelLead;
 float fade=opts.effects?1-ease((t-.86f)/.40f):float(t<1);
 if(fade>0)p.img("cutin",0,0,W,H,alpha(white,fade));
 if(t>=.83f)return;
 drawFan(-1,false,false);
 const char* key=flips::Choise_Yes.at(max(0.f,t-.033f));
 const auto& box=flips::Choise_Yes_rects[key[strlen(key)-1]-'0'];
 float k=.49f;
 p.img(key,871+(box.x-960)*k,221+box.y*k,box.w*k,box.h*k);
 const auto& slide=choice::duel;
 if(t<slide.start+slide.span){
  float k=ease((t-slide.start)/slide.span);
  float x=865+slide.x*k,y=410+slide.y*k;
  p.center("oneRFocus",x,y,234,50);
  label(get("SYS_05BTN_ING_030"),x-2,y-11,19,white,1,183,true);
 }
}
void Game::drawDeal(){
 if(!d.drawn)return;
 // The wide shot precedes the deal overlay by two display frames at 30 Hz.
 if(keepResult()){drawDrinkResult(scoreDuration());return;}
 using namespace tableMotion;
 float at=dealClock(),left=dealDuration()-at;
 float fade=ease((at-.055f)/openDuration)*ease(left/closeDuration);
 p.rect(0,0,W,H,alpha(black,.73f*fade));
 float edge=ease(at/edgeDuration)*ease(left/closeDuration);
 p.center("cutin",480,272,W*(1.06f-.06f*edge),540*(1.06f-.06f*edge),alpha(white,ease(at/.08f)*ease(left/closeDuration)));
 if(left<closeDuration)return;
 // WB_MainGame_DrawCard uses a row of glass widgets. All drawn cards
 // turn over in the same row, then the whole hand is laid out again.
 const bool dealt=at>=1.40f;
 const int count=dealt?d.count:d.firstCard;
 float join=at-(dealt?1.40f:.04f);
 float lift=enterY*(1-ease(join/enterDuration));
 if(join>=0)for(int i=0;i<count;i++){
  float off=i-.5f*(count-1);
  float x=405+off*min(112.f,547.f/max(1,count-1));
  float y=i==0?435.f:425.f;
  drawCard(i,x,y+lift,196,clamp(off*.105f-.025f,-.41f,.4f),false,inspectingHidden(i));
 }
 if(dealt||at<.035f)return;
 float spacing=min(126.f,600.f/max(1,d.drawn-1));
 for(int i=d.firstCard;i<d.count;i++){
  float x=480.f+(i-d.firstCard-.5f*(d.drawn-1))*spacing;
  if(at<.55f){
   p.pic("T_GLASS_A_TYPEA_LOOP_0001",x,270,85.f);
   continue;
  }
  int sample=clamp(int((at-.55f)*30.f),0,9);
  float w=108.f*cardScale[sample][0];
  float h=186.f*cardScale[sample][1];
  float y=247.f+fallY*ease((at-1.06f)/fallDuration);
  const auto& c=d.cards[i];
  const string key=inspectingHidden(i)?"cardback":fmt("card%d_%d",c.id,d.levelFor(run,c));
  p.center(key,x,y,w,h);
 }
}
void Game::drawRules(bool choose){
 if(!choose||ruleIntro())return;
 bool combo=d.choices[1]!=0;
 if(phase==P::RulesPick&&sel&&pt>=.92f)return;
 drawBothHands(get("SYS_05BTN_ING_050"),get("SYS_05BTN_ING_051"),sel,d.ruleCost(run),phase==P::RulesPick?sat(pt/min(1.f,phaseLen)):0);
 for(int i=0;i<(combo?2:1);++i){
  int id=d.choices[i];float y=combo?222+122*i:343;
  box(234,y,492,121);
  label(get("SYS_05BTN_ING_040"),480,y+9,13,white,1,240,true);
  p.pic("helpIcon",698,y+22,23);
  p.center("pink",480,y+38,282,22);
  p.text(ruleText(id),480,y+25,21,black,1,254,true);
  p.paragraph(ruleText(id,1),254,y+55,16,446,3,rgb(255,66,133),0,1.14f);
  p.center("ruleDivider",480,y+109,446,1.5f,alpha(paper,.78f));
 }
}
void Game::drawBurn(){
 // UE's card burn material uses T_FireNoise. The Vita path samples the
 // same field at 16 points along the shrinking edge, with no shader pass.
 constexpr float duration=.43f;
 if(!opts.animation||!opts.effects||pt>=duration||used<1||used>10)return;
 auto*t=p.art.get(tag(fmt("card%d_%d",used,usedLv)));if(!t)return;
 float progress=sat(pt/duration),f=1-progress;
 float h=169.f,w=h*.565f;
 float x=clamp(cardX(usedAt),113.f,830.f)-w*.5f,top=322-41*progress;
 const float opacity=sat(f*3);
 if(!(alpha(white,opacity)>>24))return;
 const u32 paperTint=alpha(white,opacity),redEdge=alpha(rgb(249,84,45),opacity),hotEdge=alpha(gold,opacity);
 p.center("soft",x+w*.5f,top+h*f,188,86,alpha(rgb(254,85,54),.58f*f));
 for(int i=0;i<16;++i){
  float n=p.art.fire[int(pt*24)%12][i]/255.f;
  float edge=sat(f*1.30f-.15f+(n-.5f)*.38f);
  if(edge<=0)continue;
  float l=x+w*i/16.f,dx=w/16.f;
  gpu::quad(*t,l,top,dx+.5f,h*edge,paperTint,0,t->w*i/16.f,0,t->w/16.f,t->h*edge);
  float thick=min(9.f,edge*h)*(.36f+n);
  // Adjacent strips overlap. Keep their order, but submit the red
  // edge and its gold tip as one coloured triangle list.
  const gpu::Fill rim[]={
   {l,top+h*edge-thick,dx+.3f,thick,redEdge},
   {l,top+h*edge-2,dx+.3f,2,hotEdge}
  };
  gpu::rectangles(rim,2);
 }
}
float Game::coinOffsetAt(float age){
 // Cubic interpolation with the incoming and outgoing tangents of
 // WB_CoinFlipResult. The original coin does not change size on impact.
 const auto& frames=choice::resultMotion;
 for(int i=1;i<4;i++)if(age<frames[i].t){
  auto a=frames[i-1],b=frames[i];
  float dt=b.t-a.t,u=sat((age-a.t)/dt),v=1.f-u;
  return mix(a.y,b.y,ease(u))+dt*u*v*(a.slope*v-b.slope*u);
 }
 return frames[3].y;
}
void Game::drawSkillBase(){
 drawGlasses(false);
 if(phase==P::Skill&&!closingTarget()&&opts.effects&&layer==Layer::None){
  // Shade the edges in place. Do not blur, warp or re-sample the
  // bartender, board and glasses under the action.
  float strength=skillFocus();
  // During a fade the two alphas have separate curves. Only combine
  // them at full strength, bypassing the transparent-centre mesh.
  auto& shade=p.art.trickShade;
  if(strength==1.f&&shade.handle)gpu::quad(shade,0,0,W,H,white,0,0,0,shade.w,shade.h);
  else if(strength>0){
   p.rect(0,0,W,H,alpha(rgb(0,0,10,53),strength));
   p.img("focusEdge",0,0,W,H,alpha(white,strength));
  }
 }
 if(phase==P::FlipCoin||phase==P::CoinResult)p.rect(0,0,W,H,alpha(black,choice::flipDim));
}
void Game::drawSkill(gpu::Quad& action){
 if(phase==P::FlipCoin||phase==P::CoinResult){
  if(phase==P::CoinResult){
   float age=opts.effects&&opts.animation?pt:choice::resultMotion[3].t;
   float q=ease(age/choice::resultMotion[1].t);
   p.center(devilCoin?"coinTail":"coinFace",480,272+coinOffsetAt(age),choice::flipWidth,choice::flipHeight,alpha(white,q));
  }else{
   const char* frame=flips::COINFLIP_A_1212_cells[coinFrame()];
   auto* sprite=p.art.get(tag(frame));
   if(sprite)p.center(frame,480,272,124,124.f*sprite->h/sprite->w);
   if(layer==Layer::None)padMark(Ok,554,273,30);
  }
  if(speakTime>0&&!saying.empty())label(saying,480,32,17,white,1,780);
  return;
 }
 // Coin tossing uses the same bordered hand film as the other cards.
 // The interactive coin widget only appears once the film has finished.
 if(closingTarget()){
  p.img("cutin",0,0,W,H);
  actionButton(get("SYS_05BTN_SET_052"),810,441,Back);
  p.rect(0,0,W,H,alpha(black,sat(pt/.25f)));
  return;
 }
 float s=skillClock();
 if(action.film)Movie::drawFilmPieces(action);
 else if(action.texture.handle)gpu::submitQuad(action.texture,action.x,action.y,action.w,action.h,action.color,
                                              action.angle,action.sx,action.sy,action.sw,action.sh);
 else p.film(actionMovie(used),s);
 if(target<0)drawBurn();
 actionButton(get("SYS_05BTN_EVT_000"),690);
 actionButton(get("SYS_05BTN_SET_052"),810,441,Back);
 if(opts.effects&&phaseLen>1.3f){
  float fade;
  if(checkLead>0){
   float left=phaseLen-pt;
   fade=max(1.f-sat((s-.073f)/.30f),1.f-sat((left+.019f)/.27f));
   if(left<.40f&&speakLength>0&&!saying.empty())label(saying,480,32,17,white,1,780);
  }else fade=(1.f-ease(pt/.19f))+.67f*ease((pt-phaseLen+.23f)/.23f);
  if(fade>0)p.rect(0,0,W,H,alpha(black,fade));
 }
}
void Game::actionButton(const string& s,float x,float cy,u32 action){
 // WB_Common_SkipButton and WB_Common_TrickCancelButton use a plain
 // Slate border. The ornate pause button has a different silhouette.
 const u32 line=rgb(255,255,255,123);
 const gpu::Fill border[]={
  {x-54,cy-13,108,27,rgb(0,0,0,216)},
  {x-53,cy-14,106,1,line},{x-53,cy+14,106,1,line},
  {x-55,cy-12,1,25,line},{x+54,cy-12,1,25,line},
  {x-54,cy-13,1,1,line},{x+53,cy-13,1,1,line},
  {x-54,cy+13,1,1,line},{x+53,cy+13,1,1,line}
 };
 gpu::rectangles(border,int(sizeof(border)/sizeof(border[0])));
 const bool storySkip=screen==Screen::Script&&!showingLevel();
 const bool show=keyHints&&layer==Layer::None&&!cleanView&&!leaving;
 if(show&&storySkip){
  p.rect(x-48,cy-8,39,16,paper);p.text(keyName(Start),x-28.5f,cy-7,12,ink,1,35);
 }else if(show){
  padMark(action,x-27,cy,23);
 }
 label(s,x+(show?(storySkip?20.f:9.f):0.f),cy-7,15,white,1,show?(storySkip?55.f:70.f):100.f);
}
void Game::drawSkillEffect(){
 using namespace flips;
 float cx=target<0?480:480+99*(target-1);
 if(used==Multiply)p.center(TRICKEFFECT_THUNDER_A.at(pt),cx,321,456,342);
 else if(used==Smash)p.center(TRICKEFFECT_HAMMER_A.at(pt),cx,305,456,342);
 else if(used==Flip)p.center(TRICKEFFECT_SMOKE_A.at(pt),cx,321,456,342);
 else if(used==Bell)p.pic(TRICKEFFECT_CONFUSE_A.at(pt),480,217,247);
 if(!saying.empty()){
  // Reveal one caption unit at a time as the flame ignites.
  int count=used==Check&&opts.animation?int(pt*20):999;
  size_t end=0;
  while(end<saying.size()&&count-->0){
   ++end;
   while(end<saying.size()&&(static_cast<unsigned char>(saying[end])&0xc0)==0x80)++end;
  }
  if(end)label(saying.substr(0,end),480,32,17,white,1,780);
 }
}
namespace {
const flips::Sheet* ruleSheet(FamCut cut){
 using namespace flips;
 // Asset order in DA_FamTrickCutIn. Do not select by similar names.
 static constexpr const Sheet* sheets[]={
  nullptr,&FAM_TRICK_TYPE_BOTTLE,&FAM_TRICK_TYPE_RULE,&FAM_TRICK_TYPE_CARD,
  &FAM_TRICK_TYPE_BOTTLE_BOTTLE,&FAM_TRICK_TYPE_BOTTLE_RULE,&FAM_TRICK_TYPE_BOTTLE_CARD,
  &FAM_TRICK_TYPE_RULE_RULE,&FAM_TRICK_TYPE_RULE_CARD,&FAM_TRICK_TYPE_CARD_CARD
 };
 static_assert(sizeof(sheets)/sizeof(*sheets)==int(FamCut::CardCard)+1,"Rule sheets");
 return sheets[int(cut)];
}
// Prime only the next few cels. A submission never blocks or replaces
// a missing frame with a previous one. The render path is authoritative.
void nextCells(Art&art,const flips::Sheet&back,float sec,const flips::Sheet* front=nullptr){
 int start=max(0,int(sec*back.rate));
 // Count distinct cels instead of time slots. Result tracks hold one
 // image for nine slots before a pair of very short changes.
 int future=0;u32 previousBack=0,previousFront=0;
 for(int j=start;j<start+back.size&&future<7;j++){
  if(j>=back.size&&!front)break;
  u32 a=tag(back.cells[j%back.size]),b=front?tag(front->cells[j%front->size]):0;
  if(a==previousBack&&b==previousFront)continue;
  if(!art.anticipate(a,art.grade)||(b&&!art.anticipate(b,art.grade)))break;
  previousBack=a;previousFront=b;++future;
 }
}
// Hold both layers of each unique pose until the entire score sequence
// ends. A missed texture must not stop later already-resident poses
// from having their LRU time refreshed during the first long hold.
void prepareResult(Art& art,const string& clip,int grade){
 if(auto* native=scorePose::lookup(clip,art)){
  native->warm(art,grade);
  if(grade==Art::sleeveLight||grade==Art::secondSleeveLight)
   art.anticipate(grade==Art::sleeveLight?tag("sleeveEdge1"):tag("sleeveEdge2"),0);
  return;
 }
 using namespace flips;
 auto layers=[&](const Sheet& back,const Sheet& front){
  u32 lastBack=0,lastFront=0;
  for(int j=0;j<back.size;j++){
   u32 bk=tag(back.cells[j]),fg=tag(front.cells[j%front.size]);
   if(lastBack!=bk)art.anticipate(bk,grade);
   if(lastFront!=fg)art.anticipate(fg,grade);
   lastBack=bk;lastFront=fg;
  }
 };
 if(clip=="pair:judgeB")layers(FAM_RESULT_A_TYPEB_01_BACK,FAM_RESULT_A_TYPEB_01_FRONT);
 if(clip=="pair:judgeA")layers(FAM_RESULT_A_TYPEA_01_BACK,FAM_RESULT_A_TYPEA_01_FRONT);
 if(clip=="pair:judgeC")layers(FAM_RESULT_A_TYPEC_01_BACK,FAM_RESULT_A_TYPEC_01_FRONT);
 if(clip=="pair:idle")layers(FAM_STANDBY_A_TYPEC_02_BACK,FAM_STANDBY_A_TYPEC_02_FRONT);
}
}
size_t Game::battleEnd()const{
 if(!opts.animation||speakTime<=0)return saying.size();
 return dialogueEnd(speakLength-speakTime);
}
void Game::battleCaption(float y,float maxWidth){
 size_t end=battleEnd();
 if(!end)return;
 // Wrap against the whole spoken line so the typewriter never moves
 // completed words when a longer translation fills the next row.
 auto block=p.body.layout(saying,16.3f,maxWidth,3);
 float x=480.f-block.width*.5f+(block.count>1?.8f:0.f),top=y-(block.count-1)*7.f;
 auto layerText=[&](float dx,float dy,u32 tint){
  p.body.drawBlock(saying,block,x+dx,top+dy,maxWidth,tint,0,22.f,choice::shear,end);
 };
 layerText(-.83f,-.5f,rgb(5,1,10,190));layerText(.87f,1.3f,rgb(5,1,10,232));layerText(0,0,white);
}
// Use the targeting and hand animation to stage the twelve rotating
// images and two faces. Stop at the first new request so foreground
// art keeps priority, including when a player skips the hand movie.
static void anticipateCoin(Art& art){
 u32 previous=0;
 for(const char* cell:flips::COINFLIP_A_1212_cells){
  const u32 id=tag(cell);
  if(id==previous)continue;
  if(!art.anticipate(id,art.grade))return;
  previous=id;
 }
 if(art.anticipate(tag("coinFace"),art.grade))art.anticipate(tag("coinTail"),art.grade);
}
void Game::drawBattle(){
 if(p.art.worker&&used==Flip&&(phase==P::Target||phase==P::Skill||phase==P::FlipCoin))
  anticipateCoin(p.art);
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 traceStart=micros();
#endif
 string& clip=battleClip;clip.clear();float ht=pt;
 // Choose each performance from its own PC row. The same score can map
 // to an entirely different take after a level change or a tenth round.
 using F=FamMotion;
 bool looping=false,blinking=false;
 // The player's skill movie has its own stream. Do this only after
 // selection settles, so running across several cards stays responsive.
 if(p.art.worker&&opts.animation&&(phase==P::Hand||phase==P::Target)&&
    focusTime>.14f&&hand>=0&&hand<d.count&&d.status(profile,run,hand)==Usable){
  int id=d.cards[hand].id;
  if(id>=Check&&id<=Reset){
   u32 movie=tag(actionMovie(id));
   if(p.overlay.clip!=movie||p.overlay.preferSmall)
    p.overlay.hintAction(p.movies,movie);
  }
 }
 if(p.art.worker&&(phase==P::Reveal||phase==P::Rules||(phase==P::DrawCards&&d.ruleDue()))){
  u32 next=tag(phase==P::Reveal?(finalToast()?"T_FAM_CHEERS_A_TYPEC_02":famMotion(F::Cheers).clip):
               famMotion(phase==P::Rules?F::SuggestYes:F::Suggest).clip);
  const int light=phase==P::Reveal?toastLighting(p.actor.grade):p.actor.grade;
  // Consecutive rounds can leave the very same toast at its final
  // frame. The reveal owns this stream until the next toast starts.
  // prime() checks the decoded picture and the pending queue.
  if(phase==P::Reveal||p.overlay.clip!=next)
   p.overlay.prime(p.movies,next,next==tag("T_FAM_CHEERS_A_TYPEA")?23:0,light);
 }
 // The first second of the regular toast uses seven hand-painted
 // poses. The default light is resident. Other looks need their own
 // upload before each cel appears, even on a return to the same table.
 // Use the idle worker during cup selection before the movie stream
 // starts seeking. Do not start a seek or wait on it on this path.
 const bool choosingCup=phase==P::Glass&&!d.breakCup&&intoGlass()==1.f;
 if(p.art.worker&&(choosingCup||phase==P::Reveal||(phase==P::Cheers&&pt<1.f))&&
    !finalToast()&&!strcmp(famMotion(F::Cheers).clip,"T_FAM_CHEERS_A_TYPEA")){
  static constexpr auto poses=[]{
   std::array<u32,flips::FAM_CHEERS_A_TYPEA.size> result{};
   int count=0;
   for(const char* cell:flips::FAM_CHEERS_A_TYPEA_cells){
    const u32 key=tag(cell);
    if(!count||key!=result[count-1])result[count++]=key;
   }
   return result;
  }();
  // There is one worker slot. Revisit the next missing pose next frame.
  const int light=toastLighting(p.art.grade);
  for(u32 key:poses)if(!key||!p.art.anticipate(key,light))break;
 }
 if(phase==P::Cheers&&p.art.worker){
  u32 incoming=tag(drinkClip());
  u32 toast=tag(finalToast()?"T_FAM_CHEERS_A_TYPEC_02":famMotion(F::Cheers).clip);
  if(p.overlay.clip==toast&&p.actor.clip!=incoming)p.actor.prime(p.movies,incoming,0,toastLighting(p.actor.grade));
 }
 // GA_MainGameState_ShuffleDrinksOnBoard asks the chooser for Idle.
 // Keep the sitting pose playing through the shuffle.
 if(phase==P::Cheers)clip=finalToast()?"T_FAM_CHEERS_A_TYPEC_02":famMotion(F::Cheers).clip;
 else if(phase==P::Drink){clip=drinkClip();ht+=.09f;}
 else if(phase==P::Judge||keepResult()){
  clip=famMotion(resultStrong()?F::ResultStrong:F::ResultWeak).clip;
  // The PC result take repeats its thirteen cells in about 0.57 s.
  // Position the short head tilt at the same beat as the first tick.
  looping=true;ht=keepResult()?scoreDuration()+dealClock():scoreClock();
  if(clip=="T_FAM_RESULT_A_TYPEA_02"){
   // Use the measured 0.572 s cycle and 83 ms lead. The first
   // request is still cel 1. Only the picture follows this clock.
   const auto at=[](float s){return s*.947f+.083f;};
   const float stop=scoreDuration()-.05f;
   ht=at(min(ht,stop));
#ifdef __vita__
   if(phase==P::Judge&&opts.animation&&d.result==Continue&&phaseLen-pt<.5f&&p.actor.clip==tag(clip))
    p.actor.prepareHeldLight(at(stop),p.actor.grade);
#endif
  }
 }
 else if(phase==P::Rules||phase==P::RulesPick){
  bool accept=phase==P::RulesPick&&sel&&pt>=.82f;
  clip=famMotion(accept?F::SuggestYes:F::Suggest).clip;
  if(accept)ht=pt-.82f;
  else if(phase==P::RulesPick||d.ruleChanges)ht+=.65f;
 }else if(phase==P::Cutin&&pt<phaseLen*.58f){
  clip=famMotion(F::SuggestYes).clip;ht=pt+.82f;
 }
 else if(actorFace==1){
  clip=famMotion(F::Idle).clip;ht=stageTime;looping=true;
  if(clip=="T_FAM_STANDBY_A_TYPEA_01"&&fmodf(stageTime,5.75f)<.24f&&stageTime>2){
   clip="T_FAM_STANDBY_A_TYPEA_MABATAKI";looping=false;blinking=true;
   ht=Movie::blinkFirst/24.f+fmodf(stageTime,5.75f);
  }
 }
 if(p.art.worker&&opts.animation){
  if(phase==P::Rules||phase==P::RulesPick||phase==P::Cutin){
   auto cel=ruleSheet(famCut(d.choices[0],d.choices[1]));
   if(cel)nextCells(p.art,*cel,phase==P::Cutin?pt+.035f:0.f);
   else if(phase==P::RulesPick&&sel&&p.overlay.clip!=tag("T_FAM_RULE_CUTIN"))
    p.overlay.prime(p.movies,tag("T_FAM_RULE_CUTIN"));
  }
  else if(phase==P::Skill&&used==Check&&phaseLen-pt<.70f)nextCells(p.art,flips::TRICKEFFECT_FIRE_A,0);
  else if(phase==P::SkillEffect&&used==Check)nextCells(p.art,flips::TRICKEFFECT_FIRE_A,pt+2.f/30);
 }
 if(p.art.worker){
  if(phase==P::Judge){
   prepareResult(p.art,clip,scoreLighting(p.art.grade,clip.c_str()));
   if(d.result==Continue&&opts.animation&&phaseLen-pt<.55f){
    if(auto* native=scorePose::lookup(clip,p.art))native->handoff(p.art,p.art.grade,scoreDuration());
   }
   if(d.result!=Continue&&phaseLen-pt<2.1f)prepareReaction(d.result);
  }
  else if((phase==P::Drink||phase==P::KissAction)&&phaseLen-pt<2.1f&&nextResult[0]){
   if(!strncmp(nextResult,"pair:",5))prepareResult(p.art,nextResult,scoreLighting(p.art.grade,nextResult));
   else if(phase==P::Drink&&!d.kiss&&p.overlay.clip!=tag(nextResult))
    p.overlay.prime(p.movies,tag(nextResult),!strcmp(nextResult,"T_FAM_RESULT_A_TYPEA_02")?1:0,scoreLighting(p.actor.grade,nextResult));
  }
 }
 // Faces can change level after the score is applied. Use the interval
 // while the glasses are upright to request the exact hand that will turn.
 // Reaction and rule cels already had first use of the shared worker.
 if(p.art.worker&&d.count>0&&
    ((phase==P::DrawCards&&d.drawn&&dealClock()<.55f)||
     (phase==P::Judge&&d.result==Continue&&phaseLen-pt<.55f)||
     (phase==P::Bottle&&pt<.55f))){
  for(int n=0;n<d.count;n++){
   const Card& card=d.cards[n];
   u32 image=inspectingHidden(n)?tag("cardback"):tag(fmt("card%d_%d",card.id,d.levelFor(run,card)));
   if(!p.art.anticipate(image,p.art.grade))break;
  }
 }

 if(phase==P::RulesPick&&finalMotion()&&phaseLen>0)ht=pt*.79f/phaseLen;
 if(phaseLen>0&&!opts.animation&&!blinking)ht*=max(1.f,2.4f/phaseLen);
 float zoom=closeUp(phase)?1.32f:1.f;
 if(phase==P::Cheers)zoom=mix(1.f,1.32f,ease(pt*2.7f));
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 traceScene=micros();u32 traceLoads=p.art.foregroundLoads;
#endif
 const float transferAt=phase==P::KissAction?pt*skillDuration/max(.05f,phaseLen):0;
 const bool covered=phase==P::KissAction&&layer==Layer::None&&
                    p.coverTable("T_PLAYER_PUKEYKISS_A",transferAt);
 // Use the exposed centre only when the hand frame drawn below is
 // completely opaque around the outside. Never clip a fade or a menu.
 gpu::Quad action{};
 if(layer==Layer::None&&p.allowReuse){
  if(phase==P::Skill&&!closingTarget()&&!p.overlay.grade&&p.overlay.bottom==H){
   p.overlay.play(p.movies,tag(actionMovie(used)),skillClock(),false,0,0,W,H,white,0,
                  p.world.quality==Quality::Fast,&action);
   p.startHandWindow(&action);
  }else if(closingTarget()||((phase==P::Hand||phase==P::Target||phase==P::Discard)&&
                              (!firstHand||handIn()==1.f)))p.startHandWindow();
 }
 if(!covered)backdropScene(camTilt,actorFace,clip,ht,looping,zoom);
#ifdef __vita__
 // Prepare the blink only in the tail of the idle interval. Keep
 // stageTime and the original six-cel playback above untouched.
 if(looping&&actorFace==1&&fmodf(stageTime,5.75f)>=5.3f)p.actor.anticipateBlink(p.movies);
#endif
 // During a pour the level can move without changing the displayed
 // integer. Keep the two liquid strips live until both settle. The
 // exact float still participates in the key when close to an integer.
 auto steady=[](float v){return fabsf(v-float(int(v+.5f)))<.001f;};
 const bool sharedFlow=syncAtmosphere()&&steady(visualP)&&steady(visualF);
 const bool settled=settleScore(sharedFlow);
 const bool rackReady=settled&&p.recording.panel.rack[0]!=0;
 const bool cupsReady=settled&&p.recording.panel.cups[0]!=0;
 const bool boardOnTable=settled?
   p.finishTable([](void* game){
    auto& owner=*static_cast<Game*>(game);
    owner.drawHud(owner.p.recording.panel.flow?BoardPart::All:BoardPart::Panel);
    if(owner.p.recording.panel.rack[0])owner.drawRackBase(480,327,0);
    if(owner.p.recording.panel.cups[0])owner.drawSkillBase();
   },this):p.finishTable();
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 traceTable=micros();
 if(phase==P::Judge&&clip.compare(0,5,"pair:")==0&&traceLoads!=p.art.foregroundLoads){
  p.art.resultLoads+=p.art.foregroundLoads-traceLoads;
  log("Score immediate %s forecast %s grade=%d time=%.3f layers=%u",clip.c_str(),nextResult,p.art.grade,ht,p.art.foregroundLoads-traceLoads);
 }
 if(traceTable-traceStart>30000)
  log("Battle phase %d clip %s at %.3f prepare %.2f scene %.2f ms",int(phase),clip.c_str(),ht,(traceScene-traceStart)*.001f,(traceTable-traceScene)*.001f);
#endif
 if(layer==Layer::Pause||(previous==Layer::Pause&&layer!=Layer::None))return;
 if(layer==Layer::Inspect||(layer==Layer::Guide&&previous==Layer::Inspect)){
  drawBoard(713,256,.9f);
  if(phase==P::Bottle)drawRack(480,327,0,false);
  return;
 }
 if(seeTable()){
  drawBoard(713,256,.9f);
  drawGlasses(false);
  float lower=opts.animation&&opts.effects?ease((lt-.12f)/.20f):1.f;
  if(lower>.001f)drawRack(232,324-345*(1-lower),0,false);
  return;
 }
 if(phase==P::KissAction){
  float seconds=transferAt;
  if(!covered)p.film("T_PLAYER_PUKEYKISS_A",seconds);
  constexpr float start[]={1.5f,1.3f,1.35f,1.35f},next[]={4.2f,4.25f,4.25f,4.25f},end[]={9.25f,9.45f,9.85f,9.2f};
  if(seconds>start[kissVariant]&&seconds<end[kissVariant]){
   int id=kissVariant*10+(seconds>=next[kissVariant]);
   p.img("fontShade",0,382,W,162,white);
   p.paragraph(get(fmt("BATTLE_TRICK_PUKEYKISS_%03d",id)),480,450,21,802,3,paper,1);
  }
  return;
 }
 if(phase==P::Start){
  // Both the opening and subsequent rounds show the table and
  // the live board alone. The tier and round enter in the upper right.
  if(!boardOnTable)drawHud();
  else if(!sharedFlow)drawHud(BoardPart::Liquid);
  return;
 }
 if(phase==P::Cutin){
  const auto cut=famCut(d.choices[0],d.choices[1]);
  // Bottle and Card singles were painted on 720x720. Rule singles
  // and all combos use 1280x720. The alternate movie is already 16:9.
  float at=pt*flips::FAM_TRICK_TYPE_RULE.duration()/max(.1f,phaseLen);
  drawHud();
  if(const auto* cel=ruleSheet(cut)){
   float width=(cut==FamCut::Bottle||cut==FamCut::Card)?540.f:960.f;
   p.img(cel->at(at),480-width*.5f,2,width,540);
  }else p.overlay.play(p.movies,tag("T_FAM_RULE_CUTIN"),at,false,0,2,960,540);
  if(!saying.empty())battleCaption(35,787);
  return;
 }
 if(!boardOnTable)drawHud();
 else if(!sharedFlow)drawHud(BoardPart::Liquid);
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
 u64 traceHud=micros();
 if(traceHud-traceTable>16000)log("Battle HUD phase %d at %.3f %.2f ms",int(phase),pt,(traceHud-traceTable)*.001f);
#endif
 if(phase!=P::Skill)p.endHandWindow();
 if(phase==P::Hand||phase==P::Target||phase==P::Discard)p.img("cutin",0,0,W,H,alpha(white,firstHand?handIn():1.f));
 switch(phase){
 case P::Bottle:case P::BottlePick:
  drawBottles(boardOnTable&&rackReady);
  break;
 case P::Rules:case P::RulesPick:
  drawRules(true);
  if(!saying.empty())battleCaption(35,787);
  break;
 case P::Shuffle:drawGlasses(false);break;
 case P::Hand:case P::Discard:
  if(phase==P::Hand)drawGlasses(false);
  drawHand(phase==P::Discard);
  break;
 case P::Glass:{
  drawGlasses(false);
  if(duelLead>0){
   drawDuelHand();
   if(snapping()){
    if(!saying.empty())battleCaption(lastVoice==int(phase)?32.f:104.f,710);
    return;
   }
  }
  float opacity=opts.animation?ease((pt-duelLead+.016f)/choice::guideIn):1;
  p.center("dialogueMain",480,479,336,47,alpha(white,opacity));
  string msg=d.needed==2?numberText("PSV_CHOOSE_TWO",d.chosen):get("SYS_BATTLE_GRASSCHOSEN");
  const bool show=layer==Layer::None&&keyHints;
  label(msg,show?492.f:480.f,469,18,alpha(white,opacity),1,show?202.f:313.f);
  if(show){
   padMark(Ok,492-min(101.f,p.body.width(msg,18)*.5f)-21,479,28,opacity);
   padMark(Left,346,479,24,opacity);padMark(Right,614,479,24,opacity);
  }
  break;
 }
 case P::Target:{
  // The chosen card vanishes before the cut to the target camera.
  // Choosing or cancelling immediately still responds to the same input.
  drawGlasses(false);
  if(leavingHand())drawHandExit();
  else{
   actionButton(get("SYS_05BTN_SET_052"),810,441,Back);
   if(layer==Layer::None)padMark(Ok,480+99*(glass-1),473,26);
  }
  if(opts.animation&&opts.effects&&target<0&&pt>targetCut-5.f/30&&pt<targetCut+.29f)
   p.rect(0,0,W,H,alpha(black,sat(1.f+(pt-targetCut)*6)*(1-sat((pt-targetCut)/.29f))));
  break;
 }
 case P::Reveal:{
  drawGlasses(false);
  // GA_MainGameState_SelectGlassPlayer holds the glass between choosing
  // a cup and the first frame of the toast. Keep the unclaimed cup visible.
  if(!d.breakCup){
   float left=1-ease((handClock()-.026f)/choice::guideOut);
   if(left>0){
    p.center("dialogueMain",480,479,336,47,alpha(white,left));
    label(get("SYS_BATTLE_GRASSCHOSEN"),480,469,18,alpha(white,left),1,313);
    if(left>.35f)menuIcon(false,left);
   }
   if(!picking())p.img("Player_WaitCheer0",0,2+tableMotion::liftY*(1-pickupBlend()),W,540);
  }
  if(!saying.empty())label(saying,480,32,17,white,1,780);
  break;
 }
 case P::FlipCoin:case P::CoinResult:case P::Skill:
  if(!boardOnTable||!cupsReady)drawSkillBase();
  p.endHandWindow();drawSkill(action);break;
 case P::SkillEffect:
  drawGlasses(used==Check);drawSkillEffect();
  if(fadeFromSkill&&used!=Flip&&opts.effects&&opts.animation&&pt<.32f)
   p.rect(0,0,W,H,alpha(black,used==Check?sat(1.f-(pt+.02f)/.315f):.72f*(1-ease(pt/.32f))));
  break;
 case P::Cheers:
  drawGlasses(false);
  if(!d.breakCup)p.img(flips::Player_Cheer.at(max(0.f,pt-.04f)*max(1.f,flips::Player_Cheer.duration()/max(phaseLen,.1f))),0,2,W,540);
  if(speakTime>0)battleCaption(32,770);
  break;
 case P::Drink:
  drawGlasses(false);
  if(sipActive()&&layer==Layer::None)p.compose(pt);
  if(!d.breakCup&&pt<flips::Player_Drink.duration()+.024f)
   p.img(flips::Player_Drink.at(max(0.f,pt-.024f)*max(1.f,flips::Player_Drink.duration()/max(phaseLen,.1f))),176,2,W,540);
  if(!saying.empty()&&(pt<drinkVoiceAt||reacted))battleCaption();
  if(opts.effects&&d.player>=d.cap*.7f)p.img("vignette",0,0,W,H,alpha(pink,.45f*sinf(Pi*pt/phaseLen)));
  break;
 case P::Judge:{
  if(opts.effects&&layer==Layer::None&&scoreClock()<.34f)
   p.compose(-max(.001f,1-ease(scoreClock()/.34f)));
  if(d.over)turnText(get("SYS_05BTN_ING_070"),496,1);
  drawDrinkResult();
#if defined(PGST_ENDURANCE) || defined(PGST_TRANSITIONS)
  if(elapsed(traceHud)>.016f)log("Battle score at %.3f %.2f ms",pt,elapsed(traceHud)*1000.f);
#endif
  if(!saying.empty()&&(speakTime>0||speakLength>0))battleCaption(32,785);
  break;
 }
 case P::DrawCards:drawDeal();break;
 default:break;
 }
 if(phase==P::Bottle||(phase==P::BottlePick&&!sel)||(phase==P::Rules&&!ruleIntro())||phase==P::Glass||phase==P::Hand){
  bool bottleMenu=phase==P::Bottle||phase==P::BottlePick||phase==P::Rules;
  bool inset=phase==P::Hand||phase==P::Discard;
  if(layer!=Layer::Guide)menuIcon(inset,inset&&firstHand?handIn():intoGlass());
  float x=inset?817.f:bottleMenu?879.f:885.f,y=phase==P::Glass||phase==P::Target?309.f:bottleMenu?265.f:263.f;
  if(inset&&firstHand&&opts.animation&&opts.effects)x+=264*(1-ease((handEnter-.38f)/.41f));
  if(phase==P::Bottle&&!d.changes&&opts.animation&&opts.effects)x+=196*(1-ease((pt-.31f)/.30f));
  if(phase==P::Glass)x+=184*(1-(opts.effects&&opts.animation?ease((pt-duelLead-.43f)/.45f):1.f));
  p.center("statusFill",x,y,194,41,rgb(9,4,13,210));
  p.center("button",x,y,196,42,white);
  label(get(bottleMenu?"SYS_05BTN_ING_091":"SYS_05BTN_ING_090"),x-9,y-11,17,white,1,148);
  if(layer==Layer::None&&phase!=P::BottlePick)padMark(bottleMenu?Up:Tri,x-65,y,26);
 }
 if((phase==P::Bottle||phase==P::BottlePick||phase==P::Shuffle||phase==P::Hand||phase==P::Glass)&&!saying.empty()){
  bool heldHand=phase==P::Hand||(phase==P::Glass&&duelLead&&lastVoice!=int(phase));
  bool previousLine=firstHand&&phase==P::Hand&&lastVoice!=int(phase);
  if(!previousLine||handEnter<.19f)battleCaption(heldHand&&!previousLine?105.f:34.f,710);
 }
}
float Game::payoutDelay()const{
 // CS_EVENT_010_00 gives the very first reward immediately. The
 // fragment sequence has already completed its fall on returning.
 if(outcome!=Victory||!opts.animation||keepFragmentPose||firstVictory())return 0.f;
 if(d.over)return finalMotion()?itemLayout::lastWait:itemLayout::overWait;
 return itemLayout::fallWait;
}
float Game::resultLead()const{
 if(!opts.animation)return 0;
 if(keepFragmentPose&&outcome==Victory)return 1.1f;
 if(outcome!=Victory)return outcome==Defeat?1.52f:.96f;
 if(firstVictory())return .48f;
 if(d.over)return finalMotion()?5.5f:4.96f;
 if(run.challenge)return battleRound%10==0?1.96f:1.55f;
 if(run.tier==1)return flips::FAM_PUKE_A_01_BACK.duration()+3.08f;
 if(run.tier==2)return flips::FAM_PUKE_A_02_BACK.duration()+1.15f;
 return 1.55f;
}
bool Game::afterMatchScene()const{
 if(screen==Screen::Result)return true;
 if(screen!=Screen::Script)return false;
 return story==Story::Win||story==Story::FirstWin||story==Story::Loss||
  story==Story::ReturnKeys||story==Story::Fragment||story==Story::End5;
}
void Game::resultBoard(float clock){
 // CS_Battle_Win only tilts the portrait for an overkill. The metal
 // frame, labels and numbers rotate together around the same hinge.
 bool bonus=outcome==Victory&&d.over;
 float move=bonus?(opts.animation?ease(clock/.106f):1.f):0.f;
 drawBoard(769.5f+3.1f*move,233.f+1.6f*move,1.10f*(1.f+.014f*move),-1.f,nullptr,.249f*move);
 if(outcome==Defeat||outcome==IceDeath||cleanView)return;
 if(bonus){
  float show=opts.animation?ease(clock/.14f):1.f;
  p.center("pink",125-21*(1-show),155,itemLayout::bonusW,itemLayout::bonusH,alpha(white,show));
  p.title.draw(get("SYS_05BTN_ING_070"),125-21*(1-show),148.3f,itemLayout::bonusSize,alpha(white,show),1,180);
 }
 // The PC counter displays the amount which actually made it into
 // the wallet, including when a win hits the 999-coin cap.
 float enter=opts.animation?ease((clock-choice::coinDelay)/choice::coinDuration):1.f;
 if(enter<=0)return;
 float offset=(1-enter)*choice::coinX;
 int pay=d.reward>0?clamp(profile.coins-d.rewardStart,0,d.reward):0;
 int start=profile.coins-pay;
 float fade=opts.animation?ease((clock-choice::coinDelay)/choice::coinFade):1.f;
 drawWallet(start,profile.coins,clock-awardTick,offset,fade,false);
}
const char* Game::reactionFor(int result,float age)const{
 if(result==Victory){
  if(firstVictory())return "pair:event0";
  if(d.over)return finalMotion()?"T_FAM_PUKE_A_05":"T_FAM_PUKE_A_04";
  return famMotion(FamMotion::Puke).clip;
 }
 if(result==Defeat)return age<flips::FAM_WIN_A_TYPEA_BACK.duration()?"pair:win":"T_FAM_WIN_A_TYPEB";
 return "T_FAM_RESULT_A_TYPEB_02";
}
void Game::prepareReaction(int result,float age){
 if(!p.art.worker||result==Continue||result==IceDeath)return;
 using namespace flips;
 const char* action=reactionFor(result,age);
 const int grade=layeredWin(action)?victoryLighting(p.art.grade):p.art.grade;
 // The ending animation can be selected as soon as the score is known.
 // Keep a sliding window of distinct foreground and background pairs.
 auto stage=[&](const Sheet& body,const Sheet& face){
  int from=clamp(int(age*body.rate),0,body.size-1),remaining=7;
  u32 last=0,front=0;
  for(int n=from;n<body.size&&remaining>0;++n){
   u32 bk=tag(body.cells[n]),fg=tag(face.cells[min(n,face.size-1)]);
   if(bk==last&&fg==front)continue;
   if(bk!=last)p.art.anticipate(bk,grade);
   if(fg!=front)p.art.anticipate(fg,grade);
   last=bk;front=fg;--remaining;
  }
 };
 if(!strcmp(action,"pair:fall"))stage(FAM_PUKE_A_01_BACK,FAM_PUKE_A_01_FRONT);
 else if(!strcmp(action,"pair:recover"))stage(FAM_PUKE_A_02_BACK,FAM_PUKE_A_02_FRONT);
 else if(!strcmp(action,"pair:event0"))stage(FAM_PUKE_A_02_BACK_Event_010_00,FAM_PUKE_A_02_FRONT_Event_010_00);
 else if(!strcmp(action,"pair:win"))stage(FAM_WIN_A_TYPEA_BACK,FAM_WIN_A_TYPEA_FRONT);
 else if(!strcmp(action,"T_FAM_STANDBY_A_TYPEC_04"))prepareResult(p.art,"pair:idle",p.art.grade);
}
void Game::drawResult(){
 float at=t;
 bool spray=outcome==Victory&&d.over&&finalMotion()&&!firstVictory();
 string clip=keepFragmentPose?"pair:event2":reactionFor(outcome,t);
 if(keepFragmentPose)at=9.f;
 bool inkIdle=clip=="T_FAM_STANDBY_A_TYPEC_04";
 if(inkIdle)clip="pair:idle";
 if(!keepFragmentPose)prepareReaction(outcome,at);
 if(p.art.worker&&opts.animation&&t<.45f&&outcome==Defeat&&p.actor.clip!=tag("T_FAM_WIN_A_TYPEB"))
  p.actor.prime(p.movies,tag("T_FAM_WIN_A_TYPEB"));
 backdropScene(0,1,clip,at,false,1.3f);
 if(spray&&opts.effects)p.film("T_FAM_PUKE_A_06",t);
 if(inkIdle)p.film("T_FAM_STANDBY_A_TYPEC_04",t);
 const float payout=t-payoutDelay();
 if(outcome==Victory&&!firstVictory()&&!keepFragmentPose&&!spray&&payout>0){
  // The low-table effect starts left of the window, over the fallen
  // character. The other reaction puts the emitter in the centre.
  bool left=!d.over&&run.tier==1&&!run.challenge;
  drawFireflies(payout,1.f,left?itemLayout::fallDustX:itemLayout::overDustX,
               left?itemLayout::fallDustY:itemLayout::overDustY);
 }
 resultBoard(payout);
 // The first Win and Loss dialogue uses the fourth speaking pose.
 // Keep movie playback on its original channel for full-screen takes.
 if(p.art.worker&&((clip=="pair:fall"||clip=="pair:recover")||
    (clip=="pair:win"&&!opts.animation))&&p.actor.clip!=tag("T_FAM_STANDBY_A_TYPEA_04"))
  p.actor.prime(p.movies,tag("T_FAM_STANDBY_A_TYPEA_04"));
 if(speakTime>0&&!saying.empty()&&(outcome!=Victory||!d.over||payout>=0))battleCaption(32,756);
 if(t>=resultLead())p.pic("wait",885,484+3*sinf(time*4),15);
}
void Game::drawExperience(bool retry){
 const float end=experienceEnd(),age=opts.animation?cueTime:end+1;
 const bool ready=age>=end+.16f;
 const Experience s=experience(age);
 const float edge=ease(age/choice::frameDuration),opacity=sat((age-.67f)/choice::growthFade);
 const float exit=retry&&endAction>=0?ease((endAction-.15f)/choice::growthOut):0.f;
 const float scale=1.f+(choice::frameScale-1.f)*(1.f-edge+exit);
 p.center("cutin",480,272,W*scale,540*scale,alpha(white,edge));
 float glow=s.level>=10?23.5f:14.5f;
 float blink=.58f+.42f*sat(fabsf(age-s.crossed-.17f)/.15f);
 label(get("SYS_05BTN_MNU_015"),458-glow,159,20,white,1,64,true);
 p.score.draw(fmt("%d",s.level),483,129,55,alpha(mint,blink),1,52);
 p.score.draw("/20",489+glow,157,22,white,0,63);
 p.img("barneg",350,185,320,15);
 float fill=s.need?sat(float(s.xp)/s.need):1.f;
 if(fill>0)p.img("barpos",350,185,320*fill,15,rgb(255,187,255));
 const int total=s.need?s.need:profile.gaugeLimit(run.hard);
 p.text(fmt("%d / %d",s.need?s.xp:total,total),489,185,12,black,1,268);
 p.pic("glass",340,185,45);
 if(opacity>0){
  const Level&base=levels[(retry&&!pendingGrowth?profile.level:clamp(d.startLv,1,20))-1];
  const Level&stats=levels[s.level-1];
  const int idx[]={20,22,23,21};
  const int was[]={base.cap,base.start,base.hand,base.lives};
  const int now[]={stats.cap,stats.start,stats.hand,stats.lives};
  for(int i=0;i<4;i++){
   const float y=225+26.25f*i;
   p.text(get(fmt("SYS_05BTN_MNU_%03d",idx[i])),325,y+3,16,alpha(white,opacity),0,229);
   p.text(fmt("%02d",was[i]),605,y+1,16,alpha(rgb(172,170,174),opacity),1,48);
   if(now[i]!=was[i]){
    p.center("arrow",632,y+9.5f,4.5f,5,alpha(white,opacity));
    p.text(fmt("%02d",now[i]),660,y+1,16,alpha(mint,opacity),1,43);
   }
   p.center("ruleDivider",497,y+22.5f,345,1.5f,alpha(white,opacity));
  }
 }
 if(!ready){
  if(age>.63f&&age<end)actionButton(get("SYS_05BTN_EVT_000"),810);
  return;
 }
 p.pic("helpIcon",644,153,22);
 if(!retry){
  const float a=sat((age-end-.16f)/.2f);
  p.center(held&Ok?"pickDown":touchChoice?"pickNormal":"pickFocus",480,372,191,28,alpha(white,a));
  p.price.draw(get("SYS_05BTN_MNU_060"),480,363.5f,16,alpha(touchChoice?rgb(70,75,83):white,a),1,87);
  if(layer==Layer::None)padMark(Ok,438,372,24,a);
 }
}
}
