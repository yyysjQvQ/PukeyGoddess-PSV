#include "game.hpp"
#include "search_props.inc"
#include "item_layout.inc"
#include "flipbooks.inc"
namespace pg {
using K=Place;
static float angleDelta(float yaw){
 while(yaw>180)yaw-=360;
 while(yaw<-180)yaw+=360;
 return yaw;
}
static int ghostType(int id){
 return soulDetail(id).sprite;
}
#include "anchors.inc"
#include "barriers.inc"
static bool blocked(const Vec& origin,const Vec& goal){
 float dx=goal.x-origin.x,dy=goal.y-origin.y;
 float margin=6.f/max(8.f,hypotf(dx,dy));
 int begin=origin.z<0?bathroomStart:0;
 int end=origin.z<0?int(sizeof(sightLines)/sizeof(sightLines[0])):bathroomStart;
 for(int i=begin;i<end;++i){
  auto& s=sightLines[i];
  float ux=s.bx-s.ax,uy=s.by-s.ay;
  float det=dx*uy-dy*ux;if(fabsf(det)<.001f)continue;
  float vx=s.ax-origin.x,vy=s.ay-origin.y;
  float at=(vx*uy-vy*ux)/det;
  if(at<.01f||at>1-margin)continue;
  float hit=(vx*dy-vy*dx)/det;
  if(hit>=0&&hit<=1)return true;
 }
 return false;
}
// Six props with authored SoulRoot and StaticMeshActor references.
static constexpr int regularSpots[]={2,7,9,8,4,6};
// The stairs overlap the back room in plan. Use a separate sloped collision
// volume in the bathroom zone so a v4 save can also resume on a landing.
static float stairAlong(float x,float y){return (x+1356)*.8660254f+(y+504)*.5f;}
static float stairSide(float x,float y){return -(x+1356)*.5f+(y+504)*.8660254f;}
static bool inStair(float x,float y){
 float s=stairAlong(x,y);
 return s>=35&&s<=1021&&fabsf(stairSide(x,y))<40;
}
static bool climbing(const Visit&v){return v.room==1&&inStair(v.x,v.y);}
static float eye(const Visit&v){
 if(v.room!=1)return entry::eyeHeight;
 if(!climbing(v))return -402.f;
 // 28 treads in SM_Wall03, 25.06 cm deep with a 20 cm rise.
 float rise=stairAlong(v.x,v.y)-187.76f;
 return -390.f+560.f*clamp(rise/701.68f,0.f,1.f)+
    (entry::eyeHeight-170.f)*ease((rise-701.68f)/72.f);
}
bool Game::allowed(float x,float y)const{
 if(visit.room==1&&inStair(x,y))return true;
 int i=int((x+1600)*.5f),j=int((y+900)*.5f);
 if(i<0||j<0||i>=1220||j>=570||nav.size()!=1220*570||nav[j*1220+i]!=visit.room+1)return false;
 if(!visit.room&&!visit.rest&&fabsf(x)<55&&fabsf(y+244)<43)return false;
 return true;
}
void Game::openBar(bool reset){
 pendingGrowth=false;
 bool arrival=screen!=Screen::Soul&&screen!=Screen::Memo&&screen!=Screen::Bar;
 rabbitEffect=false;
 setScreen(Screen::Explore,.32f);sel=0;near=hover=lookAt=-1;stride=foot=0;
 walked=arrival?0.f:1500.f;
 if(reset){visit.room=0;visit.x=0;visit.y=45;visit.yaw=-90;visit.pitch=0;}
 if(!allowed(visit.x,visit.y)){
  constexpr float spawns[][2]={{0,40},{-1417,-567},{-636,-457}};
  visit.x=spawns[visit.room][0];visit.y=spawns[visit.room][1];
 }
 if(visit.room==2)sound.music("bgm110");else bgm(false);
 refreshPoints();locate();
 if(!arrival&&run.barDrinks==0&&!introBattle&&time>4&&decor.chance(25)&&!visit.room&&!visit.rest)
  speakAny(run.lastLoss?"BAR_F_START010_PHASE000_":"BAR_F_START000_PHASE000_");
}
void Game::refreshPoints(){
 points.clear();
 auto put=[&](K kind,string name,Vec world,float x,float y,int id=-1,int slot=-1,int owner=0){
  float dx=world.x-x,dy=world.y-y;
  Point a;a.kind=kind;a.name=name;a.world=world;a.x=x;a.y=y;a.id=id;a.slot=slot;
  a.owner=kind==K::Mirror?(id==Ice?14:6):kind==K::Picture?22-id:kind==K::Bar?15:owner;
  a.yaw=atan2f(dy,dx)/Deg;
  points.push_back(a);
 };
 if(climbing(visit)){
  put(K::Bar,get("PSV_OPEN_BAR"),{-445,22,116},-512,-17,1);
  put(K::Return,get("PSV_BACK_WC"),searchSpot[15],-1280,-460,1);
  return;
 }
 if(visit.room==0){
  put(K::Femme,introBattle?get("SYS_MEMO_040_TITLE"):visit.rest?get("PSV_COUNTER"):get("SYS_BAR_FEMME"),searchSpot[1],0,12);
  if(introBattle)return;
  // Some root markers on the wall are behind its visible surface. Move their
  // attached flipbook only as far forward as the painted face of the frame.
  auto soulAt=[](int i){
   Vec v=searchSpot[i];v.y=min(v.y,106.f);v.z+=i==3||i==13?20.f:0.f;
   // The armour pivot is above the breastplate. Aim at its visible centre.
   if(i==9)v.z-=28.f;
   return v;
  };
  if(visit.key>=0)put(K::Mirror,visit.key==Silver?get("SOULS_SPECIAL_SILVER01_NAME"):get("SOULS_SPECIAL_GOLD01_NAME"),soulAt(6),-17,-14,visit.key);
  constexpr float standAt[][2]={{-256,-3},{-257,-10},{408,-338},{335,2},{-245,4},{-17,-14}};
  for(int i=0;i<6;i++)if(visit.offers[i]>=0&&!(visit.used&(1<<i))){
   int id=visit.offers[i],spot=regularSpots[i];
   if(spot==6&&visit.key>=0)put(K::FirstSoul,get(run.soulKey(id)+"_NAME"),soulAt(3),-95,1,id,i);
   else put(K::FirstSoul,get(run.soulKey(id)+"_NAME"),soulAt(spot),standAt[i][0],standAt[i][1],id,i,spot);
  }
  // DA_InteractPoint_BookPile opens CS_Search_Tips. It never grants a soul.
  put(K::Notebook,get("SYS_BAR_TIPS"),searchSpot[5]+Vec{5,-37,-16},226,-261,-1,-1,5);
  if(run.paintings>=2)put(K::Picture,get("SYS_DIALOGUE_FEMMEART_03_TITLE"),paintingSpot[2],326,-358,2);
  put(K::Toilet,get("SYS_MEMO_030_TITLE"),searchSpot[0],-307,23);
  put(K::Room,get("PSV_ROOM"),searchSpot[16],-157,-269);
  put(K::Door,get("PSV_ENTRY"),{690,-115,110},590,-42);
  for(int i=0;i<3;i++)if(run.hasKey(i)){
   const auto& spot=itemLayout::display[i];
   put(K::KeyItem,get(fmt("SYS_00KEY_%02d_00",i+1)),{spot.x,spot.y,spot.z},spot.x,-11.f,i,i);
  }
  if(visit.offers[0]<0||(visit.used&1))put(K::Gramophone,get("SYS_05BTN_CHO_99"),searchSpot[2],-242,-3);
 }else if(visit.room==1){
  put(K::Bar,get("PSV_STAIRS"),searchSpot[15],-1413,-653);
  if(run.ice<3&&!(visit.used&64))put(K::Mirror,get(run.soulKey(Ice)+"_NAME"),searchSpot[14]+Vec{24,13,0},-1396,-584,Ice);
  if(run.paintings>=1)put(K::Picture,get("SYS_DIALOGUE_FEMMEART_02_TITLE"),paintingSpot[1],-1400,-642,1);
 }else{
  put(K::Return,get("EVE_090_033"),searchSpot[17],-376,-392);
  if(visit.rest==1)put(K::Lover,get("SYS_MEMO_040_TITLE"),{-557,-307,136},-530,-447);
  put(K::Picture,get("SYS_DIALOGUE_FEMMEART_01_TITLE"),paintingSpot[0],-666,-522,0);
  // Two usable seats beside the chair where the rabbit can appear.
  put(K::Diary,get("SYS_MEMO_130_TITLE"),{-755.9f,-403.8f,81.6f},-636,-457,13);
  put(K::Note,get("PSV_RECORDS"),{-711.9f,-369.4f,81.6f},-626,-480);
 }
 if(visit.rabbit){
  constexpr float go[][2]={{-146,-9},{-296,-23},{-139,-258},{116,-312},{389,-367},{-1437,-619},{-673,-525},{334,-312}};
  int id=clamp(visit.rabbit-1,0,7);
  int room=id==5?1:id==6?2:0;
  if(room==visit.room)put(K::Rabbit,get("PSV_RABBIT"),rabbitSpot[id],go[id][0],go[id][1]);
 }
}
void Game::locate(){
 float bob=opts.effects?sinf(stride)*min(foot*15.f,1.f)*1.8f:0;
 // The post-battle standing camera is slightly lower than the scripted entrance.
 const float atEye=eye(visit)-(!visit.room&&!introBattle?2.f:0.f);
 camera.set({visit.x,visit.y,atEye+bob},visit.yaw,visit.pitch,float(opts.fov));
 float best=9999;int old=near;near=-1;
 for(int i=0;i<int(points.size());i++){
  auto &a=points[i];
  a.dist=(a.world-camera.pos).norm();a.zoom=0;
  float k=0;
  if(!camera.project(a.world,a.sx,a.sy,k))continue;
  if(a.sx<-40||a.sx>1000||a.sy<-30||a.sy>574)continue;
  // World props remain visible at room distance. Depth testing hides those
  // behind scenery. The independent reach check below still gates interaction.
  if(visit.room==0&&visit.y>-109&&a.world.y< -207&&fabsf(visit.x)<350&&a.kind!=K::Femme)continue;
  if(!visit.room&&visit.y< -191&&a.world.y>0&&fabsf(visit.x)<330)continue;
  if(a.dist<265&&(a.kind==K::Femme||a.kind==K::Notebook||a.kind==K::Rabbit||a.kind==K::FirstSoul||
      a.kind==K::Mirror||a.kind==K::Picture||a.kind==K::Lover||a.kind==K::Note||a.kind==K::Diary)&&
      blocked(camera.pos,a.world))continue;
  a.zoom=k;
  float dx=a.sx-480,dy=a.sy-272;
  float radius=sqrtf(dx*dx+dy*dy);
  // Keys and the fragment have individual 30 x 30 x 60 cm interaction
  // boxes. Reaching from the opposite side of the bar is not allowed.
  if(a.kind==K::KeyItem){
   float px=15*k,py=30*k;
   if(visit.y<a.world.y||a.dist>210||fabsf(dx)>px||fabsf(dy)>py)continue;
  }
  float limit=a.kind==K::Femme?238.f:a.kind==K::KeyItem?210.f:a.kind==K::Room?191.f:a.kind==K::Rabbit?210.f:200.f;
  if(a.dist>limit||radius>168)continue;
  float score=radius+.27f*a.dist-(a.kind==K::Rabbit?8:0);
  if(score<best){best=score;near=i;}
 }
 if(old!=near&&screen==Screen::Explore){if(near>=0)sound.se("SearchFocus",47);focusTime=0;}
}
void Game::moveTo(int i){
 if(i<0||i>=int(points.size()))return;
 auto a=points[i];visit.x=a.x;visit.y=a.y;
 if(!allowed(a.x,a.y)){
  bool moved=false;
  for(int r=2;r<=94&&!moved;r+=2)for(int j=0;j<20;j++){
   float dx=cosf(Pi*j*.1f)*r,dy=sinf(Pi*j*.1f)*r;
   if(allowed(a.x+dx,a.y+dy)){visit.x=a.x+dx;visit.y=a.y+dy;moved=true;break;}
  }
  if(!moved){openBar(true);return;}
 }
 float x=a.world.x-visit.x,y=a.world.y-visit.y;
 visit.yaw=atan2f(y,x)/Deg;
 visit.pitch=clamp(atan2f(a.world.z-eye(visit)+(!visit.room&&!introBattle?2.f:0.f),sqrtf(x*x+y*y))/Deg,-57.f,56.f);
 if(a.kind==K::Femme)visit.pitch=-4;
 foot=0;transition=.15f;t=0;locate();near=i;focusTime=.4f;sound.se("SearchFocus",60);
}
int barGreetingFace(const string&key);
const char* Game::barTrack()const{
 return lateBarTalk()?"bgm180":run.challenge&&run.stage().pressure==1?"bgm120":"bgm150_2";
}
void Game::walk(const Input&in){
 if(!visit.room&&!visit.rest&&!introBattle&&p.art.worker&&t>=.065f&&t-dt<.065f){
  // The greeting uses the decoration stream. Look ahead without consuming
  // a roll or modifying what the bar will say on a later interaction.
  Random peek=decor;
  string line=fmt("BAR_F_NEXTBATTLE_PHASE000_%03d",10*peek.pick(10));
  int face=barGreetingFace(line);
  sound.prepare(barTrack());sound.prepare(line);
  if(face>=1&&face<=15)p.actor.prime(p.movies,tag(fmt("T_FAM_STANDBY_A_TYPEA_%02d",face)));
 }
 if(in.tap(18,5,81,47)){pause();return;}
 if(in.hit(Select)||in.tap(0,480,130,64)){
  overlay(Layer::Jump,near<0?0:near);sound.se("OpenMenu");return;
 }
 if(in.hit(Tri)){tab=1;page=0;overlay(Layer::Book);sound.se("Book_Open");return;}
 if(in.hit(Square)&&!visit.room){moveTo(0);return;}
 if(in.hit(L|R)){visit.yaw+=in.hit(L)?-45:45;visit.pitch=0;}
 float v=opts.sensitivity*15.f+50;
 visit.yaw=angleDelta(visit.yaw+dt*in.rx*v+in.dragX*v*.00135f);
 visit.pitch=clamp(visit.pitch+(opts.invert?1:-1)*v*(dt*in.ry*.79f+in.dragY*.00105f),-59.f,65.f);
 float right=in.lx+int(bool(in.held&Right))-int(bool(in.held&Left));
 float forward=-in.ly+int(bool(in.held&Up))-int(bool(in.held&Down));
 float speed=dt*(opts.pace*15+74);
 float length=sqrtf(forward*forward+right*right);
 if(length>.02f){
  float cs=cosf(visit.yaw*Deg),sn=sinf(visit.yaw*Deg);
  float dx=(forward*cs-right*sn)*speed/max(1.f,length),dy=(forward*sn+right*cs)*speed/max(1.f,length);
  int steps=1+int(max(fabsf(dx),fabsf(dy))/3);dx/=steps;dy/=steps;
  float x=visit.x,y=visit.y;
  for(int i=0;i<steps;i++){
   if(allowed(visit.x+dx,visit.y))visit.x+=dx;
   if(allowed(visit.x,visit.y+dy))visit.y+=dy;
  }
  float dist=hypotf(visit.x-x,visit.y-y);
  int old=int(stride/Pi);stride+=dist*.054f;
  if(dist>.01f){foot=.18f;walked+=dist;}else foot=max(0.f,foot-dt);
  if(old!=int(stride/Pi))sound.se(fmt("Footstep_%s_%s",visit.room==1&&!climbing(visit)?"Toilet":"Bar",old%2?"L":"R"),55);
 }else foot=max(0.f,foot-dt);
 locate();
 // This overlap belongs only to CS_EVENT_000_00. It works even with the
 // camera facing away from the bar. Keep explicit interaction as a shortcut.
 if(introBattle&&!visit.room&&fabsf(visit.x-entry::center.x)<=entry::extent.x&&
    fabsf(visit.y-entry::center.y)<=entry::extent.y&&fabsf(eye(visit)-entry::center.z)<=entry::extent.z){
  play(Story::Meet);return;
 }
 if(in.hit(Ok)&&near>=0){interact(near);return;}
 if(in.hit(Back)&&visit.room==1){
  if(!run.challenge&&run.lastLoss&&run.lastOver)play(Story::End4);
  else if(climbing(visit))play(Story::WelcomeBack);
  else play(Story::ToBar);
  return;
 }
 if(in.hit(Back)&&visit.room){
  for(int i=0;i<int(points.size());i++)if(points[i].kind==K::Return||points[i].kind==K::Bar){interact(i);return;}
 }
 if(in.tx>=0){
  float best=78;int focus=-1;
  for(int i=0;i<int(points.size());i++){
   const auto &a=points[i];if(!a.zoom)continue;
   float delta=hypotf(a.sx-in.tx,a.sy-in.ty);
   if(delta<best){best=delta;focus=i;}
  }
  if(focus<0&&near>=0&&in.tap(310,330,340,143))focus=near;
  if(focus>=0){
   if(focus==near||points[focus].dist<193)interact(focus);
   else notify(get("PSV_CLOSER"),1.25f);
   return;
  }
 }
}
void Game::enterRoom(){
 if(visit.rest==1)play(Story::Room);
}
void Game::memo(int id){readId=id;unlockMemo(id);setScreen(Screen::Memo);sound.se("YourMemoOpen");checkpoint(InBar);}
void Game::interact(int index){
 if(index<0||index>=int(points.size()))return;
 Point a=points[index];
 switch(a.kind){
  case K::Femme:
   if(introBattle)play(Story::Meet);
   else if(visit.rest)notify(get("SYS_BAR_FAMROOM_STOOL"),3.f);
   else startBar();
   break;
  case K::Door:
   if(run.recovered()&&!run.challenge)confirm(Prompt::Door);
   else{notify(get("SYS_BAR_DOOR"));sound.se("DoorIsLocked");}break;
  case K::Room:
   if(visit.rest==1)play(Story::AtDoor);
   else{notify(get("SYS_BAR_FAMROOM_DOOR"));sound.se("DoorIsLocked");}break;
  case K::Return:
   if(climbing(visit)){
    visit.x=-1417;visit.y=-567;visit.yaw=-111;visit.pitch=-4;
    sound.se("CloseFamDoor");openBar();checkpoint(InBar);break;
   }
   if(visit.rest==2){play(Story::LeaveRoom);break;}
   visit.room=0;visit.x=-156;visit.y=-289;visit.yaw=55;visit.pitch=0;
   sound.se("CloseFamDoor");openBar();checkpoint(InBar);break;
  case K::Toilet:notify(get("SYS_BAR_TOILET_DOOR"));sound.se("DoorIsLocked");break;
  case K::Bar:
   if(!run.challenge&&run.lastLoss&&run.lastOver){play(Story::End4);break;}
   if(climbing(visit)){play(Story::WelcomeBack);break;}
   visit.x=-1280;visit.y=-460;visit.yaw=30;visit.pitch=26;
   sound.se("OpenToiletDoor");openBar();checkpoint(InBar);
   break;
  case K::Mirror:case K::FirstSoul:
   field=a.slot;soulId=a.id;sel=1;sub=0;setScreen(Screen::Soul);sound.se("Soul_Interact");speak(run.soulKey(a.id)+"_010");break;
  case K::Rabbit:{
   // CS_Search_Rabbit adds 0x32 coins. Memo130 is on the stool and
   // Memo150 belongs to the soul event, outside the DA_Tips rabbit list.
   profile.award(32);profile.earn(50);visit.rabbit=0;
   readId=-1;
   for(int n=0;n<15;++n)
    if(n!=13&&!noteSeen(n)){readId=n;break;}
   if(readId>=0)unlockMemo(readId);
   rabbitOrigin=a.world;rabbitEffect=opts.animation;
   refreshPoints();locate();
   if(rabbitEffect){sound.se("TrickCardVanish");setScreen(Screen::Memo,0);}
   else{sound.se("GainCoins");if(readId>=0){setScreen(Screen::Memo,0);sound.se("Memo_Open");}}
   checkpoint(InBar);
   if(readId>=0)notify(get("SYS_BAR_DISCOVERYUSAGI")+"    "+get("HELP_030_TITLE")+" +50",2.5f,gold);
   else if(!rabbitEffect)notify(get("HELP_030_TITLE")+" +50",2.f,gold);
   break;
  }
  case K::KeyItem:
   if(a.id>=0&&a.id<3&&run.hasKey(a.id)){
    overlay(Layer::ItemRead,a.id);touchChoice=false;sound.se("ClickButton");
   }
   break;
  case K::Picture:play(Story(int(Story::Picture1)+a.id));break;
  case K::Diary:memo(13);break;
  case K::Note:confirm(Prompt::Documents);break;
  case K::Lover:confirm(Prompt::Rest);break;
  case K::Notebook:tab=1;page=0;overlay(Layer::Book);sound.se("Book_Open");break;
  case K::Gramophone:
   run.look=cycle(run.look,1,5);sound.music(fmt("bgm%03d",run.look==4?140:70+run.look*10));
   notify(get(fmt("SYS_05BTN_CHO_99_LEVEL%d",run.look+1)));checkpoint(InBar);break;
  default:break;
 }
}
void Game::collect(int id,int slot){
 int rank=run.nextRank(id);
 if(!rank){sound.se("Error");return;}
 string k=run.soulKey(id,rank);
 readSoulStats(beforeSoul);
 if(!run.gainSoul(id,profile)){sound.se("Error");notify(get("PSV_NO_COINS"),1.35f,blush);return;}
 acquiredRank=rank;
 if(id==Ice)visit.remember(6);
 else if(slot>=0&&slot<6)visit.remember(slot);
 if(id==Silver||id==Gold){run.look=run.tier-1;visit.key=-1;}
 checkpoint(InBar);soulId=id;topic=k;refreshPoints();locate();
 if(id==Silver||id==Gold){play(id==Silver?Story::SilverSoul:Story::GoldSoul);return;}
 if(opts.animation)play(Story::AcquireSoul);
 else{sound.se("Soul_Gain");openBar();speak(k+"_020");notify(get("PSV_DRANK")+" "+get(k+"_NAME"),2,mint);}
}
void Game::startBar(){
 setScreen(Screen::Bar);sel=0;sub=0;
 if(visit.rest){speak("BAR_F_NEXTBATTLE_PHASE000_110");return;}
 sound.music(barTrack());
 string key=fmt("BAR_F_NEXTBATTLE_PHASE000_%03d",10*decor.pick(10));
 barFace=barGreetingFace(key);speak(key);
}
void Game::startNext(int step){
 if(run.challenge){
  int expense=run.byeCost(step);
  if(run.round-1+step>99){notify(get("PSV_ROUND_LIMIT"));return;}
  if(!profile.pay(expense)){notify(get("PSV_NO_COINS"),1.4f,blush);sound.se("Error");return;}
  run.round+=step-1;
 }
 beginDuel();
}
static vector<string> barChoices(Game& g){
 if(g.sub==1)return {g.get("SYS_DIALOGUE_99inHELL_CHOICE01"),g.get("SYS_DIALOGUE_99inHELL_CHOICE02"),g.get("SYS_DIALOGUE_99inHELL_CHOICE03"),g.get("SYS_05BTN_CHO_010")};
 if(g.sub==2){
  vector<string>a;
  for(int i=1;i<=5;i++)a.push_back(g.get(fmt("SYS_05BTN_CHO_99_LEVEL%d",i)));
  a.push_back(g.get("SYS_05BTN_SET_052"));return a;
 }
 if(g.visit.rest)return {g.get("BAR_F_NEXTBATTLE_PHASE000_135"),g.get("SYS_05BTN_CHO_000"),g.get("SYS_05BTN_CHO_010")};
 vector<string>a={g.get("SYS_05BTN_CHO_000"),g.get("SYS_05BTN_CHO_010")};
 if(!g.visit.drank)a.push_back(g.get("SYS_05BTN_CHO_020"));
 if(g.run.challenge)a.push_back(g.get("SYS_05BTN_CHO_99"));
 else if(g.run.recovered())a.push_back(g.get("SYS_MEMO_110_TITLE"));
 return a;
}
static float barTop(int n){return 263.f-(n-1)*24.f;}
void Game::updateExplore(const Input&in){
 if(screen==Screen::Explore){walk(in);return;}
 if(screen==Screen::Memo&&rabbitEffect){
  if(t>=.50f&&t-dt<.50f)sound.se("GainCoins");
  if(readId<0){
   if(t>=.75f||in.hit(Ok|Back)||in.tx>=0){openBar();notify(get("HELP_030_TITLE")+" +50",2.f,gold);}
   return;
  }
  if(t>=.75f&&t-dt<.75f)sound.se("Memo_Open");
  if(t<.75f&&in.hit(Ok)){t=.76f;sound.se("Memo_Open");return;}
 }
 if(screen==Screen::Bar&&in.hit(Back)&&(sub==1||sub==2)){
  sub=0;sel=0;sound.se("CancelSelected");return;
 }
 if(in.hit(Back)||(screen==Screen::Memo&&(in.hit(Ok)||in.tx>=0))){sound.hush();speakTime=0;openBar();return;}
 if(screen==Screen::Soul){
  if(soulId>=Pride&&soulId<=Gluttony&&(in.tap(676,306,47,45)||in.hit(Tri))){
   instructions(2);sub=98;return;
  }
  if(in.tap(176,120,44,45)||in.hit(Select)){instructions(3);sub=99;return;}
  if(handInput(in,367,427,206,226)){
   if(sel==1)collect(soulId,field);
   else openBar();
  }
 }else if(screen==Screen::Bar){
  auto a=barChoices(*this);int size=int(a.size());
  float y=barTop(size);
  if(!sub&&!visit.drank&&!visit.rest&&(in.hit(Tri)||in.tap(571,int(y+75),45,43))){
   instructions(5);sub=99;return;
  }
  if(!menuInput(in,sel,size,480,y,sub==1?333:232,48))return;
  sound.se("ClickButton");
  if(sub==2){
   if(sel<5){
    run.look=sel;sound.music(fmt("bgm%03d",run.look==4?140:70+run.look*10));
    notify(a[sel]);checkpoint(InBar);
   }
   sub=0;sel=0;return;
  }
  if((sub==1&&sel==3)||(!sub&&sel==(visit.rest?2:1))){openBar();return;}
  if(sub==1){startNext(sel==0?1:sel==1?5:10);return;}
  if(visit.rest&&!sel){enterRoom();return;}
  if(!visit.rest&&!visit.drank&&sel==2){play(Story::DrinkTogether);return;}
  if(run.challenge&&!visit.rest&&sel==size-1){sel=clamp(run.look,0,4);sub=2;return;}
  if(!run.challenge&&run.recovered()){play(Story::Escape);return;}
  if(run.challenge){sel=0;sub=1;return;}
  startNext();
 }
}

static const std::array<string,28>& waveKeys(){
 static const std::array<string,28> keys=[](){
  std::array<string,28> names;
  for(int i=0;i<28;++i)names[i]=fmt("wave%d",i);
  return names;
 }();
 return keys;
}
void Game::anticipateWave(int cel){
 // Give the single picture worker up to two thirds of a second
 // of lead at 24 fps. Existing textures are only touched, never
 // duplicated or pinned outside the entrance.
 if(!p.art.worker)return;
 const auto& keys=waveKeys();
 for(int n=cel+1;n<min(cel+17,56);++n)
  if(!p.art.anticipate(tag(keys[n%28]),p.art.grade))break;
}
void Game::drawStanding(bool wave,float seconds){
 if(wave){
  // The down-light in Light_Event000 points through the centre of the
  // counter stool. Render its pool and volume with depth-tested vertices.
  const auto& spot=entry::eventPool;
  p.floorGlow({spot.x,spot.y,.50f},spot.z*1.92f,rgb(255,211,182,72),false,camera);
  if(opts.effects)p.floorGlow({spot.x,spot.y,.7f},spot.z*1.12f,rgb(255,230,204,32),true,camera);
 }
 // SearchMode_Fam has a 222 x 431.2 plane at half scale, rooted at (0,-244,-1).
 // The counter now hides the legs correctly at any viewing angle.
 Vec center=entry::standing+Vec{0,0,107.8f};
 // The entrance arm is a separate plane behind the pillar, not part of
 // the standing figure. Two cycles at 24 fps finish before input is enabled.
 if(wave&&screen==Screen::Script&&seconds<56.f/24){
  int cel=seconds<0?-1:int(seconds*24.f);
  anticipateWave(cel);
  if(cel>=0)p.upright(waveKeys()[cel%28],camera,entry::hand,entry::handSize,entry::handSize);
 }
 float x=0,y=0,z=0;
 if(!camera.project(center,x,y,z)||x< -1000||x>1960)return;
 p.upright("stand1",camera,center,103.1f,205.45f);
 if(!wave&&opts.effects&&camera.pos.y< -150.f){
  // Low bounce from the lit tiles behind the counter.
  float amount=ease((-150.f-camera.pos.y)/100.f);
  p.upright("soft",camera,center-camera.dir*2-Vec{0,0,83},165,148,alpha(rgb(255,215,243,79),amount));
 }
}
void Game::drawLife(float seconds){
 // The life counters live on the three skulls in GamePlay, not on the bar.
 for(int i=0;i<3;i++){
  const Vec& wick=candleFire[i];
  float elapsed=seconds-extinguishAt;
  bool out=seconds>=0&&i==lifeBefore-1&&elapsed>=0;
  if(i>=(seconds<0?run.candles:lifeBefore)||(out&&elapsed>1.09f))continue;
  float x,y,z;
  if(!camera.project(wick,x,y,z)||x< -125||x>1085||y< -224||y>768)continue;
  float fade=out?1.f-sat(elapsed*2):.89f+.11f*sinf(time*9+i*2.7f);
  p.upright("soft",camera,wick+Vec{0,0,2.4f},22,24,alpha(rgb(35,146,255),fade*.62f));
  auto key=out?flips::FIRE_A_TYPEB_OUT.at(elapsed):flips::FIRE_A_TYPEB_LOOP1.at(time+i/3.f,true);
  p.upright(key,camera,wick+Vec{0,0,5.75f},13.8f,13.8f);
 }
}
void Game::lossSound(float before,float now){
 if(before<2.06667f&&now>=2.06667f)sound.cinematic("PlayerVomit_Toilet");
 if(before<extinguishAt&&now>=extinguishAt)sound.se("ExtinguishLife");
}
void Game::lossScene(float seconds){
 // Interpolate the original LS_PukePlayer transform and fade tracks.
 int m=1;while(m<3&&seconds>lossCamera[m][0])m++;
 auto a=lossCamera[m-1],b=lossCamera[m];
 float f=sat((seconds-a[0])/(b[0]-a[0]));
 f=f*f*(3-2*f);
 auto component=[&](int i){return mix(a[i],b[i],f);};
 float shake=opts.effects?sin(time*28)*sat(1-fabsf(seconds-2.27f)*2.1f):0.f;
 camera.set({component(1),component(2),component(3)},component(4),component(5)+shake,101.f);
 int j=1;while(j<7&&seconds>lossFade[j][0])j++;
 float k=sat((seconds-lossFade[j-1][0])/(lossFade[j][0]-lossFade[j-1][0]));
 float blackness=mix(lossFade[j-1][1],lossFade[j][1],k);
 if(blackness<.999f){
  p.world.draw(camera,min(3,run.paintings+1),opts.effects?run.look:0);
  gpu::begin3D(camera);drawLife(seconds);gpu::end3D();aura();
 }
 if(blackness>0)p.rect(0,0,W,H,alpha(black,blackness));
}
// The PC places these planes in the level, beside the candle and books.
// Keep them fixed in the world while moving around the bar. The depth
// buffer hides them behind the furniture just like the other props.
// All three MI_KEY_I_* use BaseM_UnLitMasked_RemovePostProcess.
static void keyPlane(Paint& p,const Camera& camera,int id){
 const auto& a=itemLayout::display[id];
 auto* tex=p.art.get(tag(fmt("key%d",id)));if(!tex)return;
 // BP_InteractObjectReward turns the KeyImagePivot towards the camera.
 // Rotating the trimmed quad about its centre displaces the key ring.
 float dx=camera.pos.x-a.pivotX,dy=camera.pos.y-a.y;
 float dist=sqrtf(dx*dx+dy*dy);
 Vec right=dist>.01f?Vec{dy/dist,-dx/dist,0}:Vec{1,0,0};
 Vec mid=Vec{a.pivotX,a.y,a.z}+right*(a.x-a.pivotX);
 Vec side=right*(a.w*.5f*cosf(a.angle));side.z=-a.w*.5f*sinf(a.angle);
 Vec up=right*(a.h*.5f*sinf(a.angle));up.z=a.h*.5f*cosf(a.angle);
 auto uv=[&](float u,float v){
  Vec q=mid+side*(2*u-1)+up*(1-2*v);
  return Vtx{q.x,q.y,q.z,u,v};
 };
 Vtx vertices[]={uv(0,1),uv(0,0),uv(1,0),uv(1,1)};
 constexpr u16 indices[]={0,1,2,0,2,3};
 gpu::geometry(*tex,{0,white,4,6,1,mid,a.h},vertices,indices);
}
void Game::viewExplore(){
 // Start the eight original cels on focus. Interaction must not wait
 // for I/O, even when the object itself uses a 3D highlight.
 if(p.art.worker&&screen==Screen::Explore&&near>=0&&near<int(points.size())){
  const auto& spot=points[near];
  if(spot.kind==K::FirstSoul||spot.kind==K::Mirror)p.warmSpirit(ghostType(spot.id),0.f);
 }
 u32 hints=0,cold=0;int active=-1;
 for(int i=0;i<int(points.size());i++){
  const auto& a=points[i];int spot=a.owner;
  // A gauntlet or spear can be on screen while the interaction anchor
  // is outside it. Let the depth-tested mesh decide what is visible.
  if(spot<=0||(a.zoom<=0&&a.kind!=K::FirstSoul))continue;
  bool examining=screen==Screen::Soul&&a.id==soulId&&a.slot==field;
  if((a.kind==K::Picture||a.kind==K::Notebook)&&near!=i)continue;
  if(a.kind==K::Bar&&(near!=i||climbing(visit)))continue;
  if(near==i&&a.kind==K::FirstSoul)examining=true;
  hints|=1u<<spot;
  if(a.kind==K::Mirror||a.kind==K::Picture||a.kind==K::Bar||
    (a.kind==K::FirstSoul&&!examining&&a.id>=Dareka&&a.id<=Blessed))cold|=1u<<spot;
  if(near==i||examining)active=spot;
 }
 if(screen==Screen::Script&&story==Story::AcquireSoul&&backdrop=="T_PLAYER_PRAY_SOUL_A"&&field>=0&&field<6){
  active=regularSpots[field];hints|=1u<<active;
  if(soulId>=Dareka&&soulId<=Blessed)cold|=1u<<active;
 }
 p.world.draw(camera,min(3,run.paintings+1),opts.effects?run.look:0,introBattle!=0,
              hints,cold,active,.5f+.5f*sinf(time*3.1f),screen==Screen::Script?-1:visit.room);

 if(!visit.room&&camera.pos.y> -164&&camera.pos.y<300)drawWicks();
 gpu::begin3D(camera);
 if(!visit.room){
  if(opts.effects&&!introBattle){
   const auto& spot=entry::rearPool;
   p.floorGlow({spot.x,spot.y,.57f},spot.z*2.62f,rgb(255,216,247,93),false,camera);
   p.floorGlow({camera.pos.x,camera.pos.y,.61f},entry::feetRadius,rgb(255,206,244,50),false,camera);
  }
  if(opts.effects&&!introBattle)for(int i=-1;i<=1;i++)
   p.upright("soft",camera,{i*131.f,i?-352.f:-355.f,186},i?133.f:198.f,336,alpha(rgb(255,127,201,run.look==2?19:54),sat(-camera.dir.y)));
  if(!visit.rest)drawStanding(introBattle!=0,t);
 }
 if(screen==Screen::Memo&&rabbitEffect&&t<flips::RabbitSmoke_Temp.duration()){
  p.upright(flips::RabbitSmoke_Temp.at(t),camera,rabbitOrigin+Vec{0,0,9*t},62,62);
 }
 if(visit.room==1){
  if(!climbing(visit))drawLife();
  const Vec lights[]={{-633,-160,104},{-792,-251,-39},{-933,-332,-175},{-1111,-435,-340},
   {-698,-51,104},{-856,-142,-39},{-997,-224,-175},{-1175,-326,-340},{-1480,-612,-356}};
  for(int i=0;i<9;i++){
   Vec pos=lights[i];float x,y,z;
   if(!camera.project(pos,x,y,z)||x< -220||x>1180||y< -260||y>804)continue;
   float flicker=.54f+.08f*sinf(time*8+i*1.35f);
   p.upright("soft",camera,pos,120,128,alpha(rgb(254,78,50),flicker*.5f));
   p.upright("soft",camera,pos,46,61,alpha(rgb(255,131,45),flicker));
   p.upright(flips::FIRE_A_TYPEA_LOOP.at(time+i*.25f,true),camera,pos+Vec{0,0,5.8f},23,23);
  }
  if(climbing(visit)){
   p.upright("soft",camera,{-458,13,115},236,295,rgb(216,149,244,107));
  }
 }
 for(int i=0;i<int(points.size());i++){
  const auto&a=points[i];if(a.zoom<=0)continue;
  float y=a.sy;
  if(a.kind==K::KeyItem){
   keyPlane(p,camera,a.id);
  }else if(a.kind==K::FirstSoul||a.kind==K::Mirror){
   if(screen==Screen::Soul&&a.id==soulId&&a.slot==field)continue;
   // In the search camera only the host object glows. The animated soul
   // emerges on interaction. Keep the sprite as a low-memory fallback.
   if(a.owner&&p.world.shapes[a.owner].t)continue;
   int id=ghostType(a.id);
   float sz=clamp(34*a.zoom,39.f,205.f);
   y+=sinf(time*2.15f+i)*min(6.f,sz*.08f);
   constexpr u32 glows[]={rgb(38,101,255),rgb(113,225,228),rgb(188,63,255),rgb(70,206,251),rgb(255,60,158),rgb(254,39,45),rgb(255,210,49),rgb(58,228,70),rgb(254,124,39),rgb(176,216,255),gold,mint,rgb(110,235,255)};
   Vec m=a.world;m.z+=(a.sy-y)/a.zoom;
   p.upright("soft",camera,m,52.f,65.f,alpha(glows[id],.42f+.065f*sinf(time*3+i)));
   p.upright(flips::ghost[id].at(time+i*.125f,true),camera,m,33,45);
  }else if(a.kind==K::Rabbit){
   p.upright("rabbit",camera,a.world,31,34);
  }else if(a.kind==K::Lover){
   p.upright("stand",camera,a.world-Vec{0,0,37},95,192);
  }else if(a.kind==K::Note||a.kind==K::Diary){
   p.note("memo",a.world,a.kind==K::Diary?161.f:122.f);
  }
 }
 gpu::end3D();
 for(int i=0;i<int(points.size());i++){
  const auto&a=points[i];if(a.zoom<=0)continue;
  float x=a.sx,y=a.sy;
  bool active=near==i;
  if(a.kind==K::KeyItem)continue;
  if(!a.owner&&(active||a.dist<185)&&a.kind!=K::FirstSoul&&a.kind!=K::Mirror&&a.kind!=K::Rabbit&&a.kind!=K::Femme){
   float dot=active?12:7;
   p.center("soft",x,y,dot*3.2f,dot*3.2f,active?pink:alpha(white,.68f));
   p.center("shadow",x,y,dot,dot,white);
  }
 }
 aura();
 if(screen!=Screen::Explore||layer!=Layer::None)return;
 menuIcon();
 if(introBattle){
  if(walked<325.f&&t<9.f){
   float opacity=clamp(min(325.f-walked,(9.f-t)*145.f)/63.f,0.f,1.f);
   p.center("box",480,469,248,33,alpha(white,opacity));
   label(get("PSV_MOVE"),480,459,16,alpha(white,opacity),1,191);
  }
  return;
 }
 if(tipTime>0&&tip==get("SYS_BAR_SEARCHSTART")&&walked<4.f)return;
 p.center("shadow",480,272,13,13,alpha(black,.67f));
 p.center("shadow",480,272,7,7,near<0?white:mint);
 if(near>=0&&near<int(points.size())&&(!visit.rest||points[near].kind!=K::Femme)){
  auto&a=points[near];
  string action=a.kind==K::Femme?(visit.rest?get("SYS_BAR_NOFEMME"):get("SYS_BAR_FEMME")):
    a.kind==K::Bar?get("SYS_05BTN_INT_010"):a.kind==K::Gramophone?a.name:get("SYS_05BTN_INT_000");
  p.center("button",480,439,232,31);
  p.rect(370,426,220,26,rgb(0,0,0,150));
  label(action,keyHints?492.f:480.f,429,16,white,1,keyHints?161.f:188.f);
  padMark(Ok,492-min(80.f,p.body.width(action,16)*.5f)-18,439,24);
 }
 if(speakTime>0&&!saying.empty()){p.img("shade",0,116,W,-116,rgb(0,0,0,171));subtitle(saying,29,false,17);}
 else if((walked<155&&t<7.f)||t<1.6f){
  float opacity=min(clamp((7.f-t)*2,0.f,1.f),max(clamp((1.6f-t)*2,0.f,1.f),clamp((155-walked)/48.f,0.f,1.f)));
  p.img("shade",0,450,W,94,alpha(black,opacity*.84f));
  p.text(keyName(Select)+"  "+get("PSV_PLACES"),21,507,16,alpha(paper,opacity),0,146);
  p.text(get("PSV_MOVE")+"      "+get("PSV_LOOK")+"      "+btn()+"  "+get("SYS_05BTN_INT_000"),480,503,19,alpha(white,opacity),1,515,true);
  p.text(visit.room==1?btn(false)+"  "+get("SYS_05BTN_INT_010"):visit.room==2?btn(false)+"  "+get("SYS_05BTN_SET_052"):keyName(Tri)+"  "+get("PSV_BOOK"),937,507,16,alpha(paper,opacity),2,195);
 }
 if(!introBattle&&walked<140&&t<4.2f){
  if(t>1.3f)cash(profile.coins,20,51);
 }
}
void Game::drawBar(){
 if(p.art.worker&&!visit.rest&&p.overlay.clip!=tag("T_FAM_CHEERS_A_TYPEA_Still"))
  p.overlay.prime(p.movies,tag("T_FAM_CHEERS_A_TYPEA_Still"));
 if(visit.rest){viewExplore();p.rect(0,0,W,H,rgb(5,0,9,92));}
 else barPortrait(barFace);
 auto a=barChoices(*this);int size=int(a.size());
 for(int i=0;i<size;i++){
  float y=barTop(size)+48*i;
  button(a[i],480,y,sub==1?333:232,37,i==sel,true,17);
  if(a[i]==get("SYS_05BTN_CHO_020"))p.pic("helpIcon",593,y-11,21);
 }
 subtitle(saying,30,false,17);
}
void Game::drawSoul(){
 if(opts.animation&&p.art.worker){
  u32 movie=tag(soulId==Silver?"T_PRERENDER_CRIME":soulId==Gold?"T_PRERENDER_PUNISHMENT":"T_PLAYER_PRAY_SOUL_A");
  if(p.overlay.clip!=movie)p.overlay.prime(p.movies,movie);
 }
 p.rect(0,0,W,H,rgb(6,1,14,39));
 string k=run.soulKey(soulId);
 int type=ghostType(soulId);
 p.center("soft",480,228,425,406,alpha(type==10?gold:type==12?mint:pink,.23f));
 p.spirit(type,t,480,212,586);
 p.img("money",-13,138,225,53);boardNumber(profile.coins,99,164,21,111,false);
 p.pic("helpIcon",198,142,21);
 searchDescription(get(k+"_NAME"),get(k+"_TEXT"),soulId>=Pride&&soulId<=Gluttony);
 drawBothHands(get("SYS_05BTN_DRK_SOUL_010"),get("SYS_05BTN_DRK_SOUL_000"),sel,run.cost(soulId),0,true);
 p.img("shade",0,121,960,-121,rgb(0,0,0,190));
 subtitle(saying,29,false,17);
}
void Game::drawMap(){
 box(545,12,409,516,true);
 titleStrip(visit.room==0?get("PSV_BAR"):visit.room==1?get("SYS_MEMO_030_TITLE"):get("PSV_ROOM"),750,46,297,pink,21);
 for(int i=0;i<int(points.size());i++){
  bool active=i==row;float y=89+jumpSpacing()*i;
  if(active)p.center("green",750,y,322,min(27.f,jumpSpacing()-1));
  p.text(points[i].name,750,y-11,18,active?black:paper,1,295);
 }
 label(get("PSV_CHOOSE_PLACE"),266,221,26,white,1,420,true);
 label(btn()+"  "+get("SYS_05BTN_SET_051")+"       "+btn(false)+"  "+get("SYS_05BTN_SET_052"),266,279,18,muted);
}
void Game::drawExplore(){
 if(screen==Screen::Bar){drawBar();return;}
 viewExplore();
 if(screen==Screen::Soul)drawSoul();
 else if(screen==Screen::Memo){
  if(readId<0||(rabbitEffect&&t<.75f))return;
  p.rect(0,0,W,H,alpha(black,.64f));
  memoBox(readId);
 }
}
}

