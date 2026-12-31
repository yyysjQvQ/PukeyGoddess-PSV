#include "game.hpp"
#include "item_layout.inc"
#include "panel_layout.inc"
#include "flipbooks.inc"
#include "score_pose.hpp"
namespace pg {
#include "mouth.inc"
bool Game::menuInput(const Input&in,int& index,int n,float x,float y,float w,float gap,bool horizontal){
 if(n<=0)return false;
 int delta=horizontal?in.horizontal():in.vertical();
 if(!delta)delta=horizontal?in.vertical():0;
 int old=index;
 index=cycle(index,delta,n);
 for(int i=0;i<n;++i){
  float cx=x+(horizontal?gap*i:0),cy=y+(horizontal?0:gap*i);
  if(in.tap(int(cx-w/2),int(cy-(horizontal?28:gap*.48f)),int(w),int(horizontal?56:gap*.96f))){index=i;return true;}
 }
 if(index!=old){sound.se("FocusButton",70);focusTime=0;}
 return in.hit(Ok);
}
bool Game::handInput(const Input&in,float x,float y,float width,float gap){
 // Accept taps on either palm as well as the existing central touch zones.
 if(in.tap(0,359,224,145)){sel=0;return true;}
 if(in.tap(736,359,224,145)){sel=1;return true;}
 return menuInput(in,sel,2,x,y,width,gap,true);
}
void Game::label(const string&s,float x,float y,float z,u32 c,int align,float width,bool serif){
 p.text(s,x+1,y+1.6f,z,alpha(black,.86f*(c>>24)/255.f),align,width,serif);
 p.text(s,x,y,z,c,align,width,serif);
}
void Game::button(const string&s,float x,float y,float w,float h,bool selected,bool on,float sz){
 float pulse=selected?1.f+.014f*cosf(time*4):1;
 if(selected)p.center("soft",x,y,w*1.35f,h*2.35f,alpha(pink,.44f));
 bool title=screen==Screen::Title&&(layer==Layer::None||layer==Layer::Confirm);
 bool tab=layer==Layer::Book||layer==Layer::Guide||layer==Layer::Pause;
 bool down=selected&&on&&(held&Ok);
 const char*key=title?(down?"titleDown":selected?"focus":"button"):
  tab?(down?"baseDown":selected?"focusOld":"baseNormal"):
  (down?"pickDown":selected?"pickFocus":"pickNormal");
 p.center(key,x,y,w*pulse,h*pulse,on?white:rgb(161,143,156,214));
 u32 col=on?(title?(selected&&!down?black:paper):selected?white:rgb(21,8,21)):muted;
 p.text(s,x,y-sz*.54f,sz,col,1,w*.82f,true);
 if(!on||!selected||!keyHints)return;
 const bool pick=layer==Layer::Challenge||layer==Layer::Pause||
    (layer==Layer::None&&(screen==Screen::Bar||screen==Screen::Script));
 if(pick)padMark(Ok,x-w*.5f-13,y,min(26.f,h-3.f));
}
void Game::buttons(const vector<string>& a,int index,float cx,float y,float w,float gap,int disabled){
 for(int i=0;i<int(a.size());++i)button(a[i],cx,y+i*gap,w,gap*.92f,index==i,disabled!=i,gap>=42?20:17);
}
void Game::menuHeading(const string& text){
 // The lower half of FRAME_HEADING_NORMAL is transparent. Preserve the
 // whole 883 x 226 brush so its lettering stays in the central recess.
 namespace l=panelLayout;
 p.img("frameMenu",480-l::ribbonW*.5f,2,l::ribbonW,l::ribbonH);
 p.title.draw(text,480,l::headingTop+1.25f,l::headerSize,l::headerInk,1,306,1,0,0,l::headerSpace);
}
void Game::menuPanel(float y,float height){
 // Stretch the panel to viewport width and clip to the inner aperture.
 auto*t=p.art.get(tag("panel"));if(!t)return;
 gpu::quad(*t,69,y,822,height,white,0,69.f*t->w/960.f,0,822.f*t->w/960.f,float(t->h));
}
void Game::box(float x,float y,float w,float h,bool large){
 p.img(large?"panel":"box",x,y,w,h);
}
void Game::titleStrip(const string&s,float cx,float y,float w,u32 color,int sz){
 string k=color==mint?"green":color==white?"white":"pink";
 p.center(k,cx,y,w,sz*1.32f);
 p.text(s,cx,y-sz*.56f,float(sz),black,1,w*.84f,true);
}
void Game::guide(const string&s,bool top){
 float y=top?4:509;
 p.img("shade",0,top?75:465,W,top?-75:79,rgb(4,0,9,220));
 if(screen==Screen::Battle&&layer==Layer::None)p.rect(0,506,960,38,rgb(10,4,13,210));
 label(s,480,y+3,17,paper,1,920);
}
void Game::numbers(int n,float cx,float cy,float h,u32 tint,bool focus,NumberArt art,float angle){
 string s=fmt("%d",n);
 float w=h*(focus?.48f:.57f),off=w*(s.size()-1)*.5f;
 for(char c:s){
  if(art==NumberArt::Array){
   // Shelf labels and glasses being shuffled use T2DA_Number.
   // Their two signs occupy separate layers after the two runs of digits.
   int cell=c=='-'?22+int(focus):c-'0'+(focus?11:0);
   float x=cx-off*cosf(angle),y=cy-off*sinf(angle);
   if(c=='-')p.center(fmt("ink%d",cell),x,y,h*.49f,h*.18f,tint,angle);
   else p.pic(fmt("ink%d",cell),x,y,h,tint,angle);
  }else if(c=='-')p.center("digit-",cx-off,cy,h*.49f,h*.18f,tint);
  else{
   // WB_GlassLabel and WB_MainGame_DrinkResult_Number place the N2
   // and N3 brushes in fixed slots. The story insert keeps its own width.
   string key=string(focus?"focusDigit":"digit")+c;
   if(art==NumberArt::Glass&&!focus){
    if(auto* print=p.art.get(tag(key),Art::Variant::GlassValue)){
     const float width=h*(80.f/110);
     gpu::quad(*print,cx-off-width*.5f,cy-h*.5f,width,h,tint,0,0,0,float(print->w),float(print->h));
    }
   }else if(art==NumberArt::Widget||art==NumberArt::Glass)p.center(key,cx-off,cy,h*(80.f/110),h,tint);
   else p.pic(key,cx-off,cy,h,tint);
  }
  off-=w;
 }
}
void Game::menuIcon(bool inset,float opacity){
 float x=inset?110.f:53.f,y=inset?92.f:29.f;
 p.center("menuGlyph",x,y,48,22,alpha(white,opacity));
 // Replace the PC's small ESC keycap with the corresponding Vita button.
 const gpu::Fill key[]={{x+12,y-1,33,16,alpha(black,opacity)},
                       {x+13,y,31,14,alpha(white,opacity)}};
 if(key[0].color>>24)gpu::rectangles(key,2);
 p.text(keyName(Start),x+28.5f,y,11,alpha(black,opacity),1,29);
}
void Game::cash(int number,float x,float y){
 p.img("money",x-40,y,203,48);
 p.pic("coin",x+139,y+24,46);
 label(fmt("%d",number),x+78,y+7,27,paper,1,96,true);
}
void Game::femme(const string&clip,float sec,float x,float y,float w,float h,bool loop,u32 tint){
 // Full-screen movies and character movies share the same packed format.
 // When the second stream holds the next take, use it directly and restore
 // its normal screen bounds before the next effect or cut-in.
 bool guest=screen==Screen::Script&&((clip=="T_FAM_BOW_A"&&story==Story::Meet)||clip=="T_FAM_CHEERS_A_TYPEA_Still");
 if(screen==Screen::Script&&clip.find("T_FAM_DRINK")==0&&p.overlay.clip==tag(clip))guest=true;
 if(screen==Screen::Battle&&(phase==Phase::Rules||phase==Phase::RulesPick||phase==Phase::Cutin||phase==Phase::Cheers||phase==Phase::Judge||keepResult())&&p.overlay.clip==tag(clip))guest=true;
#ifdef __vita__
 if(guest&&loop&&screen==Screen::Battle&&(phase==Phase::Judge||keepResult())&&
    p.actor.takePrimedLoop(p.movies,p.overlay,tag(clip)))guest=false;
#endif
 if(guest){
  p.overlay.bottom=p.actor.bottom;p.overlay.grade=p.actor.grade;
  p.overlay.play(p.movies,tag(clip),sec,loop,x,y,w,h,tint,0,p.world.quality==Quality::Fast);
  p.overlay.bottom=H;p.overlay.grade=0;
 }else p.fam(clip,sec,x,y,w,h,loop,tint);
#ifdef __vita__
 // During the tilt the hanging light gives way to the table light
 // and then to the hand light. A prediction only warms the worker.
 // The actual camera and the sampled cel always select the image.
 if(!guest&&screen==Screen::Battle&&phase==Phase::Hand&&layer==Layer::None&&
    opts.effects&&opts.animation&&loop&&handEnter<.55f&&p.actor.repeated&&
    (p.actor.loadedGrade==6||p.actor.loadedGrade==4)&&p.actor.clip==tag(clip)&&
    clip.compare(0,14,"T_FAM_STANDBY_")==0){
  for(int n=1;n<=6;++n){
   const float ahead=n*(1.f/60.f),k=seatTilt(ahead);
   const int light=k>.2f?(15.f*k>11.f?5:4):6;
   if(light==p.actor.loadedGrade)continue;
   p.actor.prepareHeldLight(sec+ahead,light);
   break;
  }
 }
#endif
 const bool battleLine=screen==Screen::Battle&&lipElapsed<speakLength+.15f;
 if((speakTime>0||battleLine)&&!saying.empty()&&clip.find("T_FAM_STANDBY_A_TYPEA_")==0&&clip.size()==24){
  int face=atoi(clip.c_str()+22);
  int shape=battleLine?sound.battleMouth(lipElapsed):sound.mouth(speakLength-speakTime);
  if(!shape)return;
  // A non-looping film can hold its final picture for the rest of a
  // line. Follow the actual sampled frame, including seeks and stills.
  const Movie& shown=guest?p.overlay:p.actor;
  int i=clamp(shown.index,0,47);
  for(const auto&m:shapes)if(m.face==face&&m.level==shape){
   string key=fmt("T_FamMouth_STANDBY_A_TYPEA_%02d_A%d",face,shape);
   if(m.alt[i])key+=fmt("_V%d",m.alt[i]);
   p.img(key,x+m.left*w/3840.f,y+m.y[i]*h/2160.f,m.width*w/3840.f,m.height*h/2160.f,tint);
   break;
  }
 }
}
void Game::aura(bool drunk,int sleeve){
 const bool combined=battleLoad.compact&&syncAtmosphere()&&run.look==2&&opts.effects==2&&
    p.world.quality==Quality::Fast&&!sleeve&&p.art.redEdge.handle;
 const int dust=syncAtmosphere()?int(floorf(time*lampRate())):frame;
 const float ambientTime=atmosphereClock();
 if(opts.effects){
  if(!combined&&opts.effects==2&&run.look>0&&run.look<4)
   p.img("lookGrain",-(dust%4)*8.f,-(dust%3)*12.f,W+32,H+28,rgb(255,255,255,7));
  bool bathroom=visit.room==1&&(screen==Screen::Explore||screen==Screen::Soul||screen==Screen::Memo||(screen==Screen::Script&&story==Story::Loss));
  if(bathroom){
   float ice=sat((-camera.pos.z+220)/460);
   p.img("iceEdge",0,0,W,H,alpha(white,ice*.49f));
   p.rect(0,0,W,H,alpha(rgb(21,62,136),ice*.16f));
  }else if(run.look==1){
   p.img("lookSmoke",-25+12*sinf(ambientTime*.34f),-12,1010,570,sleeve==2?alpha(rgb(249,10,89),.10f):alpha(pink,.20f));
  }else if(run.look==2){
   // The L3 match material uses both the moving smoke and the veins
   // of the second mask. Exploration uses its own, much darker edge.
   bool table=screen==Screen::Battle||afterMatchScene();
   if(table){
    if(!combined)p.img("lookScreen",0,0,W,H,alpha(rgb(251,104,121),.19f));
    p.img("lookSmoke",-25+12*sinf(ambientTime*.34f),-12,1010,570,alpha(pink,.28f));
   }else{
    const bool roaming=screen==Screen::Explore||screen==Screen::Soul||screen==Screen::Memo;
    p.img("lookEdge",0,0,W,H,alpha(rgb(160,88,124),.10f+.012f*sinf(ambientTime*1.6f)));
    if(roaming)p.img("lookSmoke",-25+12*sinf(ambientTime*.34f),-12,1010,570,alpha(rgb(252,66,136),.27f));
   }
  }else if(run.look==3){
   p.img("lookBlobs",-32+24*cosf(ambientTime*.37f),-33+20*sinf(ambientTime*.47f),1024,610,alpha(white,.45f));
  }
 }
 bool fixedEdge=false;
 if(screen==Screen::Battle||afterMatchScene()){
  bool score=screen==Screen::Battle&&phase==Phase::Judge&&opts.effects;
  bool red=run.look==2&&opts.effects;
  if(sleeve){
   p.img(sleeve==1?"sleeveEdge1":"sleeveEdge2",0,0,W,H);
   fixedEdge=true;
  }else if(p.world.quality!=Quality::Native){
   // Derived from the five masks and tint constants below. Keep all
   // time-varying smoke, reflected light and drink effects independent.
   static const char* edges[]={"stageEdge0","stageEdge1","stageEdge2","stageEdge3"};
   auto& edge=p.art.tableEdge;
   if(edge.handle&&screen==Screen::Battle&&opts.effects&&!red&&phase!=Phase::Judge&&
      phase!=Phase::Hand&&phase!=Phase::Discard&&phase!=Phase::Glass&&pickupCamera()==1.f){
    p.drawTableEdge();fixedEdge=true;
   }else if(combined)gpu::quad(p.art.redEdge,0,0,W,H,white,0,0,0,480,272);
   else p.img(edges[int(score)*2+int(red)],0,0,W,H);
  }else{
   p.img("vignette",0,0,W,H,rgb(3,0,4,255));
   p.center("shade",119,272,548,240,rgb(1,0,6,214),.5f*Pi);
   p.center("shade",score?826:841,272,548,score?270:240,rgb(1,0,6,score?232:218),-.5f*Pi);
   p.img("shade",0,114,W,-114,rgb(0,0,0,red?98:218));
   float border=score?66:122;
   p.img("shade",0,H-border,W,border,rgb(0,0,0,red?135:score?155:203));
  }
  if(red&&!combined)p.img("lookEdge",0,0,W,H,alpha(rgb(226,168,188),.226f+.022f*sinf(ambientTime*1.6f)));
  if(!fixedEdge&&screen==Screen::Battle&&opts.effects&&phase!=Phase::Judge){
   bool low=(phase==Phase::Hand||phase==Phase::Discard)&&!seeTable();
   if(!low){
    float depth=phase==Phase::Glass&&!seeTable()?intoGlass():1-pickupCamera();
    // In the close view the upper edge shadows the face while the
    // counter light still reaches the jacket.
    float fall=mix(204.f,236.f,depth);
    p.img("shade",0,fall,W,-fall,rgb(1,0,5,int(67+15*depth)));
   }
  }
 }else p.img("vignette",0,0,W,H,rgb(7,0,11,screen==Screen::Explore?165:194));
 if(!fixedEdge&&!combined)p.img("shade",0,H-142,W,142,rgb(16,0,12,41));
 if(opts.effects&&drunk){
  float r=sat(battleDose());
  if(r>.5f)p.img("pcDrunkShade",0,0,W,H,alpha(white,(r-.5f)*(.64f+.12f*sinf(ambientTime*1.8f))));
  if(opts.effects==2&&r>.68f)p.img("staticNoise",-18.f*(dust%4),0,W+60,H,alpha(white,.026f*(r-.68f)));
  if(r>.5f)p.img("drunkEdge",0,0,W,H,alpha(rgb(184,9,47),(r-.5f)*(.9f+.22f*sinf(ambientTime*3))));
 }
}
bool Game::seeTable()const{
 return screen==Screen::Battle&&layer==Layer::Status&&previous==Layer::None&&
   (phase==Phase::Hand||phase==Phase::Target||phase==Phase::Glass||phase==Phase::Discard);
}
bool Game::sipActive()const{
 // GA_MainGameState_Cheer.IsPlayerDrinkStrong? compares the sum to four.
 return opts.effects&&phase==Phase::Drink&&d.sidePower(1)>=4&&pt>.70001f&&pt<61.f/30;
}
void Game::drawWicks(){
 // The original candle sheet is sampled at 24 Hz, with two frames per
 // cel. Keep the lamp's pulse on the same tick in performance mode.
 float t=screen==Screen::Battle&&device.quality==Quality::Fast?lampClock():time;
 p.wicks(camera,t,opts.effects!=0,run.look);
}
void Game::drawTableGlow(){
 float x,y,k;
 // Backlight from the central window. Its halo follows the table
 // camera and is occluded by the character and the foreground objects.
 if(opts.effects&&camera.project({0,-429.175f,305},x,y,k)&&y>-145*k)
  p.center("soft",x,y,247*k,190*k,rgb(255,203,231,96));
 if(camera.project({0,-146,120.5f},x,y,k)&&y<654)
  p.center("soft",x,y-k*2,115*k,22*k,rgb(244,161,156,38));
}
void Game::backdropScene(float tilt,int face,const string&clip,float playAt,bool loop,float distance){
 float drunk=0;
 bool match=screen==Screen::Battle||afterMatchScene();
 if(screen==Screen::Battle&&opts.effects)drunk=sat((battleDose()-.55f)*2.1f);
 // The subtle drunk drift shares the animated room clock.
 // The camera path, actor, mouth, game input and transition clocks
 // always run at the original rate.
 const float drift=atmosphereClock();
 float sway=drunk*sinf(drift*1.68f)*1.5f;
 float zoom=sat((distance-1.f)/.32f);
 float w=699*distance+89*tilt,cx=480-sway*3.2f;
 float top=mix(448+46*zoom,248,tilt)-w*.5625f;
 bool resultView=screen==Screen::Battle&&phase==Phase::Judge;
 const bool scoreLight=resultView&&scoreLighting(p.actor.grade,clip.c_str())!=p.actor.grade;
 bool firstWin=screen==Screen::Script&&story==Story::FirstWin;
 bool winPose=(firstWin&&clip.compare(0,10,"pair:event")==0)||
               (screen==Screen::Result&&layeredWin(clip.c_str()));
 if(match){
  using P=Phase;
  // CR_FirstPerson_MainGame shots registered to the 16:9 play area.
  // The Vita panel has two more lines above and below that rectangle.
  Vec eye{0,40,170};float pitch=0,fov=70;
  w=800;top=46;
  if(afterMatchScene()){
   eye={0,0,165};w=964;top=-16;
   if(winPose){w=itemLayout::firstW;top=itemLayout::firstTop;}
   else if(firstWin){w=956;top=-14.f;}
  }else if(resultView){
   eye={60,-60,170};cx=180;
   bool sleeve=clip=="pair:judgeB";
   w=sleeve?1444.f:1404.f;top=sleeve?-110.f:-99.f;
  }else if(!seeTable()){
   if(phase==P::DrawCards){
    float back=dealExit();
    eye={0,mix(40*back,20,tilt),mix(165+5*back,165,tilt)};pitch=-15*tilt;
    w=mix(mix(960,800,back),894,tilt);top=mix(mix(-16,46,back),-176,tilt);
   }else if(phase==P::Hand||phase==P::Discard||leavingHand()){
    float k=seatTilt();
    eye={0,mix(40,20,k),mix(170,165,k)};pitch=-15*k;w=mix(800,894,k);top=mix(46,-176,k);
   }else if(phase==P::Skill&&!closingTarget()){
    float k=skillFocus();
    eye={0,mix(40,65,k),170};w=mix(800,687,k);top=mix(46,78,k);fov=mix(70,71,k);
   }else if(phase==P::Glass){
    float k=intoGlass();
    if(duelLead>0){
     eye={0,mix(20,-20,k),mix(165,145,k)};fov=mix(70,71,k);pitch=-15*(1-k);
     w=mix(894,1052,k);top=mix(-176,-118,k);
    }else{
     eye={0,mix(40,-20,k),mix(170,145,k)};fov=mix(70,71,k);
     w=mix(800,1052,k);top=mix(46,-118,k);
    }
   }else if(phase==P::Reveal&&!d.breakCup){
    float k=pickupCamera();
    eye={0,mix(-20,0,k),mix(145,165,k)};fov=mix(71,70,k);
    w=mix(1052,957,k);top=mix(-118,-14,k);
   }else if((phase==P::Reveal&&!awaitingSmashChoice())||phase==P::Cheers||phase==P::Drink||phase==P::KissAction){
    eye={0,0,165};w=957;top=-14;
   }
  }
  camera.set(eye,-90+sway*.34f,pitch+drunk*.5f*cosf(drift*1.41f),fov);
  World::Shot shot=World::Shot::Base;
  if(opts.effects&&!seeTable()){
   if(resultView)shot=World::Shot::Result;
   else if((phase==P::Glass&&intoGlass()>.35f)||pickupCamera()<.42f)shot=World::Shot::Glass;
   else if((phase==P::Hand&&seatTilt()>.42f)||phase==P::Discard||(phase==P::DrawCards&&tilt>.4f)||leavingHand()||snapping())shot=World::Shot::Hand;
   else if((phase==P::Reveal&&!awaitingSmashChoice())||phase==P::Cheers||phase==P::Drink)shot=World::Shot::Toast;
  }
  // Match the projected idle pose without moving the mat, rack or board.
  if(!resultView&&phase!=P::Bottle&&phase!=P::BottlePick)top+=1.3f*sat(1-fabsf(w-800.f)/94.f);
  p.table(camera,min(3,run.paintings+1),opts.effects?run.look:0,shot);
  if(resultView&&opts.effects){
   // Upper pane behind the portrait. The two normal-room takes need
   // a narrower light and a separate reflection inside the bottom pane.
   if(scoreLight)p.center("soft",382,88,320,184,rgb(255,185,225,223));
   else{
    p.center("soft",424,99,409,231,rgb(255,185,225,133));
    p.center("soft",430,506,424,191,rgb(255,211,240,215));
   }
  }
  drawWicks();
  if(!resultView)drawTableGlow();
 }else{
  float pitch=mix(-3.f-1.6f*zoom,-20.6f,tilt);
  camera.set({0,-20,170},-90,pitch,81.f-12.5f*zoom-1.2f*tilt);
  p.world.drawCounter(camera,min(3,run.paintings+1),opts.effects?run.look:0);
 }
 float h=w*.5625f,cy=top+h*.5f;
 p.center("soft",480,198-191*tilt,682,537,rgb(255,66,164,match?20:45));
 // Portrait layers retain their original registration on the panel.
 if(face>=0){
  // Face and mouth share the same light. The source layers stay intact.
  u32 light=match&&opts.effects&&p.actor.grade!=4?rgb(254,216,222):white;
  const int baseGrade=p.actor.grade;
  if(winPose){
   p.art.grade=victoryLighting(baseGrade);
   // The layered reaction already includes the tint of this light.
   if(p.art.grade==Art::secondTableLight)light=white;
  }
  if(match&&opts.effects&&baseGrade==4&&camera.pitch< -11.f)
   p.actor.grade=p.art.grade=5;
  string fallback;
  if(clip.empty()){
   if(face>=30)fallback=fmt("T_FAM_STANDBY_A_TYPEC_%02d",clamp(face-30,1,7));
   else if(face==21)fallback="T_FAM_STANDBY_A_TYPEB_02";
   else if(face>=20)fallback="T_FAM_STANDBY_A_TYPEB";
   else fallback=fmt("T_FAM_STANDBY_A_TYPEA_%02d",clamp(face,1,15));
  }
  const auto& actor=clip.empty()?fallback:clip;
  float a=0,b=0,s=0;
  if(resultView)p.actor.bottom=H;
  else if(camera.project({0,-173,120},a,b,s))p.actor.bottom=b+1;
  if(match&&opts.effects&&baseGrade==4&&camera.pos.y>=36.f&&camera.pitch>=-5.f&&
     actor.find("T_FAM_STANDBY_")==0)p.actor.grade=p.art.grade=6;
  if(screen==Screen::Battle&&((phase==Phase::Reveal&&!d.breakCup)||
     phase==Phase::Cheers||phase==Phase::Drink))
   p.actor.grade=p.art.grade=toastLighting(baseGrade);
  if(scoreLight){
   p.actor.grade=p.art.grade=scoreLighting(baseGrade,clip.c_str());
   if(p.art.grade==Art::secondSleeveLight)light=white;
   else if(clip!="pair:judgeB")light=rgb(255,249,245);
  }
  if(actor=="T_FAM_STANDBY_A_TYPEC_05"||actor=="T_FAM_STANDBY_A_TYPEC_06"){
   // These two authored takes contain just a sleeve, hand and flyaway cork.
   // Keep the matching slumped pose behind the gesture, clear of the rack.
   using namespace flips;
   p.paired(FAM_STANDBY_A_TYPEC_02_BACK.at(time,true),
            FAM_STANDBY_A_TYPEC_02_FRONT.at(time,true),
            cx-w*.5f,cy-h*.5f,w,h,p.actor.bottom,light);
   const bool suggest=actor.back()=='5';
   const bool right=suggest&&playAt>=.5f;
   float x=suggest?(right?2.f:-85.f):0.f;
   femme(actor,playAt,cx-w*.5f+x,cy-h*.5f-(right?96.f:45.f),w,h,loop,light);
  }else if(actor.compare(0,4,"cel:")==0){
   // Two layers in the PC project wrap around the front edge of the counter.
   // Preserve the canvas registration and clip only the back layer.
   string cel=actor.substr(4);
   float top=cy-h*.5f;
   p.celBack(cel,cx-w*.5f,top,w,h,p.actor.bottom,light);
  }else if(actor.compare(0,5,"pair:")==0||actor=="T_FAM_STANDBY_A_TYPEC_02"){
   using namespace flips;
   auto paintPair=[&](const Sheet& back,const Sheet& front,float at,bool repeat=false){
    if(resultView){
     auto* native=scorePose::lookup(actor,p.art);
     if(native&&native->draw(p.art,at,light))return;
    }
    p.paired(back.at(at,repeat),front.at(at,repeat),cx-w*.5f,cy-h*.5f,w,h,p.actor.bottom,light);
   };
   if(actor=="pair:fall")paintPair(FAM_PUKE_A_01_BACK,FAM_PUKE_A_01_FRONT,playAt);
   else if(actor=="pair:recover")paintPair(FAM_PUKE_A_02_BACK,FAM_PUKE_A_02_FRONT,playAt);
   else if(actor=="pair:win")paintPair(FAM_WIN_A_TYPEA_BACK,FAM_WIN_A_TYPEA_FRONT,playAt);
   else if(actor=="pair:judgeA")paintPair(FAM_RESULT_A_TYPEA_01_BACK,FAM_RESULT_A_TYPEA_01_FRONT,playAt);
   else if(actor=="pair:judgeB")paintPair(FAM_RESULT_A_TYPEB_01_BACK,FAM_RESULT_A_TYPEB_01_FRONT,playAt,true);
   else if(actor=="pair:judgeC")paintPair(FAM_RESULT_A_TYPEC_01_BACK,FAM_RESULT_A_TYPEC_01_FRONT,playAt);
   else if(actor=="pair:event0")paintPair(FAM_PUKE_A_02_BACK_Event_010_00,FAM_PUKE_A_02_FRONT_Event_010_00,playAt);
   else if(actor=="pair:event1")paintPair(FAM_PUKE_A_02_BACK_Event_010_01,FAM_PUKE_A_02_FRONT_Event_010_01,playAt);
   else if(actor=="pair:event2"&&winPose)
    paintPair(FAM_PUKE_A_02_BACK_Event_010_02,FAM_PUKE_A_02_FRONT_Event_010_02,playAt);
   else if(actor=="pair:event2"){
    // The front hands stay on the lip while the back layer dips over it.
    const auto& back=FAM_PUKE_A_02_BACK_Event_010_02;
    const auto& front=FAM_PUKE_A_02_FRONT_Event_010_02;
    float shift=afterMatchScene()?16.f*ease(playAt/.68f):0.f;
    p.behindTable(back.at(playAt,false),cx-w*.5f,cy-h*.5f-shift,w,h,p.actor.bottom,light);
    p.img(front.at(playAt,false),cx-w*.5f,cy-h*.5f,w,h,light);
   }
   else paintPair(FAM_STANDBY_A_TYPEC_02_BACK,FAM_STANDBY_A_TYPEC_02_FRONT,time,true);
  }else if(actor=="T_FAM_CHEERS_A_TYPEA"&&playAt<flips::FAM_CHEERS_A_TYPEA.duration()){
   // The first second uses a flipbook, then the keyed film takes
   // over. Both sit behind the same 3D counter edge.
   p.behindTable(flips::FAM_CHEERS_A_TYPEA.at(playAt),cx-w*.5f,cy-h*.5f,w,h,p.actor.bottom,light);
  }else{
   float frameAt=clip.empty()&&screen!=Screen::Script?time:playAt;
   bool repeat=loop||clip.empty();
   femme(actor,frameAt,cx-w*.5f,cy-h*.5f,w,h,repeat,light);
  }
  if(match&&opts.effects&&!winPose&&(!resultView||actor!="pair:judgeB")&&
     !(run.look==2&&afterMatchScene()&&actor=="pair:event2")){
   // The pink light reflected by the bottles falls on the lower body,
   // stopping at the countertop. Leave the playing mat in shadow.
   bool close=resultView;
   bool toast=(phase==Phase::Cheers||phase==Phase::Drink||(phase==Phase::Reveal&&!d.breakCup));
   bool low=(phase==Phase::Hand||phase==Phase::Discard||phase==Phase::Glass)&&!seeTable();
   float x=cx-w*.34f,y=close?183.f:top+h*.207f;
   float spread=close?557.f:h*.676f;
   float cut=sat((p.actor.bottom-y)/spread);
   auto* tex=p.art.get(tag("soft"));
   if(cut>0&&tex)gpu::quad(*tex,x,y,w*.68f,spread*cut,close?rgb(255,176,208,scoreLight?88:115):low?rgb(134,108,124,39):rgb(184,130,157,53),0,0,0,float(tex->w),tex->h*cut);
   if(!close&&tex&&(toast||!low||phase==Phase::Glass)){
    // Reflected light is strongest on the hem beside the bar. Crop
    // this pass as well so the black playing mat stays unobstructed.
    float h2=toast?229.f:181.f,band=toast?.53f:.625f,top2=p.actor.bottom-band*h2;
    const u32 glow=toast?rgb(245,164,203,125):low?rgb(237,182,214,78):rgb(253,171,205,61);
    gpu::quad(*tex,cx-264,top2,528,h2*band,glow,0,0,0,float(tex->w),tex->h*band);
   }
  }
  p.actor.grade=p.art.grade=baseGrade;
  p.actor.bottom=H;
 }
 // When the clocks match, gather moving masks before checking for
 // an identical table. A change to any layer still forces a redraw.
 // The red edge starts at half capacity, before camera sway at 55%.
 // Keep that live filter outside the static table even in the first room.
 if(screen==Screen::Battle&&opts.effects&&(run.look||battleDose()>.5f)&&!syncAtmosphere())p.finishTable();
 int sleeveMask=0;
 if(scoreLight&&clip=="pair:judgeB"&&p.art.bank.find(tag("sleeveEdge1")))
  sleeveMask=p.actor.grade==1?2:1;
 aura(screen==Screen::Battle,sleeveMask);
 if(resultView&&opts.effects){
  // The score camera sees the dark top of the portrait and the last
  // illuminated row behind the counter. Draw before the score digits.
  if(scoreLight){
   const bool sleeve=clip=="pair:judgeB";
   if(!sleeveMask){
    if(sleeve)p.center("soft",125,2,825,355,rgb(0,0,4,193));
    else p.center("soft",166,2,810,398,rgb(0,0,1,181));
   }
   // Move the existing lower light above the vignette. Sample only
   // the visible span between the silhouette and the dark window post.
   if(auto* tex=p.art.get(tag("soft"))){
    const float left=sleeve?489.f:314.f,width=512.f-left;
    const float mid=sleeve?500.f:440.f,span=sleeve?250.f:800.f;
    const float height=sleeve?57.f:76.f,center=sleeve?487.f:490.f;
    float u=.5f+(left-mid)/span;
    gpu::quad(*tex,left,center-height*.5f,width,height,rgb(253,209,240,sleeve?253:250),
              0,u*tex->w,0,width*tex->w/span,float(tex->h));
   }
  }else{
   p.center("soft",156,2,825,414,rgb(0,0,4,153));
   p.center("soft",418,499,367,130,rgb(253,209,240,147));
  }
 }
}
void Game::subtitle(const string& s,float y,bool ready,float size,float width,float centerX){
 if(s.empty())return;
 // Align lines to a common left edge within the centered subtitle block.
 // Reserve the entire line width while the characters are typing.
 const string& full=screen==Screen::Script&&!saying.empty()&&s.size()<=saying.size()&&
                    saying.compare(0,s.size(),s)==0?saying:s;
 auto block=p.body.layout(full,size,width,7);
 float used=min(width,block.width+1);size=block.size;
 bool comic=comicCue()||(screen==Screen::Script&&story==Story::End4);
 float x=centerX-used*.5f,advance=comic?min(22.f,size*1.375f):size*1.22f;
 if(y<0)y=max(35.f,117.f-(block.count-1)*advance);
 y=min(y,H-12-size-(block.count-1)*advance);
 float shear=comic?.18f:0;
 p.body.drawBlock(full,block,x+1,y+1.6f,used,rgb(0,0,0,222),0,advance,shear,s.size());
 int n=p.body.drawBlock(full,block,x,y,used,white,0,advance,shear,s.size());
 if(ready&&n>0)p.pic("wait",min(896.f,x+used+13.f),y+(n-1)*advance+size*.7f+1.8f*sinf(time*4),comic?9.f:14.f,white,Pi);
}
void Game::barPortrait(int face,const string& movie,float seconds){
 // CS_Search_BarDrinkTalk and the first greeting use different lenses.
 bool first=screen==Screen::Script&&story==Story::Meet;
 camera.set({0,0,165},first?-107.f:-110.f,0,59);
 p.world.drawTable(camera,min(3,run.paintings+1),opts.effects?run.look:0);
 drawWicks();
 float w=first?1376.f:1463.f,x=first?749.f:792.f,y=first?6.f:-5.f,h=w*.5625f;
 string name=movie.empty()?fmt("T_FAM_STANDBY_A_TYPEA_%02d",clamp(face,1,15)):movie;
 if(movie.empty()&&face>=20)name=face==21?"T_FAM_STANDBY_A_TYPEB_02":"T_FAM_STANDBY_A_TYPEB";
 femme(name,movie.empty()?(screen==Screen::Bar?t:time):seconds,x-w*.5f,y,w,h,movie.empty(),opts.effects?rgb(254,216,222):white);
 if(opts.effects)p.center("soft",x,503,744,414,rgb(247,90,137,78));
 aura();
 p.img("shade",0,113,W,-113,rgb(0,0,0,211));
 p.img("shade",0,H-143,W,143,rgb(0,0,0,163));
}
void Game::caption(const string&text,const string&speaker,bool waiting,float y){
 if(text.empty())return;
 float w=776,h=125;
 p.img("shade",0,y-96,W,544-y+96,rgb(8,3,11,162));
 box(480-w/2,y,w,h);
 if(!speaker.empty()){
  titleStrip(speaker,233,y+2,248,speaker==get("SYS_MEMO_040_TITLE")?pink:mint,20);
 }
 const string& full=screen==Screen::Script&&!saying.empty()&&saying.compare(0,text.size(),text)==0?saying:text;
 bool longLine=p.body.width(full,21)>1920;
 p.paragraph(text,140,y+25,longLine?18.f:21.f,684,longLine?4:3,paper,0,1.25f,0,&full);
 if(waiting){
  p.pic("wait",824,y+101+sinf(time*4)*3,15);
  if(layer==Layer::None&&!opts.autoText)padMark(Ok,796,y+101,23);
 }
}
void Game::choices(const vector<string>&list,int focus,float y){
 if(y==0)y=348.f-(list.size()-1)*44;
 buttons(list,focus,480,y,375,44);
}
void Game::hint(){
 if(tipTime<=0||tip.empty())return;
 if(screen==Screen::Explore&&tip==get("SYS_BAR_SEARCHSTART")){
  namespace ui=itemLayout;
  if(layer!=Layer::None||tipTime>=ui::messageSpan)return;
  float opacity=ease(min(ui::messageSpan-tipTime,tipTime)/ui::messageFade);
  p.center("msgStrip",480,ui::messageY,ui::messageW,ui::messageH,alpha(white,opacity));
  p.body.draw(tip,480,ui::messageY-10.5f,ui::messageSize,alpha(white,opacity),1,814);
  return;
 }
 float h=38,w=clamp(p.body.width(tip,18)+98,250.f,858.f);
 // Keep the title version and the delete button clear of save notices.
 const bool top=saveTip&&screen==Screen::Title;
 // Card faults can also prevent the log being saved. Keep the slot,
 // stage and exact return code legible in a single photo of the notice.
 const auto& fault=disk.failure;
 string detail;
 if(saveTip&&fault.stage&&fault.slot){
  if(!strcmp(fault.slot,"none"))detail=fmt("DATA  %s",fault.stage);
  else{
   const char* slot=!strcmp(fault.slot,"a")?"A":!strcmp(fault.slot,"b")?"B":"R";
   detail=fmt("%s   %s",slot,fault.stage);
   if(fault.code)detail+=fmt("   0x%08X",u32(fault.code));
  }
  w=max(w,p.body.width(detail,18)+98);h=64;
 }
 if(top)w=min(w,666.f);
 float y=(top?64.f:76.f)-max(0.f,.2f-tipTime)*60;
 p.center("button",480,y,w,h,alpha(white,min(1.f,tipTime*6)));
 label(tip,480,y-(detail.empty()?10:22),18,tipColor,1,w-42);
 if(!detail.empty())label(detail,480,y+2,18,paper,1,w-42);
}
}
