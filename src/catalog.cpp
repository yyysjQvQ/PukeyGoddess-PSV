#include "game.hpp"
#include "flipbooks.inc"
#include "reward_text.hpp"
#include "panel_layout.inc"
namespace pg {
namespace {
// The PC table lists seventeen notes. Two additional story texts are
// readable on Vita after discovery. Keep those on a separate page so
// newly unlocked text never changes a PC row, a column or a hit box.
namespace tips=panelLayout;
struct Notes{
 static constexpr int common=sizeof(tips::tipOrder)/sizeof(int);
 static_assert(common==17);
 int ids[common+2]{},count=0,at=0;
 explicit Notes(const Game& g){
  for(int id:tips::tipOrder)ids[count++]=id;
  for(int id:{13,15})if(g.noteSeen(id))ids[count++]=id;
  for(int i=1;i<count;i++)if(ids[i]==g.page)at=i;
 }
 bool extra()const{return at>=common;}
 int first()const{return extra()?common:0;}
 int last()const{return extra()?count:common;}
 bool canTurn()const{return count>common;}
};
void noteCell(int i,float&x,float&y){
 x=tips::tipX+tips::tipDX*(i%3);
 y=tips::tipY+tips::tipDY*(i/3);
}
bool explorationCard(const Game&g){
 return g.receivedCard()||g.screen==Screen::Soul||g.screen==Screen::Explore||
        g.screen==Screen::Bar||g.screen==Screen::Memo;
}
void cardSlot(int id,float&x,float&y){
 x=tips::trickX+tips::trickDX*(id<=3?id-1:id<=10?id-4:id-6);
 y=tips::trickY+(id>=4&&id<=10?tips::trickDY:0.f);
}
bool inside(const Input&in,float cx,float cy,float w,float h){
 return in.tap(int(cx-w*.5f),int(cy-h*.5f),int(w),int(h));
}
}
void Game::unlockMemo(int id){
 if(!(profile.memos&(1<<id)))unreadNotes|=1u<<id;
 profile.memos|=1<<id;
}
void Game::memoBox(int id){
 string body=memoText(id,true);
 const bool tutorial=screen==Screen::Script&&id==15;
 const float size=tutorial?13.4f:15.f,w=tutorial?380.f:390.f;
 int rows=0;size_t pos=0;
 while(pos<body.size()){
  auto end=body.find('\n',pos);
  rows+=max(1,int(ceilf(p.body.width(body.substr(pos,end-pos),size)/w)));
  if(end==string::npos)break;
  pos=end+1;
 }
 float leading=min(30.f,270.f/max(1,rows));
 float h=max(142.f,84+leading*rows),y=248-h*.5f;
 box(245,y,470,h);
 titleStrip(memoText(id,false),480,y+34,218,white,17);
 p.paragraph(body,480-w*.5f,y+(tutorial?64:59),size,w,12,white,0,leading/size);
 button(get("SYS_05BTN_MNU_060"),480,y+h+27,191,28,false,true,16);
 if(layer==Layer::None||layer==Layer::Book)padMark(Ok,438,y+h+27,24);
}
void Game::drawNotes(){
 p.img("panel",0,2,W,540);
 p.img("cutin",0,2,W,540);
 menuHeading(get("SYS_BAR_TIPS"));
 const Notes list(*this);
 auto noteButton=[&](const string& text,float x,float y,float w,float h,bool focus,float size){
  bool down=focus&&(held&Ok);
  p.center(down?"baseDown":focus?"focusOld":"baseNormal",x,y,w,h);
  p.text(text,x,y-size*.56f+(down?1:0),size,focus?white:tips::tipInk,1,w*.92f);
 };
 for(int i=list.first();i<list.last();++i){
  float x,y;noteCell(i-list.first(),x,y);
  int id=list.ids[i];bool visible=noteSeen(id);
  string title=visible?memoText(id,false):get("SYS_05BTN_MNU_050");
  noteButton(title,x,y,tips::tipW,tips::tipH,i==list.at,tips::tipTextSize);
  if(visible&&i==list.at&&bookDetail<0)padMark(Ok,x-tips::tipW*.5f+6,y,22);
  if(visible&&(unreadNotes&(1u<<id)))p.text(get("SYS_05BTN_MNU_030"),x-tips::tipW*.5f,y-32,tips::tipBadgeSize,tips::tipNew,0,45);
 }
 noteButton(get("SYS_05BTN_SET_052"),tips::backX,tips::backY,tips::backW,tips::backH,false,16);
 if(bookDetail<0)padMark(Back,tips::backX-42,tips::backY,23);
 if(list.canTurn()){
  noteButton("←",480-tips::pageGap,tips::backY,tips::pageWidth,tips::backH,false,18);
  noteButton("→",480+tips::pageGap,tips::backY,tips::pageWidth,tips::backH,false,18);
  p.text(list.extra()?"2 / 2":"1 / 2",480,tips::backY-11,tips::pageTextSize,paper,1,80);
 }
 label(page>=16&&noteSeen(page)?controlsText("PSV_TABS")+"     "+keyName(Square)+"  "+get("PSV_ART"):controlsText("PSV_TABS"),113,443,14,white,0,262);
 if(bookDetail>=0){
  p.rect(0,0,W,H,rgb(0,0,0,190));
  memoBox(bookDetail);
  if(bookDetail>=16)label(keyName(Square)+"  "+get("PSV_ART"),480,471,15,white);
 }
}
bool Game::trickUnlocked(int id)const{
 if(id>=1&&id<=3)return true;
 if(id>=Liver)return true;
 for(int s=Pride;s<=Gluttony;s++)if(id==sinCard[s])return run.soul[s]>0;
 return false;
}
void Game::trickPlate(int id,int level,float y,bool marked,bool known){
 string name=known?cardText(id,level):get("SYS_05BTN_MNU_050");
 if(known&&id<Liver)name+=level==4?"  MAX":fmt("  Lv. %d",level);
 if(explorationCard(*this)){
  // Put the category and new badge beside the title so four levels
  // still fit at the original 544-pixel height without another page.
  box(150,y,660,122);
  label(get("SYS_05BTN_ING_020"),229,y+8.5f,16,white,1,136,true);
  p.center("cardObi",480,y+17,366,26,rgb(0,200,163));
  p.text(name,480,y+6,20,black,1,332,true);
  if(marked)label(get("SYS_05BTN_MNU_030"),732,y+8,17,pink,1,125,true);
  if(!known)return;
  string detail=cardText(id,level,1);
  RewardBody block(p.body,detail,RewardBody::Card);
  const float divider=block.lines.count>2?98.f:91.f;
  block.draw(p.body,y+32,y+(id<Liver?divider-1:118.f),rgb(0,211,148));
  if(id<Liver){
   p.center("ruleDivider",480,y+divider,620,1.5f,alpha(white,.72f));
   label(get("SYS_05BTN_ING_021")+fmt("：%d",bookRequirement(id,level)),480,y+(divider+104)*.5f,17,white,1,614);
  }
  return;
 }
 box(234,y,492,118);
 label(get("SYS_05BTN_ING_020"),480,y+5,11,white,1,185,true);
 p.center("cardObi",480,y+31,352,20,rgb(0,200,163));
 p.text(name,480,y+22,16,black,1,266,true);
 if(marked)label(get("SYS_05BTN_MNU_030"),278,y+21,13,pink,1,61,true);
 if(!known)return;
 string body=cardText(id,level,1);
 bool longText=p.body.width(body,13)>871||std::count(body.begin(),body.end(),'\n')>=2;
 p.paragraph(body,254,y+(longText?43:50),longText?12:13,452,3,rgb(0,211,148),0,1.10f);
 if(id>=Liver)return;
 p.center("ruleDivider",480,y+87,448,1.5f,alpha(white,.7f));
 label(get("SYS_05BTN_ING_021")+fmt("：%d",bookRequirement(id,level)),480,y+95,13,white,1,445);
}
void Game::drawTrickInfo(int id){
 p.rect(0,0,W,H,rgb(0,0,0,193));
 int lv=id>=Liver?4:run.maxLv(id);
 bool fresh=newTricks&(1u<<id);
 const bool wide=explorationCard(*this);
 const float side=wide?80.f:166.f;
 for(int k=1;k<=4;k++)trickPlate(id,k,24+(wide?124:119)*(k-1),fresh&&k==lv,k<=lv);
 if(id<=Cool)p.pic("glass",side,273,120);
 else{
  int who=0;for(int s=Pride;s<=Gluttony;s++)if(sinCard[s]==id)who=s;
  if(id<Liver)p.pic(flips::soulMenu[soulDetail(who).sprite].at(time,true),side,273,wide?127:139);
  else p.pic(fmt("card%d_1",id),side,273,146);
 }
 if(wide){
  button("",884,445,134,32,false,true,17);
  p.text(get("SYS_05BTN_SET_052"),keyHints?897:884,436,17,rgb(21,8,21),1,keyHints?88:115,true);
  padMark(Back,837,445,23);
  return;
 }
 button(get("SYS_05BTN_SET_052"),812,445,155,28,false,true,16);
 padMark(Back,773,445,23);
}
void Game::drawTrickGrid(int at,bool received){
 if(received)p.rect(0,0,W,H,rgb(0,0,0,106));
 p.img("cutin",0,2,W,540);
 menuHeading(get("SYS_05BTN_MNU_010"));
 menuPanel(160,265);
 for(int i=1;i<=(at>=Liver?12:10);++i){
  float x,y;cardSlot(i,x,y);
  bool focus=at==i,known=trickUnlocked(i);
  if(focus){
   p.center("soft",x,y,149,244,alpha(known?mint:pink,.40f));
   p.rect(x-tips::trickW*.5f-2,y-tips::trickH*.5f-2,tips::trickW+4,tips::trickH+4,alpha(known?mint:pink,.84f));
  }
  string card=known?fmt("card%d_%d",i,run.maxLv(i)):"cardback";
  p.center(card,x,y,tips::trickW,tips::trickH);
  if(focus&&known&&bookDetail<0)padMark(received?Square:Ok,x-tips::trickW*.5f+8,y-tips::trickH*.5f+8,23);
  if(known&&(newTricks&(1u<<i)))label(get("SYS_05BTN_MNU_030"),x,y-91,tips::tipBadgeSize,tips::tipNew,1,64);
 }
 if(bookDetail>=0&&explorationCard(*this)){drawTrickInfo(bookDetail+1);return;}
 button(get("SYS_05BTN_MNU_060"),480,451,191,28,false,true,16);
 if(bookDetail<0)padMark(received?Ok:Back,437,451,23);
 if(received)label(keyName(Square)+"  "+get("PSV_DETAILS"),100,460,18,white,0,255);
 else label(controlsText("PSV_TABS"),100,463,14,white,0,220);
 if(!received)label(keyName(Square)+"  "+get("PSV_SPECIAL"),852,463,14,paper,2,195);
 if(bookDetail>=0)drawTrickInfo(bookDetail+1);
}
bool Game::receivedCard()const{
 return screen==Screen::Script&&story==Story::AcquireSoul&&current<int(lines.size())&&
   (lines[current].view=="soul-rank"||(lines[current].view=="soul-result"&&soulId>=Pride&&soulId<=Gluttony&&acquiredRank==1));
}

bool Game::useCatalog(const Input&in){
 bool received=layer==Layer::None&&receivedCard();
 bool notes=!received&&tab==1;
 if(!received&&tab>1)return false;
 auto close=[&](){
  if(received){sound.se("ClickButton");nextCue();}
  else{layer=previous==Layer::Pause?Layer::Pause:Layer::None;row=0;sound.se("CancelSelected");}
 };
 if(!received&&notes&&page>=16&&noteSeen(page)&&in.hit(Square)){
  gallery=0;galleryShown=-1;bookDetail=-1;lt=0;sound.se("ArtNext");return true;
 }
 if(bookDetail>=0){
  if(in.hit(Ok|Back|Select|Tri|Square|Start)||in.tx>=0){
   if(!notes)newTricks&=~(1u<<(bookDetail+1));
   else unreadNotes&=~(1u<<bookDetail);
   bookDetail=-1;sound.se("CancelSelected");
  }
  return true;
 }
 if(in.hit(Back|Tri|Select|Start)||(!notes&&in.tap(359,428,242,70))||
    (notes&&inside(in,tips::backX,tips::backY,198,58))||in.tap(834,491,126,53)){
  close();return true;
 }
 if(!received){
  int delta=int(in.hit(R))-int(in.hit(L));
  if(in.tap(46,8,198,72))delta=-1;
  if(in.tap(715,8,198,72))delta=1;
  if(delta){tab=cycle(tab,delta,5);page=0;sound.se("SwitchTab");return true;}
 }
 int old=page;
 if(notes){
  const Notes list(*this);
  int at=list.at;
  if(list.canTurn()&&(inside(in,480-tips::pageGap,tips::backY,54,46)||
                      inside(in,480+tips::pageGap,tips::backY,54,46))){
   page=list.ids[list.extra()?0:Notes::common];
   sound.se("SwitchTab");return true;
  }
  bool open=in.hit(Ok);
  for(int i=list.first();i<list.last();++i){
   float x,y;noteCell(i-list.first(),x,y);
   if(inside(in,x,y,tips::tipW,tips::tipH)){at=i;open=true;break;}
  }
  int dx=in.horizontal(),dy=in.vertical();
  if(!open&&dx)at=cycle(at,dx,list.count);
  else if(!open&&dy){
   int local=at-list.first(),col=local%3,rows=(list.last()-list.first()+2-col)/3;
   at=list.first()+col+3*cycle(local/3,dy,rows);
  }
  page=list.ids[at];
  if(open){
   if(!noteSeen(page))sound.se("Error");
   else{bookDetail=page;sound.se("Memo_Open");}
   return true;
  }
 }else{
  if(received&&in.hit(Ok)){close();return true;}
  if(!received&&(in.hit(Square)||in.tap(723,450,154,43))){
   page=page>=10?0:10;sound.se("SwitchTab");return true;
  }
  int dx=in.horizontal(),dy=in.vertical();
  if(dx)page=page>=10?10+cycle(page-10,dx,2):cycle(page,dx,10);
  else if(dy)page=page<3?page+3:page>=10?page-2:min(2,page-3);
  bool open=received?in.hit(Square):in.hit(Ok);
  for(int id=1;id<=(page>=10?12:10);++id){
   float x,y;cardSlot(id,x,y);
   if(inside(in,x,y,tips::trickDX,tips::trickH+10)){page=id-1;open=true;break;}
  }
  if(received&&soulId==Dareka&&page<3)sel=page;
  if(open){
   if(!trickUnlocked(page+1))sound.se("Error");
   else{bookDetail=page;sound.se("OpenInfoPanel");}
   return true;
  }
 }
 if(page!=old)sound.se("FocusButton",70);
 return true;
}
}
