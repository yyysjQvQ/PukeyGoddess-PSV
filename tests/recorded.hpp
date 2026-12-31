// Deterministic reference positions from the user's gameplay capture.
// Only inputs, text keys, states and times are used, never film pixels.
inline void Rig::recorded(){
 using P=Phase;
 if(!g.p.world.data)check(g.p.world.load(),"recorded scene");
 // PC wallet limits, the shared counter timer, and sign changes during
 // the same visual effect. These use the actual display path.
 for(int diff:{0,1,10,16,24,25,26,50,54,99,100,173,999})for(int sign:{-1,1}){
  int from=sign>0?0:999,to=from+sign*diff,prior=from;
  for(int n=-1;n<=64;n++){
   auto frame=Game::coinDisplay(from,to,n/60.f);
   check((frame.amount-prior)*sign>=0&&(to-frame.amount)*sign>=0,"wallet moves toward target");
   check(frame.scale>=1.f&&frame.scale<=1.201f&&frame.dy>=-2.51f&&frame.dy<=0,"coin update animation");
   if(n>=30)check(frame.amount==to,"timer has reached the goal by 25 ticks");
   prior=frame.amount;
  }
 }
 check(Game::coinDisplay(945,999,.02f).amount==948&&Game::coinDisplay(945,999,.36f).amount==999,"actual capped bonus");
 check(Game::coinDisplay(745,645,.44f).amount==657,"paid skill counter");
 check(Game::coinDisplay(226,242,.16f).amount==234,"second deal award");
 g.layer=Layer::None;g.live=Record{};g.opts.speed=3;g.opts.animation=1;g.opts.effects=1;
 g.profile.seenHelp=7;g.profile.hasIntro=1;g.profile.coins=216;g.run.firstWin=1;
 g.run.hard=1;g.profile.level=6;g.profile.xp=30;g.run.candles=g.profile.stats().lives;
 g.opts.autoText=0;g.beginDuel();g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 g.t=g.time=g.stageTime=3.25f;g.focusTime=.31f;
 auto& d=g.d;g.hand=0;
 check(d.cap==20&&d.fcap==9&&d.count==1&&d.cards[0].id==Check&&d.handMax==4&&
       g.profile.need(true)==64&&g.run.candles==2,"recorded level-six stats");
 auto line=[&](const char* key,float seconds=.48f){
  g.sound.hush();g.sound.curve.clear();
  if(*key){
   // Use a real envelope sample and hold it while the frame is read back.
   Bytes curve;
   bool found=g.sound.curves.bytes(tag(key),curve)&&!curve.empty();
   check(found,"recorded voice envelope");
   if(found)g.sound.curve.assign(2048,curve[min(int(curve.size()-1),int(seconds*46.875f))]);
  }
  g.saying=*key?g.get(key):"";g.speakTime=g.speakLength=*key?2.3f:0;
 };
 auto frame=[&](P phase,float at,float tilt,const char* key=nullptr){
  g.setPhase(phase);g.pt=at;g.camTilt=tilt;g.focusTime=.4f;
  if(key)render(key);
 };
 auto offer=[&](int a,int b,int c){
  d.bottles[0]=a;d.bottles[1]=b;d.bottles[2]=c;d.tallyBottles();
 };
 g.sel=0;offer(2,2,1);line("BATTLE_BOTTLE_PHASE000_040");
 // This test jumps straight to an open rack, bypassing its normal entry.
 // Submit the same pose once before comparing hints. On Vita the first
 // render also uploads the table and bottle textures. Do not advance time.
 frame(P::Bottle,3.15f,0);
 render();
 render("ref-bottles");
 check(g.keyHints&&g.padAtlas.handle&&g.padIndex(Ok)==1&&g.padIndex(Back)==0,"default key shapes");
 g.keyHints=false;render("pad-bottle-off");g.keyHints=true;
 g.sel=1;render("pad-bottle-on");g.sel=0;
 g.instructions(1);g.sub=99;g.lt=.3f;render("ref-help");g.layer=Layer::None;g.sub=0;
 g.overlay(Layer::Inspect);
 g.inspectAge=.54f;g.inspectFrame=g.inspectRaise=1;
 render("ref-inspect");g.keyHints=false;render("pad-inspect-off");g.keyHints=true;
 g.layer=Layer::None;g.inspectFrame=0;
 g.overlay(Layer::Pause);render("ref-pause");g.layer=Layer::None;
 check(d.base==11&&d.same==2&&d.bonus==16,"5+5+1 pays 16");
 memcpy(g.priorRack,d.bottles,sizeof(g.priorRack));g.priorBudget=d.budget;
 offer(2,1,1);d.changes=1;
 line("BATTLE_B-CANCEL_PHASE000_020");g.setPhase(P::BottlePick,g.rackChange);g.pt=.38f;render("ref-lift");
 frame(P::Bottle,.08f,0);
 g.boardFlip=1;g.boardIndex=g.bottleFocus=2;
 line("BATTLE_B-CANCEL_PHASE000_020");render("ref-back");
 check(g.p.world.boardVertices&&g.p.world.boardIndices,"mounted PC score board");
 g.boardFlip=4.f/15.f;render("ref-board-start");
 g.boardFlip=7.f/15.f;render("ref-board-edge");
 g.boardFlip=.6f;render("ref-board-name");
 g.bottleFocus=-1;g.boardFlip=.6f;render("ref-board-return");
 g.boardFlip=1.f/3.f;render("ref-board-number");
 check(d.base==7&&d.same==2&&d.bonus==10&&d.changeCost()==10,"5+1+1 pays 10");
 g.sel=1;g.rackBalance=g.profile.coins;line("");
 d.shuffle(g.profile,g.rng);check(g.profile.coins==226,"credited once");
 g.setPhase(P::BottlePick,g.rackKeep);g.pt=.10f;render("ref-confirm");
 g.pt=.49f;render("ref-snap");
 d.cups[0]={1,1,0,0,1};d.cups[1]={1,1,0,0,1};d.cups[2]={2,5,0,0,1};
 g.sel=1;g.actorFace=1;g.glass=0;
 line("BATTLE_D-TRICK_PHASE000_010");
 frame(P::Hand,1.3f,1,"ref-hand");
 {
  // Compare the same Check before and after the alcohol threshold, the
  // two-line Double Drink description, trick tax and passive panel.
  const Duel before=d;const int prevRank=g.run.soul[Dareka];
  d.count=1;d.player=5;g.hand=0;
  render("ref-hand-enabled");
  d.cards[0]={DoubleDrink,1,0,0};render("ref-hand-double");
  d.player=26;d.cap=94;g.run.soul[Dareka]=2;d.tax=trickTax;d.rules[0]=Tax;
  check(d.status(g.profile,g.run,0)==Usable&&d.levelFor(g.run,d.cards[0])==3,"taxed two-cup Lv3");
  render("ref-hand-tax");
  d.tax=0;d.rules[0]=NoRule;d.cards[0]={Liver,2,2,0};
  render("ref-hand-passive");
  d=before;g.run.soul[Dareka]=prevRank;
  check(d.player==0&&d.cards[0].id==Check&&g.profile.coins==226,"reading cards does not pay tax");
 }

 g.used=Check;g.usedLv=1;g.usedAt=0;g.target=-1;
 frame(P::Target,.11f,1,"ref-vanish");g.pt=g.targetCut;render("ref-target-fade");
 frame(P::Hand,1.3f,1);
 g.overlay(Layer::Status);g.lt=.65f;render("ref-peek");g.layer=Layer::None;
 line("BATTLE_B-CHOICE_PHASE000_000",1.98f);
 frame(P::Glass,1.5f,0);g.focusTime=.02f;render("ref-glass");
 g.keyHints=false;render("pad-glass-off");g.keyHints=true;
 g.device.pad.assign(Ok,Ok);render("pad-glass-swap");g.device.pad=PadMap{};
 g.used=Check;g.usedAt=0;g.usedLv=1;g.target=2;
 g.glass=2;d.cups[1].known=1;g.knownBefore=2;
 g.visualF=1;g.visualP=5;
 frame(P::Target,.95f,0,"ref-target");
 g.skillDuration=g.length("T_PLAYER_LIGHTER_A");
 g.setPhase(P::Skill,g.skillDuration);g.pt=1.055f;g.camTilt=0;
 render("ref-skill");g.device.pad.assign(Ok,Ok);render("pad-skill-swap");g.device.pad=PadMap{};
 check(g.p.overlay.index==25,"lighter registration 76.50 s");
 g.pt=1.40f;render("ref-lit");
 d.cups[2].known=1;g.setPhase(P::SkillEffect,g.trickEffectDuration());
 line("BATTLE_TRICK_CHECK_000");g.pt=11.f/30;render("ref-fire");g.pt=26.f/30;render("ref-ribbon");g.pt=1.36f;render("ref-revealed");
 d.cups[2].known=d.cups[1].known=0;g.visualF=g.visualP=0;g.glass=0;
 g.used=0;g.actorFace=1;line("BATTLE_B-CHOICE_PHASE000_000",1.98f);
 d.cups[0]={2,5,0,1,1};d.cups[2]={1,1,0,2,1};d.chosen=1;g.late=false;
 g.setPhase(P::Reveal,2.75f);g.pickLead=.40f;g.glass=0;
  g.pt=1/30.f;render("ref-choice-squash");
  g.pt=4/30.f;render("ref-choice-lift");
  g.pt=2.03f;render("ref-hold");
 g.nextPhase();g.pt=1.27f;render("ref-toast");
 g.nextPhase();g.pt=22.f/30;check(g.sipActive(),"five-point player drink");render("ref-drink");
 g.pt=37.f/30;check(g.sipActive(),"warm tail of strong drink");render("ref-sip-tail");
 g.opts.effects=0;check(!g.sipActive(),"sip with effects off");g.opts.effects=1;
 g.pt=2.06f;check(!g.sipActive(),"strong drink back to clear view");
 g.pt=3.24f;g.reacted=true;line("BATTLE_D-LOW_PHASE000_000");render("ref-closed");
 g.nextPhase();check(g.phase==P::Judge&&!g.late&&g.resultStrong()&&d.femme==1&&d.player==5,"first result");
 line("BATTLE_D-LOW_PHASE000_000");
 auto update=[&](float at,const char* key){
  g.pt=at;g.updateScore();render(key);
 };
 // On the Vita the result may already be playing from the channel
 // primed while the other one was still showing the drinking animation.
 auto resultFrame=[&](){
  const u32 result=tag("T_FAM_RESULT_A_TYPEA_02");
  bool prepared=g.p.overlay.clip==result;
  const auto& player=prepared?g.p.overlay:g.p.actor;
  check(player.clip==result&&g.phase==P::Judge,"strong result clip");
  log("Reference result clock %.3f channel=%s clip=%08x frame=%d",g.pt,prepared?"overlay":"actor",player.clip,player.index);
  return player.index;
 };
 update(.08f,"ref-board-arrival");update(.20f,"ref-eye1");
 // The head lowers on the frame just before 52 s and returns to
 // its first drawing one loop later. These transitions were present
 // on both matching five-point turns of the reference take.
 update(20.f/30,nullptr);check(resultFrame()==4,"first tilt on time");
 update(.70f,"ref-count1");check(g.visualF==1&&g.visualP==0,"left changes first");
 check(resultFrame()==4,"frame 4 at 52 seconds");
 update(32.f/30,nullptr);check(resultFrame()==0,"return from first tilt");
 update(1.2f,"ref-count3");check(g.visualF==1&&g.visualP==3,"right third point");
 {
  const auto& film=g.p.overlay.clip==tag("T_FAM_RESULT_A_TYPEA_02")?g.p.overlay:g.p.actor;
  check(resultFrame()==3&&film.entries.size()>3&&film.entries[2].offset==film.entries[3].offset,
        "same held drawing at 52.5 seconds");
 }
 update(37.f/30,nullptr);check(resultFrame()==4,"second tilt on time");
 update(49.f/30,nullptr);check(resultFrame()==0,"return from second tilt");
 update(2.7f,"ref-judge");check(g.visualF==1&&g.visualP==5&&d.drinks==1,"right first eye");
 check(resultFrame()==11,"frame 11 at 54 seconds");
 d.changes=0;d.turn=2;offer(2,2,1);
 g.actorFace=1;line("BATTLE_BOTTLE_PHASE000_020");
 frame(P::Bottle,2.25f,0,"ref-second");
 d.cups[0]={1,1,0,2,1};d.cups[2]={2,5,0,1,1};
 frame(P::Drink,3.4f,0);g.nextPhase();line("BATTLE_D-LOW_PHASE000_000");
 update(.37f,"ref-eye2");update(2.4f,"ref-judge2");check(g.visualF==2&&g.visualP==10&&d.drinks==2,"second eye");
 check(resultFrame()==4,"frame 4 at 93 seconds");
 d.turn=3;d.cups[2]={1,1,1,1,1};
 frame(P::Drink,.94f,0);check(!g.sipActive(),"no lens on a one-point drink");render("ref-weak-sip");
 g.pt=3.4f;g.nextPhase();line("BATTLE_D-LOW_PHASE000_000");
 update(.57f,"ref-eye3");update(2.40f,"ref-judge3");check(g.visualF==3&&g.visualP==11&&d.drinks==3&&!g.resultStrong(),"three lit eyes");
 check(fabsf(g.phaseLen-2.45f)<.01f,"short judgement");
 g.nextPhase();g.camTilt=1;g.pt=.70f;check(d.count==2,"two cards in recorded hand");d.cards[1].id=Check;render("ref-card");
 g.pt=1.70f;render("ref-cards");
 // Match the third checked card in the supplied playthrough.
 d.add(Check);d.handMax=2;g.hand=2;frame(P::Discard,1.f,1.f,"ref-discard");
 input(Ok);check(g.discardMask==4&&g.discardCount==1&&d.count==3,"discard mark stays in hand");
 render("ref-mark");input(Down);pass(.27f);render("ref-discard-ready");
 input(Ok);check(g.discarding()&&d.count==3,"discard snap before commitment");
 pass(.21f);render("ref-discard-snap");
 pass(1.f);render("ref-discard-burn");
 const float discardTime=g.pt;
 for(int n:{0,2,4,6,8,10,12,14,16,18}){
  g.pt=Game::burnStart+n/30.f;
  render(fmt("burn-stage-%02d",n).c_str());
 }
 g.pt=discardTime;
 check(d.count==3&&g.phase==P::Discard,"the original card is available until the burn completes");
 g.run.soul[Miser]=1;g.run.soul[Dareka]=2;g.run.soul[Charity]=1;
 g.overlay(Layer::Pause);render("ref-ghosts");g.layer=Layer::None;
 g.camTilt=0;g.actorFace=1;g.d.ruleChanges=0;g.sel=1;
 g.d.choices[0]=Spirit;g.d.choices[1]=0;line("BATTLE_F-TRICK_SPIRYTUS_010");
 frame(P::Rules,.19f,0,"ref-suggest");
 g.profile.coins=172;g.d.cap=15;g.d.fcap=12;g.d.femme=11;g.d.player=8;
 g.visualF=11;g.visualP=8;g.sel=0;
 check(g.d.ruleCost(g.run)==100,"spirit proposal costs 100");
 g.pt=1.20f;render("ref-rule-offer");
 g.sel=1;render("pad-rule-on");
 g.device.pad.assign(Ok,Ok);render("pad-rule-swap");g.device.pad=PadMap{};
 g.keyHints=false;render("pad-rule-off");g.keyHints=true;g.sel=0;
 line("BATTLE_F-TRICK_FIRST_000");g.speakTime=0;render("ref-cut-first");
 g.opts.speed=2;g.speakLength=4.f;g.speakTime=3.294f;render("ref-cut-writing");g.opts.speed=3;
 line("BATTLE_F-TRICK_SPIRYTUS_010");
 g.sel=1;input(Ok);check(g.phase==P::RulesPick,"accept before cut-in");
 g.pt=1.27f;render("ref-rule-yes");g.nextPhase();check(g.phase==P::Cutin&&g.d.choices[0]==Spirit,"cut-in retains selected rule");
 // Jump to accepted proposals without modifying the live run. The first
 // eleven voice cues are the takes heard in the sampled video segments.
 const int savedTier=g.run.tier;
 auto cutTest=[&](int tier,int a,int b,const char* text,const char* audio,const char* key){
  g.run.tier=tier;g.d.choices[0]=a;g.d.choices[1]=b;g.sel=1;
  line(text);g.setPhase(P::RulesPick,1.64f);g.pt=g.phaseLen;
  const int slot=g.sound.next;g.nextPhase();
  // Only the simulation thread advances the SFX slot. The playback
  // thread shares the channel identifiers, so sample under its lock.
  while(g.sound.locked.test_and_set(std::memory_order_acquire))sleepUs(80);
  const u32 played=g.sound.track[slot].id;
  g.sound.locked.clear(std::memory_order_release);
  check(g.phase==P::Cutin&&d.choices[0]==a&&d.choices[1]==b,"cut-in retains both categories");
  check(audio?g.sound.next!=slot&&played==tag(audio):g.sound.next==slot,"cut-in effect matches the accepted offer");
  g.pt=.67f;render(key);
 };
 cutTest(2,Sudden,0,"BATTLE_F-TRICK_SUDDENDEATH_000","FemmeTrick_Bottle","ref-cut-sudden");
 cutTest(4,EndTimes,0,"BATTLE_F-TRICK_ARMAGEDDON_010","FemmeTrick_Bottle","ref-cut-endtimes");
 cutTest(2,Chaos,0,"BATTLE_F-TRICK_CHAOS_010","FemmeTrick_Card","ref-cut-chaos");
 cutTest(4,Fog,0,"BATTLE_F-TRICK_FOG_010","FemmeTrick_Card","ref-cut-fog");
 cutTest(3,Limit,0,"BATTLE_F-TRICK_LIMIT_010","FemmeTrick_Card","ref-cut-limit");
 cutTest(2,Tax,0,"BATTLE_F-TRICK_TAX_000","FemmeTrick_Rule","ref-cut-tax");
 cutTest(2,Twice,0,"BATTLE_F-TRICK_DOUBLE_010","FemmeTrick_Rule","ref-cut-double");
 cutTest(2,Sudden,Chaos,"BATTLE_F-TRICK_COMBO_010","FemmeTrick_Combo1","ref-cut-bottle-card");
 cutTest(2,Twice,Tax,"BATTLE_F-TRICK_COMBO_060","FemmeTrick_Combo1","ref-cut-rule-rule");
 cutTest(4,Decree,EndTimes,"BATTLE_F-TRICK_COMBO_090","FemmeTrick_Combo2","ref-cut-bottle-rule");
 cutTest(4,LastCup,EndTimes,"BATTLE_F-TRICK_COMBO_070","FemmeTrick_Combo2","ref-cut-rule-bottle");
 cutTest(3,Triple,Limit,"BATTLE_F-TRICK_COMBO_020","FemmeTrick_Combo1","ref-cut-rule-card");
 cutTest(2,Water,Sudden,"BATTLE_F-TRICK_COMBO_030","FemmeTrick_Combo1","ref-cut-bottle-bottle");
 cutTest(4,Headache,Fog,"BATTLE_F-TRICK_COMBO_050","FemmeTrick_Combo2","ref-cut-card-card");
 cutTest(1,Seven,0,"BATTLE_F-TRICK_SEVEN_010",nullptr,"ref-cut-movie");
 check(g.p.overlay.clip==tag("T_FAM_RULE_CUTIN")&&g.p.overlay.index==16,"separate 24 Hz full-screen branch");
 g.run.tier=savedTier;
 line("BATTLE_F-TRICK_SPIRYTUS_010");g.d.choices[0]=Spirit;g.d.choices[1]=0;
 g.pt=.67f;render("ref-rule-hold");g.pt=1.22f;render("ref-rule-art");g.nextPhase();
 check(g.phase==P::Bottle&&g.d.has(Spirit)&&!g.d.choices[0],"cut-in then rack");
 g.run.look=3;g.run.tier=4;g.hand=0;g.actorFace=1;g.pt=2.3f;
 frame(P::Hand,1.3f,1,"ref-final-table");g.opts.effects=2;render("ref-final-look");
 frame(P::Glass,1.3f,0,"ref-final-portrait");
 check(g.p.actor.grade!=3&&g.p.art.grade!=3,"no desaturation of stage four character");
 g.opts.effects=1;
 g.live=Record{};g.opts.speed=3;g.run.firstWin=1;g.run.round=2;g.run.wins=1;g.profile.coins=144;
 g.beginDuel();g.layer=Layer::None;g.transition=g.tipTime=g.saveInd=0;
 d.drinks=1;d.player=9;d.femme=20;d.deltaF=10;d.xp=9;d.reward=116;d.rewardStart=144;g.profile.earn(116);
 d.result=Victory;g.finishDuel();
 // Normal wins cut straight from the judgement shot into the fall.
 // Match the second clip at 476.15 s, then the first at 186.55 s.
 d.fcap=18;d.player=4;g.visualP=4;
 g.t=.6833f;g.updateBattle(Input{});check(!g.speakTime,"let reaction play before the battle win voice");
 render("ref-collapse");
 d.fcap=12;d.player=9;g.visualP=9;
 g.t=1.25f;g.updateBattle(Input{});check(!g.speakTime,"voice follows the wallet animation");
 render("ref-slump");
 check(g.coinQueued&&!g.pendingWinLine.empty(),"win sound prepared only");
 g.t=1.45f;g.updateBattle(Input{});
 check(!g.coinQueued&&!g.speakTime,"coin cue between display and voice");
 g.t=1.72f;g.updateBattle(Input{});check(g.speakTime>0,"win voice after payment");
 render("ref-win-count");
 const size_t linesNow=g.history.size();g.updateBattle(Input{});
 check(!g.coinQueued&&g.pendingWinLine.empty()&&g.history.size()==linesNow,"no replay on redraw");
 g.t=2.50f;render("ref-win-dust");
 check(!g.transition,"normal win has a direct camera cut");
 check(g.profile.coins==260,"counting 116 reward on screen never grants it twice");
 {
  const Duel prior=d;const int wallet=g.profile.coins;
  g.run.tier=2;g.run.look=1;g.profile.coins=999;g.opts.effects=2;d.drinks=3;
  d.fcap=36;d.cap=20;g.visualF=d.femme=44;g.visualP=d.player=13;d.reward=0;
  // This is a different round. The prior take must not leak its
  // caption or reward cue into the full-wallet shot.
  g.enterSettlement();g.t=.75f;g.updateBattle(Input{});render("ref-recover-lean");
  g.t=1.6f;g.updateBattle(Input{});render("ref-recover-rest");
  g.run.tier=1;g.run.look=0;g.profile.coins=wallet;g.opts.effects=1;
  d=prior;g.visualF=d.femme;g.visualP=d.player;g.t=2.50f;
 }
 // Driver readback and asynchronous audio can take different wall times
 // in two test runs. Pin the mouth to the requested point in the *real*
 // voice envelope, then restore it. Never change the live mixer clock.
 auto voicedStill=[&](const char* key){
  Bytes curve;curve.swap(g.sound.curve);
  const int sample=max(0,int(g.cueTime*46.875f));
  if(!curve.empty())g.sound.curve.assign(max(2048,int(curve.size())),sample<int(curve.size())?curve[sample]:0);
  render(key);
  curve.swap(g.sound.curve);
 };
 g.afterDuel();
 g.saying=g.get("BAR_F_START000_PHASE000_060");g.cueTime=g.t=g.viewTime=1.2f;g.fully=true;voicedStill("ref-victory");
 g.live=Record{};g.profile.coins=164;g.profile.xp=10;d=Duel{};d.turn=2;d.drinks=2;d.cap=15;d.fcap=d.femme=6;d.player=d.xp=10;g.visualF=6;g.visualP=10;
 check(d.drinks==2,"first victory follows two drinks");
 g.outcome=Victory;d.rewardStart=132;d.reward=32;g.setScreen(Screen::Result,0);
 g.t=.72f;g.updateBattle(Input{});
 check(g.screen==Screen::Script&&g.story==Story::FirstWin,"first line comes up over the live counter");
 g.storyTime=1.18f;g.cueTime=g.viewTime=g.t=.46f;g.fully=true;voicedStill("ref-first-win");
 g.cue(1);g.storyTime=8.f;g.cueTime=g.viewTime=g.t=1.57f;g.fully=true;voicedStill("ref-first-lean");
 g.cue(2);g.cueTime=g.viewTime=g.t=2.40f;g.fully=true;voicedStill("ref-first-dust");
 for(int i=0;i<int(g.lines.size());++i)if(g.lines[i].text=="EVE_010_060"){
  g.cue(i);g.cueTime=g.viewTime=g.t=1.25f;g.fully=true;voicedStill("ref-first-return");
 }
 g.cue(int(g.lines.size())-1);g.cueTime=g.viewTime=2.10f;voicedStill("ref-level");
 g.instructions(6);g.sub=99;render("ref-level-info");g.layer=Layer::None;
 g.live=Record{};g.opts.speed=3;g.opts.effects=1;g.opts.animation=1;g.d=Duel{};
 g.introBattle=1;g.soulId=-1;g.newTricks=g.unreadNotes=0;
 auto sample=[&](const char* key,float at=2.f,const char* still=nullptr){
  g.viewTime=g.cueTime=g.t=at;g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;g.fully=true;
  if(still){
   for(int i=0;i<80&&!g.p.art.prepare(tag(still));i++){render();sleepUs(5000);}
   check(g.p.art.images.count(tag(still))!=0,"prepared reference illustration");
  }
  voicedStill(key);
 };
 g.play(Story::Intro);sample("ref-intro",1,"T_EVENT_000_020");
 g.cue(int(g.lines.size())-1);sample("ref-entry-wave",.32f);
 g.endScript();sample("ref-entry-free",.52f);
 g.visit.x=303;g.visit.y=22;g.visit.yaw=-154;g.visit.pitch=-16.6f;g.locate();g.walked=400;
 sample("ref-stool",5.f);
 g.introBattle=0;g.visit.offers[2]=Dareka;g.refreshPoints();
 g.visit.x=380;g.visit.y=-295;g.visit.yaw=167;g.visit.pitch=-19;g.locate();
 sample("ref-rear",5.f);
 int knight=-1;
 for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::FirstSoul&&g.points[i].slot==2)knight=i;
 check(knight>=0,"knight soul host");
 if(knight>=0){
  int coins=g.profile.coins;g.profile.coins=64;
  g.moveTo(knight);g.locate();check(g.near==knight,"knight in reach");
  sample("ref-armor");
  g.interact(knight);input(Left);sample("ref-knight",1.17f);
  input(Back);check(g.screen==Screen::Explore&&g.profile.coins==64,"decline knight");
  g.profile.coins=coins;
 }
 g.visit.offers[2]=-1;g.introBattle=1;g.refreshPoints();
 g.play(Story::Meet);g.cue(1);sample("ref-greeting");
 g.cue(2);sample("ref-first-glass");
 g.cue(3);sample("ref-first-toast",1.33f);
 g.cue(6);sample("ref-meet-movie",.6f);
 g.cue(8);sample("ref-meet-illust",3.3f,"T_EVENT_000_095");
 g.cue(int(g.lines.size())-1);sample("ref-accept",2.f,"T_EVENT_000_100");
 g.introBattle=0;g.run.firstWin=1;g.profile.coins=164;g.visit.offers[0]=Pride;
 g.openBar(true);g.startBar();g.barFace=9;g.sel=2;
 sample("ref-bar");input(Tri);sample("ref-bar-help");input(Back);input(Back);
 check(g.screen==Screen::Explore,"leave bar choices");
 int pile=-1;
 for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::Notebook)pile=i;
 check(pile>=0,"book pile in original scene");
 if(pile>=0){
  g.moveTo(pile);g.locate();check(g.near==pile,"pile in sight");
  sample("ref-book-pile");input(Ok);check(g.layer==Layer::Book&&g.tab==1,"read papers");
  sample("ref-notes-empty");input(Back);check(g.layer==Layer::None&&g.screen==Screen::Explore,"return to papers");
 }
 int spot=-1;for(int i=0;i<int(g.points.size());i++)if(g.points[i].kind==Place::FirstSoul){spot=i;break;}
 check(spot>=0,"Pride at reward");
 if(spot>=0){
  g.moveTo(spot);g.interact(spot);sample("ref-soul");
  input(Tri);sample("ref-soul-help");input(Back);
  input(Ok);check(g.profile.coins==114&&g.story==Story::AcquireSoul,"recorded 50 coin soul");
  sample("ref-pray",.76f);g.cue(1);sample("ref-soul-glass",.92f);
  g.cue(3);check(g.receivedCard()&&g.page==Flip-1,"unlocked Heaven and Hell");
  sample("ref-trick-book");input(Square);check(g.bookDetail==Flip-1&&g.layer==Layer::None,"reward detail under Square");sample("ref-trick-detail");input(Back);input(Ok);
 }
 g.overlay(Layer::Book);g.tab=1;g.page=0;g.profile.memos=0x7ffff&~((1<<13)|(1<<15));g.unreadNotes=0x40a;
 sample("ref-notes");input(Down);input(Ok);sample("ref-note");input(Back);
 g.profile.memos|=(1<<13)|(1<<15);g.page=11;input(Right);
 check(g.page==13,"archive reached from last of 17 notes");sample("ref-notes-extra");input(Back);
 g.live=Record{};g.d=Duel{};g.visualF=g.d.femme=5;g.visualP=g.d.player=0;g.d.fcap=12;g.d.cap=0;g.outcome=IceDeath;
 g.play(Story::End5);sample("ref-shock");
 for(int i=0;i<11;++i){
  g.startEnding(i);
  sample(fmt("ref-ending-%02d",i).c_str(),2.f,fmt("T_ENDING_%03d",i*10).c_str());
  if(i==0||i==1||i==5||i==9){
   // Observed starting and ending counters. The test only supplies states,
   // so this is not an extra source of XP in the game.
   g.started=true;g.pendingGrowth=i!=1;g.run.hard=0;
   g.profile.level=i==0?2:i==1?13:i==5?6:15;
   g.profile.xp=i==0?32:i==1?19:i==5?31:87;
   g.d.startLv=i==5?1:g.profile.level;
   g.d.startXP=i==0?14:i==1?19:i==5?15:33;
   g.d.xp=i==0?18:i==1?0:i==5?202:54;
   g.sel=(i==9||i==0)?0:1;g.endFocus[g.sel]=1;
   const float done=g.experienceEnd()+1.1f;
   if(i==5||i==9){
    sample(i==5?"ref-retry":"ref-end-level",done);
    g.saveInd=1.f;g.saveSpan=3.f;render(i==5?"ref-grow-save":"ref-grow-final");
    g.cueTime=i==5?1.15f:1.35f;g.saveInd=3.f-g.cueTime+Game::expStart;
    render(i==5?"ref-grow-first":"ref-grow-last");
   }
   if(i==0)sample("ref-game-over",done);
   if(i==1||i==5){
    g.sel=i==5?0:1;g.endFocus[0]=!g.sel;g.endFocus[1]=g.sel;
    g.endAction=.18f;sample(i==5?"ref-end-left":"ref-end-right",done);
    g.endAction=.53f;sample(i==5?"ref-end-left-exit":"ref-end-right-exit",done);
   }
   g.pendingGrowth=false;g.endAction=-1.f;
  }
 }
 // Additional frames from the longer level 2/3 tours. Keep these out
 // of the separate comparison with the owner's 1.0.2 screen recording.
 g.live=Record{};g.d=Duel{};g.introBattle=0;g.profile.level=14;
 g.opts.animation=1;g.opts.effects=1;g.profile.seenHelp=15;g.run.firstWin=1;
 g.run.tier=2;g.run.wins=1;g.run.round=g.battleRound=5;g.setScreen(Screen::Battle);
 g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 d.player=d.femme=11;d.cap=26;d.fcap=42;g.visualP=11;g.visualF=11;
 g.profile.coins=745;d.tax=100;g.time=g.stageTime=2.2f;g.t=2.2f;
 g.sel=1;g.usedAt=g.hand=0;g.used=Smash;g.usedLv=1;g.glass=g.target=2;
 g.actorFace=1;g.camTilt=0;g.knownBefore=0;line("");
 d.count=0;d.add(Smash);
 d.cups[0]={1,1,0,0,1};d.cups[1]={1,1,0,0,1};d.cups[2]={2,5,0,0,1};
 frame(P::Target,.95f,0,"ref-smash-pick");
 g.skillDuration=g.length("T_PLAYER_HAMMER_A");
 g.setPhase(P::Skill,g.skillDuration);g.pt=.80f;render("ref-smash-arm");
 g.nextPhase();check(d.chosen==1&&d.cups[2].side==3&&g.phase==P::SkillEffect&&g.profile.coins==645,"one smash and one payment");
 line("BATTLE_TRICK_BREAKTHROUGH_010");g.pt=.125f;render("ref-smash-hit");
 g.nextPhase();g.pt=.43f;check(g.awaitingSmashChoice(),"smash waits for Femme");render("ref-smash-rest");
 g.run.tier=3;d.turnStart();d.player=28;d.femme=34;d.cap=37;d.fcap=78;g.visualP=28;g.visualF=34;
 d.cups[0]={1,1,0,0,1};d.cups[1]={2,5,1,0,1};d.cups[2]={1,1,1,0,1};
 g.profile.coins=570;d.tax=100;g.glass=g.target=0;g.usedAt=g.hand=0;g.used=Flip;g.usedLv=1;
 d.count=0;d.add(Flip);g.knownBefore=6;g.skillDuration=g.length("T_PLAYER_COINTOSS_A_01");
 line("");g.setPhase(P::Skill,g.skillDuration);g.pt=.56f;render("ref-flip-hand");
 g.nextPhase();check(g.phase==P::FlipCoin&&g.profile.coins==470,"coin selection after hand");
 line("");g.coinTime=.05f;render("ref-flip-spin");input(Ok);g.pt=.51f;
 check(g.phase==P::CoinResult&&!g.devilCoin,"white face selected");
 for(const auto& step:{std::pair<float,float>{0,-150},{.125f,-89.0625f},{.25f,0},{.275f,10.3125f},
                       {.30f,15},{.325f,7.5f},{.35f,0},{.51f,0}})
  check(fabsf(g.coinOffsetAt(step.first)-step.second)<.002f,"original coin trajectory");
 g.pt=.30f;render("ref-flip-bounce");g.pt=.51f;render("ref-flip-water");
 g.nextPhase();check(g.phase==P::SkillEffect&&d.cups[0].power==-3,"water applied to chosen glass");
 g.pt=.265f;render("ref-flip-smoke");
 g.pt=1.09f;render("ref-flip-ready");
 d.turnStart();d.tax=0;d.player=14;d.femme=26;d.cap=21;d.fcap=36;g.visualP=14;g.visualF=26;
 g.run.tier=2;g.run.wins=1;g.run.round=g.battleRound=5;g.glass=g.target=2;g.used=Multiply;g.beforeMultiply=9;
 d.cups[2]={4,18,1,0,2};g.knownBefore=4;g.setPhase(P::SkillEffect,g.trickEffectDuration());
 g.pt=.645f;render("ref-thunder");g.pt=1.115f;render("ref-thunder-cleared");
 // The later 1.2 take (27-30 s) shows 43/63, 8/21 becoming 44/63,
 // 9/21. Also exercise the same turn under the double rule.
 for(int mult:{1,2}){
  g.live=Record{};g.profile.seenHelp=7;g.profile.hasIntro=1;g.run.firstWin=1;
  g.run.tier=2;g.run.wins=1;g.run.hard=1;g.run.look=1;g.run.round=5;
  g.opts.animation=1;g.opts.effects=2;g.layer=Layer::None;g.beginDuel();
  g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;g.t=g.stageTime=21;
  g.awards={};g.profile.award(1);g.run.soul[Pride]=1;
  d.turn=4;d.femme=43;d.player=8;d.cap=21;d.drinks=2;d.count=0;d.chosen=1;
  d.rules[0]=mult==1?NoRule:Twice;d.rules[1]=NoRule;
  d.cups[0]={1,mult,0,1,1};d.cups[1]={5,mult,0,2,1};d.cups[2]={2,5*mult,0,0,1};
  g.glass=0;g.camTilt=0;g.visualF=43;g.visualP=8;g.setPhase(P::Reveal,2.75f);
  g.nextPhase();
  check(g.phase==P::Cheers&&fabsf(g.phaseLen-2.32f)<.015f,"second table holds the B toast");
  g.nextPhase();
  check(g.phase==P::Drink&&fabsf(g.phaseLen-3.86f)<.015f,"second table hands off after the short drink");
  g.pt=3.5f;g.reacted=true;
  render();g.nextPhase();line("BATTLE_D-LOW_PHASE000_020");
  check(g.phase==P::Judge&&d.fcap==63&&!g.resultStrong()&&!g.late,"weak result on second table");
  const auto* pose=g.famMotion(FamMotion::ResultWeak).clip;
  check(!strcmp(pose,"pair:judgeB")&&(!g.p.art.worker||!strcmp(pose,g.nextResult)),"resting chin on hand, both layers");
  update(1.63f,mult==1?"ref-bored":"ref-bored-double");
  check(g.visualF==43+mult&&g.visualP==8+mult&&d.drinks==2+mult,"regular and doubled score");
  log("Reference chin pose %s totals=%d/%d multi=%d",pose,d.femme,d.player,mult);
 }
 g.title();g.transition=g.tipTime=g.saveInd=g.menuVoiceTime=0;
 for(int j=0;j<4;j++){g.overlay(Layer::Link,j);render(fmt("ref-link%d",j).c_str());g.layer=Layer::None;}
 // Compare the actual unlit screen reconstruction against the projected
 // source frames, including the edges of every moving tile.
 {
  int before=g.p.art.grade,shots=0;g.p.art.grade=0;
  for(char type:{'A','B','C'}){
   auto* native=scorePose::lookup(fmt("pair:judge%c",type),g.p.art);
   check(native!=nullptr,"native score art present");if(!native)continue;
   int drawn=0;
   for(int f=0;f<native->back.size;f++){
    float now=(f+.1f)/native->back.rate;
    auto* sample=native->at(now);
    check(sample!=nullptr,"original paired clock");if(!sample)continue;
    int index=int(sample-native->poses);
    if(drawn&(1<<index))continue;
    drawn|=1<<index;
    string file=fmt("score-native-%c-%d.ppm",type,index);
    gpu::begin();gpu::rect(0,0,W,H,rgb(42,27,51));
    check(native->draw(g.p.art,now,white),"native tile render");gpu::finish();
#ifdef __vita__
    gpu::present();gpu::capture((string("ux0:data/PGST00001/")+file).c_str());
#else
    gpu::capture(("build/screens/"+file).c_str());gpu::present();
#endif
    ++shots;++count;
   }
   check(drawn==(1<<native->count)-1,"all native score poses drawn");
  }
  g.p.art.grade=before;
  check(shots==10,"native sheet coverage");
  log("Native score readback %d projected poses",shots);
 }
 log("Reference match: 5 adjudications, 2 deck rewards, side order and half-turn board covered");
}
