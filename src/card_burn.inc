// WB_CardBurnFX. Reuse the authored card and T_FireNoise on a small
// scratch surface. No new file opens or GPU reads during the animation.
void Art::Sprite::keepCard(u32 id,const Bytes& rgba){
 if(t.w!=cardW||t.h!=cardH||id==tag("cardback")||rgba.size()!=cardW*cardH*4u)return;
 card.resize(cardW*cardH);
 memcpy(card.data(),rgba.data(),rgba.size());
}
// WB_MainGame_SkillCard uses half linear light for RequiredAlcohol
// (reason 3) and one fifth for other denials. Original prints, card backs,
// discards and burn surfaces stay independent. The tables are the rounded
// sRGB encodings of linear(sRGB[x]) * {0.5, 0.2}; alpha never changes.
Tex* Art::dimCard(u32 id,bool needsDrink){
 const u32 key=imageKey(id,needsDrink?10:11);
 auto hit=images.find(key);
 if(hit!=images.end()){hit->second.last=frame;return &hit->second.t;}
 if(!get(id))return nullptr;
 auto source=images.find(imageKey(id,actorStage(id,grade)));
 if(source==images.end()||source->second.card.size()!=cardW*cardH)return nullptr;
 static constexpr u8 light[2][256]={
  {
   0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,9,9,10,11,11,12,13,14,14,15,16,17,17,18,19,20,
   20,21,22,23,23,24,25,26,26,27,28,29,29,30,31,32,32,33,34,35,35,36,37,38,38,39,40,41,41,42,43,44,
   44,45,46,47,47,48,49,50,50,51,52,53,53,54,55,56,56,57,58,59,59,60,61,62,62,63,64,65,65,66,67,68,
   68,69,70,71,71,72,73,74,74,75,76,77,77,78,79,80,80,81,82,83,83,84,85,86,86,87,88,89,89,90,91,92,
   92,93,94,95,95,96,97,98,98,99,100,101,101,102,103,104,104,105,106,107,107,108,109,110,110,111,112,113,113,114,115,116,
   116,117,118,119,119,120,121,122,122,123,124,125,125,126,127,128,128,129,130,131,131,132,133,134,134,135,136,137,137,138,139,140,
   140,141,142,143,143,144,145,146,146,147,148,149,149,150,151,152,152,153,154,155,155,156,157,158,158,159,160,161,161,162,163,164,
   164,165,166,167,167,168,169,170,170,171,172,173,173,174,175,176,176,177,178,179,179,180,181,182,182,183,184,185,185,186,187,188
  },
  {
   0,0,0,1,1,1,1,1,2,2,2,2,2,3,3,3,3,4,4,4,5,5,5,6,6,6,7,7,8,8,9,9,
   10,10,11,11,12,12,13,13,14,14,15,15,16,16,17,17,18,18,19,19,20,20,21,21,22,22,23,23,24,24,25,25,
   26,26,27,27,28,28,29,29,30,30,31,32,32,33,33,34,34,35,35,36,36,37,37,38,38,39,39,40,40,41,41,42,
   42,43,43,44,44,45,45,46,46,47,47,48,48,49,49,50,50,51,51,52,52,53,53,54,55,55,56,56,57,57,58,58,
   59,59,60,60,61,61,62,62,63,63,64,64,65,65,66,66,67,67,68,68,69,69,70,70,71,71,72,72,73,73,74,74,
   75,75,76,77,77,78,78,79,79,80,80,81,81,82,82,83,83,84,84,85,85,86,86,87,87,88,88,89,89,90,90,91,
   91,92,92,93,93,94,94,95,95,96,96,97,97,98,98,99,100,100,101,101,102,102,103,103,104,104,105,105,106,106,107,107,
   108,108,109,109,110,110,111,111,112,112,113,113,114,114,115,115,116,116,117,117,118,118,119,119,120,120,121,122,122,123,123,124
  }
 };
 const auto& src=source->second.card;
 const u8* map=light[needsDrink?0:1];
 Tex t;
 if(!gpu::create(t,cardW,cardH))return nullptr;
 burnPixels.resize(src.size());
 for(size_t i=0;i<src.size();++i){
  u32 c=src[i];
  burnPixels[i]=rgb(map[c&255],map[(c>>8)&255],map[(c>>16)&255],c>>24);
 }
 gpu::upload(t,reinterpret_cast<const u8*>(burnPixels.data()),cardW,cardH);
#ifndef __vita__
 t.sourceID=id;t.kind='A';
#endif
 // Share the normal sprite budget and eviction policy. No readback and
 // no writes to an existing texture, even when two states meet in a frame.
 Sprite& copy=images[key];copy.t=t;copy.last=frame;
 bytes+=cardW*cardH*4u;peak=max(peak,bytes);
 return &copy.t;
}
void Art::prepareFire(const u8* noise){
 // Approximate travel times of the broad fronts in the reference take,
 // in 30 Hz ticks. The fine break-up and tongues use the four channels
 // of the game's noise map. The edge travels inward, leaving islands.
 constexpr float fronts[][9]={
  {8,11,12,11,10,6,8,4,5},{9,12,5,13,15,9,11,6,6},
  {6,13,15,16,15,8,4,3,5},{6,12,11,14,16,10,5,1,1},
  {6,12,12,14,16,13,7,5,2},{8,10,12,14,14,11,7,4,4},
  {5,9,12,13,12,10,7,6,3},{4,8,9,10,8,7,6,5,2},{2,4,5,6,6,5,4,3,1}
 };
 burnField.resize(burnW*burnH*2);
 for(int y=0;y<burnH;y++)for(int x=0;x<burnW;x++){
  int cx=x-(burnW-cardW)/2,cy=y-(burnH-cardH)/2;
  float u=sat((cx+.5f)/cardW)*8,v=sat((cy+.5f)/cardH)*8;
  int i=min(7,int(u)),j=min(7,int(v));
  float a=mix(fronts[j][i],fronts[j][i+1],u-i);
  float b=mix(fronts[j+1][i],fronts[j+1][i+1],u-i);
  int outside=max(max(-cx,cx-cardW+1),max(-cy,cy-cardH+1));
  auto* n=noise+4*((((y*3/4)+17)&255)*256+((x+44)&255));
  int k=(y*burnW+x)*2;
  const int detail=noise[4*(((y*4)&255)*256+((x*5+32)&255))+2];
  float jag=(n[0]-127)*.064f+(n[1]-127)*.036f+(detail-127)*.054f;
  burnField[k]=u8(clamp(int(13.f*mix(a,b,v-j)+jag)-max(0,outside),2,220));
  int plume=clamp(244+(n[2]-127)/2+(n[3]-127)/3,0,255);
  if(outside>0){
   int fringe=cy<0?clamp(7+int(n[3])/40,7,11):4;
   plume=plume*max(0,fringe-outside)/fringe;
  }
  burnField[k+1]=u8(plume);
 }
}
Tex* Art::burnCard(u32 id,float progress){
 if(burnField.empty()||!get(id))return nullptr;
 const auto it=images.find(imageKey(id,actorStage(id,grade)));
 if(it==images.end()||it->second.card.empty())return nullptr;
 const auto& src=it->second.card;
 const u32 generation=it->second.t.generation;
 const int tick=clamp(int(progress*19.5f+.5f),0,20);
 BurnTarget* target=nullptr;
 for(auto& slot:burnTargets){
  if(slot.generation==generation&&slot.tick==tick){slot.frame=frame;return &slot.t;}
  if(!target&&slot.frame!=frame)target=&slot;
 }
 if(!target){
  Tex t;if(!gpu::create(t,burnW,burnH))return nullptr;
  burnTargets.push_back({t});
  target=&burnTargets.back();
  bytes+=burnW*burnH*4u;peak=max(peak,bytes);
 }
 // Never overwrite another card's slot in this frame. The previous
 // scene has retired at finish(), including when a phase was skipped.
 target->frame=frame;target->generation=generation;target->tick=tick;
 burnPixels.resize(burnW*burnH);
 const int edge=tick*13;
 for(int y=0;y<burnH;y++){
  int sy=y-(burnH-cardH)/2;
  for(int x=0;x<burnW;x++){
   const int k=y*burnW+x;
   const int d=burnField[2*k]-edge;
   if(d<=-19){burnPixels[k]=0;continue;}
   int sx=x-(burnW-cardW)/2;
   u32 card=unsigned(sx)<unsigned(cardW)&&unsigned(sy)<unsigned(cardH)?src[sy*cardW+sx]:0u;
   if(d>8||!tick){burnPixels[k]=card;continue;}
   int intensity=burnField[2*k+1];
   if(d>4){
    int r=int(card&255),g=int((card>>8)&255),b=int((card>>16)&255);
    burnPixels[k]=rgb((r*(d-4)+98*(8-d))/4,(g*(d-4)+23*(8-d))/4,(b*(d-4)+6*(8-d))/4,int(card>>24));
   }else{
    int heat=clamp(255-abs(d+2)*19,0,255);
    int alpha=d>=-5?intensity:(d+19)*intensity/14;
    burnPixels[k]=rgb(164+heat*91/255,32+heat*130/255,6+heat*63/255,alpha);
   }
  }
 }
 gpu::upload(target->t,reinterpret_cast<const u8*>(burnPixels.data()),burnW,burnH);
 return &target->t;
}
