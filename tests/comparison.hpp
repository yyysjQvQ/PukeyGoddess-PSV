#pragma once
#include "game.hpp"
#ifdef __vita__
#include <vitasdk.h>
#endif
namespace pg {
// Private QA take. One seed for the entire three-turn match excerpt.
// From the first offer to the third deal, only input changes at 30 Hz.
// No game footage, sprites from the capture, or recorded audio is loaded.
struct Comparison {
 Game&g; FILE*pcm=nullptr;
 int frame=0,problems=0,phaseChanges=0;
 string dest{};bool dry=false;
 void expect(bool val,const char* why){if(!val){log("TAKE FAIL %d %s",frame,why);++problems;}}
 void tick(int src,u32 key=0,bool capture=true){
  Phase previous=g.phase;
  Input in;in.held=in.pressed=key;
  if(src==565||src==597||src==629||src==636||src==895){in.tx=539;in.ty=225;}
  if(src==1114){in.tx=817;in.ty=262;}
  if(src==1158){in.tx=822;in.ty=498;}
  if(src==722){in.tx=878;in.ty=264;}
  if(src==799){in.tx=198;in.ty=205;}
  if(src==1755){in.tx=697;in.ty=371;}
  if(src==1782){in.tx=480;in.ty=366;}
  // Point at or leave individual bottles. The short passes use one
  // touch sample, and are deliberately allowed to reverse a moving board.
  switch(src){
   case 1822:case 1823:case 1911:case 1912:case 2941:case 2964:
    in.tx=421;in.ty=220;break;
   case 1795:case 1829:case 1835:case 1910:
   case 2919:case 2928:case 2940:case 2953:case 2963:case 2971:case 2972:
    in.tx=480;in.ty=220;break;
   case 710:case 1805:case 1806:case 1821:case 1830:case 1840:case 1841:case 1886:case 1897:case 2955:
    in.tx=539;in.ty=220;break;
  }
  if(src==845){in.tx=539;in.ty=225;}
  if(src==907){in.tx=539;in.ty=225;}
  if(src==850){in.tx=422;in.ty=225;}
  if(src==2091){in.tx=461;in.ty=381;}
  if(src==2216){in.tx=405;in.ty=391;}
  g.step(in,1.f/30);
  if(g.phase!=previous){
   ++phaseChanges;
   log("Step %d @ %.3f phase %d -> %d, totals %d %d",frame,src/30.,int(previous),int(g.phase),g.d.femme,g.d.player);
  }
  int16_t samples[3200];
  if(capture){
   g.render();string name=dest+fmt("/shot%04d.ppm",frame);
#ifdef __vita__
   gpu::present();
#ifdef PGST_TAKE_SAMPLES
   // Keep the entire timed path and PCM while avoiding 4.7 GB of PPM
   // output. These frame numbers also drive the RGB and button checks.
   static constexpr int selected[]={
    555,564,568,574,577,690,720,735,758,825,874,885,900,930,939,
    940,942,945,946,947,948,949,950,951,960,965,975,979,980,981,
    982,983,984,985,986,987,988,989,990,991,992,993,994,995,996,
    997,999,1027,1050,1080,1140,1186,1215,1230,1245,1260,1265,1275,1290,1306,
    1320,1342,1343,1344,1345,1346,1347,1348,1349,1350,1351,1352,1353,1354,1355,
    1356,1357,1358,1359,1360,1361,1362,1363,1364,1365,1366,1367,1368,1369,1370,
    1371,1380,1425,1440,1485,1500,1515,1530,1540,1560,1561,1575,1620,1640,1650,
    1655,1680,1710,1725,1740,1770,1815,1834,1930,1950,1995,2024,2025,2026,2027,
    2028,2029,2035,2036,2037,2038,2040,2045,2059,2060,2061,2062,2063,2064,2065,
    2066,2067,2068,2069,2070,2071,2072,2073,2074,2075,2085,2093,2118,2145,2175,
    2182,2205,2215,2219,2247,2250,2295,2310,2370,2380,2385,2391,2430,2490,2520,
    2565,2610,2670,2775,2790,2800,2835,2865,2970,3013,3014,3015,3016,3017,3018,
    3024,3025,3026,3027,3034,3048,3049,3050,3051,3052,3053,3054,3055,3056,3057,
    3058,3059,3060,3061,3062,3063,3064,3075,3090,3165,3300,3420,3480,3510,3540,
   };
   if(std::binary_search(std::begin(selected),std::end(selected),src))
#endif
   gpu::capture(name.c_str());
   if(src==1230||src==2118||src==2247||src==2430){
    // PC has no Vita key caps. Keep the primary take as the player
    // sees it, then draw the same state again with key hints hidden.
    // No new input, simulation tick, audio sample or movie frame.
    bool shown=g.keyHints;expect(shown,"key hints on for comparison");
    g.keyHints=false;g.render();gpu::present();
    gpu::capture((dest+fmt("/plain/shot%04d.ppm",frame)).c_str());
    g.keyHints=shown;
   }
#else
   if(!dry)gpu::capture(name.c_str());
   gpu::present();
#endif
  }
  g.sound.mix(samples,1024);g.sound.mix(samples+2048,576);
  if(capture){
   if(!dry)expect(fwrite(samples,sizeof(int16_t),3200,pcm)==3200,"write pcm");
   frame++;
  }
  const auto wanted=src>=722&&src<763?Layer::Inspect:src>=799&&src<827?Layer::Guide:
                    src>=1114&&src<1158?Layer::Status:src>=1755&&src<1782?Layer::Guide:Layer::None;
  expect(g.running&&g.screen==Screen::Battle&&g.layer==wanted,"live interactive battle");
 }
 int run(bool checkOnly=false){
  dry=checkOnly;
  using P=Phase;
#ifdef __vita__
#ifdef PGST_TAKE_SAMPLES
  dest=string(userdir)+"samples";
#else
  dest=string(userdir)+"comparison";
#endif
  sceIoMkdir(dest.c_str(),0777);
  sceIoMkdir((dest+"/plain").c_str(),0777);
#else
  dest="build/pairs";
#endif
  if(!dry){pcm=fopen((dest+"/audio.pcm").c_str(),"wb");if(!pcm)return 15;}
  if(!g.p.world.data)expect(g.p.world.load(),"scene");
  g.layer=Layer::None;g.live=Record{};g.opts.speed=2;g.opts.animation=1;g.opts.effects=1;
  g.profile.seenHelp=15;g.profile.hasIntro=1;g.profile.coins=216;g.run.firstWin=1;
  g.run.hard=1;g.profile.level=6;g.profile.xp=30;g.run.candles=g.profile.stats().lives;
  g.opts.autoText=0;g.beginDuel();g.tipTime=g.saveInd=g.menuVoiceTime=0;
  auto&d=g.d;
  g.pt=g.phaseLen-20.f/30;g.t=g.pt;g.transition=max(0.f,g.transition-g.t);g.time=.3f;g.stageTime=16.f/30;
  g.rackBalance=g.profile.coins;
  // This real voice seed starts with the player's exact question, then
  // passes through rejection, confirmation, trick, choice and toast.
  g.decor.value=181295411;g.rackRandom.value=11956658;
  g.rng.value=17416691; // One seed, no state changes throughout all three rounds.
  log("Clip %d source=%d duration=%d",frame,540,3030);
  for(int n=540;n<3570&&!problems;n++){
   u32 key=0;
   switch(n){
    case 560:case 649:case 672:case 695:case 866:key=Left;break;
    case 580:case 598:case 630:case 711:case 846:case 853:key=Back;break;
    case 654:case 764:key=Right;break;
    case 749:key=Down;break;
    case 763:case 827:key=Ok;break;
    case 871:key=Square;break;
    case 902:key=Left;break;
    case 905:key=Right;break;
    case 914:key=Right;break;
    case 916:key=Ok;break;
    case 937:key=Down;break; // 31.23, third bottle during confirmation
    case 1033:case 1039:case 1074:case 1089:key=Down;break;
    case 1174:key=Ok;break;
    case 1240:case 1256:key=Right;break;
    case 1259:key=Ok;break;
    case 820:key=Right;break; // button focus on the wallet prompt
    case 1918:key=Left;break;
    case 1935:key=Ok;break;
    case 1959:key=Left;break;
    case 1979:key=Right;break;
    case 1994:key=Ok;break;
    case 2076:key=Right;break;
    case 2122:key=Ok;break;  // middle check
    case 2154:key=Ok;break;  // skip
    case 2200:case 2211:key=Down;break;
    case 2250:key=Ok;break;  // right check
    case 2421:key=Right;break;
    case 2438:key=Ok;break;
    case 2853:key=Ok;break; // close the revealed Double Drink card
    case 2975:key=Right;break;
    case 2983:key=Ok;break;
    case 3064:key=Down;break;
    case 3088:key=Ok;break;
    case 3130:key=Ok;break;
   }
   tick(n,key);
   if(n==558)expect(g.phase==P::Start&&g.d.count==1&&g.profile.coins==216,"first table");
   if(n==559)expect(g.phase==P::Bottle&&d.base==11&&d.bonus==16&&g.saying==g.get("BATTLE_BOTTLE_PHASE000_040"),"initial live 5 5 1 offer");
   if(n==565||n==571||n==577||n==581)expect(g.rackLift(2)<.1f,"bottle lands even during a continued hover");
   if(n==568||n==574)expect(g.rackLift(2)>18.9f&&g.rackLift(2)<19.2f,"independent bottle motion on focus");
   if(n==600)expect(g.bottleFocus<0&&g.rackLift(2)>18.9f,"finish bounce after leaving a bottle");
   if(n==572||n==644)expect(g.bottleFocus==2&&g.boardFlip>=.933f&&g.profile.coins==216,"read light bottle");
   if(n==600||n==631||n==847)expect(g.bottleFocus<0&&g.boardFlip>0&&g.profile.coins==216,"brief hover still follows the other half turn");
   if(n==676||n==700)expect(g.bottleFocus==(n==676?1:0)&&g.boardIndex==g.bottleFocus,"compare heavier bottles");
   if(n==720||n==1815)expect(g.bottleFocus<0&&g.rackLift(2)>13,"crossing the right bottle on the way out still triggers its bounce");
   if(n==744)expect(g.inspectFrame==1&&!g.inspectBack&&g.inspectRaise==1&&g.row==0,"read first check card");
   if(n==759)expect(g.inspectBack&&g.inspectRaise==0&&d.count==1,"focus Return without spending card");
   if(n==780)expect(g.inspectFrame==0&&d.count==1&&g.sel==1&&g.profile.coins==216,"inspect exit");
   if(n==811)expect(g.sub==99&&g.page==3&&g.profile.coins==216,"wallet help");
   if(n==868)expect(g.rackFocus[0]>.25f&&g.rackFocus[0]<.28f,"left hand rises on its focus track");
   if(n==868)expect(g.sel==0&&g.d.changes==0&&g.profile.coins==216&&d.bonus==16,"old offer preserved");
   if(n==871||n==872)expect(g.rackOld()&&g.rackPrice()==0&&g.profile.coins==216,"old bottles and actual price before detaching");
   if(n==873||n==874||n==886)expect(g.bareRack()&&g.rackPrice()==10&&g.profile.coins==216,"empty rack and next fee, no charge");
   if(n==893)expect(!g.bareRack()&&g.rackPrice()==10&&g.profile.coins==216,"new bottles and next price");
   if(n==895)expect(g.bottleFocus==2&&g.boardFlip>0,"front screen bottle hover");
   if(n==901)expect(g.phase==P::Bottle&&g.bottleFocus==2&&g.boardFlip>.90f&&g.profile.coins==216&&d.changes==1,"free reroll and third bottle on back");
   if(n==902)expect(g.bottleFocus==1&&g.boardFlip<.2f,"new hover starts another turn");
   if(n==905)expect(g.bottleFocus==2&&g.boardFlip>0&&g.boardFlip<.15f,"switching back to the third bottle starts on the front");
   if(n==907)expect(g.bottleFocus<0&&g.boardFlip>.7f&&g.profile.coins==216&&g.sel==1,"release keeps offer and safe confirmation");
   if(n==938)expect(g.phase==P::BottlePick&&g.profile.coins==226&&d.bonus==10,"confirm +10");
   if(n==916)expect(g.rackFocus[1]>.25f&&g.rackFocus[1]<.28f,"accept without jumping to top of focus travel");
   if(n==941)expect(g.confirmingBottle()&&g.bottleFocus==2&&g.boardFlip>.59f&&g.boardFlip<.61f&&g.profile.coins==226,"read committed bottle without buying again");
   if(n==942)expect(g.confirmingBottle()&&g.bareRack()&&g.bottleFocus==-1&&g.boardFlip>.3f,"return board automatically as the bottle leaves");
   if(n==943)expect(g.confirmingBottle()&&g.boardFlip>.76f,"visible back after the rack detaches");
   if(n==945)expect(g.boardFlip>.54f&&g.boardFlip<.64f,"forward half-turn reaches edge at 31.50");
   if(n==948)expect(g.confirmingBottle()&&fabsf(180.f*ease(g.boardFlip)-16.f)<4.f,"forward projection at 31.60");
   if(n==949)expect(g.phase==P::Shuffle&&g.boardFlip==0&&g.profile.coins==226&&d.coins==10,"restore live score with no duplicate payment");
   if(n==972)expect(g.phase==P::Shuffle&&d.cups[0].kind==2&&d.cups[2].kind==1,"shuffled rack");
   if(n==996||n==2074||n==3063)expect(g.phase==P::Hand&&g.firstHand,"hand starts before the last glass settles");
   if(n==876)expect(g.battleEnd()>0&&g.battleEnd()<g.saying.size(),"partial cancellation caption");
   if(n==1030)expect(g.phase==P::Hand&&d.count==1&&g.saying==g.get("BATTLE_D-TRICK_PHASE000_010"),"trick voice");
   if(n==1037||n==1083||n==1171)expect(g.duelReady&&g.d.count==1,"highlight Duel without using card");
   if(n==1041||n==1097)expect(!g.duelReady&&g.d.count==1,"return to hand");
   if(n==1040)expect(g.duelRaise>.6f&&g.duelRaise<.9f,"card starts rising on returning from duel");
   if(n==1050)expect(g.duelRaise==0&&!g.duelReady,"hand active again");
   if(n==1158)expect(g.duelReady&&g.duelRaise==0&&g.phase==P::Hand&&d.count==1&&g.seatTilt()<.22f,"return touch highlights Duel without committing or using a card");
   if(n==1132)expect(g.seeTable()&&!g.duelReady,"unobstructed table");
   if(n==1192)expect(g.phase==P::Glass&&g.duelLead>0&&g.pt<g.duelLead,"right hand gesture");
   if(n==1240)expect(g.phase==P::Glass&&g.glass==2&&g.saying==g.get("BATTLE_B-CHOICE_PHASE000_000"),"inspect right before choice");
   if(n==1256)expect(g.glass==0,"left before choice");
   if(n==1260||n==1266||n==1270)expect(g.picking()&&g.glass==0&&g.pickupBlend()==0&&d.cups[0].side==1,"player glass squash before pickup");
   if(n==1271)expect(!g.picking()&&g.phase==P::Reveal&&d.cups[2].side==2,"Femme picks right glass");
   if(n==1305)expect(g.opponentPickupTime()>=.10f&&g.opponentPickupTime()<.18f,"opponent glass squash");
   if(n==1380)expect(g.phase==P::Cheers&&g.saying==g.get("BATTLE_CHEERS_PHASE000_040"),"cheers voice");
   if(n==1425||n==1440)expect(g.phase==P::Drink&&g.sipActive(),"strong drink lens and warm tail");
   if(n==1467)expect(g.phase==P::Drink&&!g.sipActive(),"clear view after sip");
   if(n==1560)expect(g.scoreGlass()==Game::SpareGlass::None,"no marker after the right glass was taken");
   if(n==1560)expect(g.phase==P::Judge&&g.visualF==1&&g.visualP==0,"early left score");
   if(n==1620)expect(g.phase==P::Judge&&d.player==5&&d.femme==1&&g.visualP==5&&d.drinks==1,"first reading");
   if(n==1680)expect(g.phase==P::DrawCards&&d.count==2&&d.cards[1].id==Check,"second card");
   if(n==1751)expect(g.saying==g.get("BATTLE_BOTTLE_PHASE000_020"),"second offer dialogue");
   if(n==1781)expect(!g.sound.paused.load()&&g.speakLength-g.speakTime>1.1f,"offer voice plays behind question");
   if(n==1781)expect(g.layer==Layer::Guide&&g.pt>=.79f&&g.touchBattle&&!d.changes&&d.count==2,"hands and counter finish appearing behind help");
   if(n==1782)expect(g.layer==Layer::None&&g.touchBattle&&g.profile.coins==226,"tap without choosing a hand");
   if(n==1830)expect(g.bottleFocus==2&&g.boardFlip<.14f,"a new bottle restarts the flip during rotation");
   if(n==1834)expect(g.bottleFocus==2&&g.boardFlip>.63f&&g.boardFlip<.69f,"alcohol name on the turning board");
   if(n==1919)expect(!g.touchBattle&&g.sel==0&&g.bottleFocus<0,"physical focus returns after a touch");
   if(n==1764)expect(d.turn==2&&d.base==11&&g.profile.coins==226&&d.changeCost()==0,"second turn free change");
   if(n==1967)expect(g.phase==P::Bottle&&d.base==11&&d.bottles[0]==2&&d.bottles[1]==2&&d.bottles[2]==1&&d.changeCost()==10&&g.profile.coins==226,"same 5/5/1 after one free change");
   if(n==2060)expect(d.cups[0].kind==2&&d.cups[1].kind==1&&d.cups[2].kind==2&&g.profile.coins==242,"second rack +16");
   if(n==2093)expect(g.leavingHand()&&g.pt<g.cardExit&&d.count==2,"card and hand leave together");
   if(n==2098)expect(g.leavingHand()&&g.pt>g.cardExit&&d.count==2,"wait for the target camera");
   if(n==2110)expect(g.phase==P::Target&&g.touchBattle&&g.glass==1&&g.usedAt==1&&d.count==2,"inspect the centre glass");
   if(n==2153)expect(g.phase==P::Skill&&!d.cups[1].known&&d.count==2,"no early card reveal");
   if(n==2154)expect(g.phase==P::SkillEffect&&d.cups[1].known&&d.count==1,"skip still plays effect and spends one card");
   if(n==2170||n==2385)expect(g.saying==g.get("BATTLE_TRICK_CHECK_000"),"original lighter line");
   if(n==2205)expect(g.phase==P::Hand&&g.firstHand&&g.returningHand&&g.duelReady&&g.seatTilt()>.25f&&g.seatTilt()<.48f&&d.count==1,"smooth return to the remaining hand");
   if(n==2213)expect(g.phase==P::Hand&&!g.duelReady&&g.duelRaise>0,"lift the remaining card");
   if(n==2237)expect(g.phase==P::Target&&g.touchBattle&&g.glass==2&&d.cups[1].known&&!d.cups[2].known,"inspect right after middle");
   if(n==2253)expect(g.closingTarget()&&d.count==1&&!d.cups[2].known,"no early card or knowledge");
   if(n==2295)expect(g.phase==P::Skill&&g.p.overlay.index==25,"lighter 25");
   if(n==2359)expect(g.phase==P::SkillEffect,"flame on cut");
   if(n==2385)expect(g.phase==P::SkillEffect&&d.cups[2].known,"flame");
   if(n==2408)expect(g.saying==g.get("BATTLE_B-CHOICE_PHASE000_030"),"second turn glass invitation");
   if(n==3118)expect(g.saying==g.get("BATTLE_B-CHOICE_PHASE000_040"),"third invitation interrupts the idle line");
   if(n==2410)expect(g.phase==P::Glass&&d.count==0,"check restored choice");
   if(n==2446)expect(g.picking()&&g.glass==0&&d.cups[1].side==2,"keep middle for Femme");
   if(n==2730||n==2765)expect(g.scoreGlass()==Game::SpareGlass::Known&&d.cups[2].power==5,"previously checked right glass retains its value");
   if(n==2775)expect(g.scoreGlass()==Game::SpareGlass::None,"cleared right glass after the long count");
   if(n==2790)expect(g.phase==P::Judge&&d.femme==2&&d.player==10&&d.drinks==2,"second reading");
   if(n==2855)expect(g.spareGlass==Game::SpareGlass::None,"no stale right label after next deal");
   if(n==2855)expect(g.phase==P::DrawCards&&d.count==1&&g.dealExit()>.02f,"short close preserves the dealt card");
   if(n==2864)expect(g.phase==P::Start&&d.count==1&&d.turn==3,"exit after second card returns to idle");
   if(n==2945)expect(g.phase==P::Bottle&&d.turn==3&&d.bottles[0]==2&&d.bottles[1]==1&&d.bottles[2]==1&&d.count==1&&d.cards[0].id==DoubleDrink,"third round 5/1/1 with double drink");
   if(n==3069)expect(g.phase==P::Hand&&g.duelReady&&g.seatTilt()<.55f&&g.duelRaise>.4f,"change focus while the camera is moving");
   if(n==3120)expect(g.phase==P::Glass&&g.glass==1&&d.cups[2].kind==2&&g.profile.coins==252,"select the centre glass without using the card");
   if(n==3134)expect(g.picking()&&d.cups[0].side==2&&d.cups[1].side==1&&!d.cups[2].side,"Femme chooses left, leaving strong right glass");
   if(n==3420||n==3440)expect(g.scoreGlass()==Game::SpareGlass::Unknown&&d.cups[2].known,"unseen glass keeps the question mark through judgment");
   if(n==3450)expect(g.scoreGlass()==Game::SpareGlass::None,"cleared question mark after the short count");
   if(n==3479)expect(g.phase==P::Judge&&d.femme==3&&d.player==11&&d.drinks==3,"third reading");
   if(n==3550)expect(g.phase==P::DrawCards&&d.count==2&&d.cards[0].id==DoubleDrink&&d.cards[1].id==Check,"third deal");
  }
  if(pcm)fclose(pcm);
  log("Timed comparison: %d frames, %d automatic/input transitions, %d failures",frame,phaseChanges,problems);
  return problems||frame!=3030||g.words.misses||g.p.art.missing||g.sound.misses?13:0;
 }
};
}
