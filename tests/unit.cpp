#include "audio.hpp"
#include "store.hpp"
#include "gpu.hpp"
#include <filesystem>
using namespace pg;
#include "frame_log_test.hpp"
#include "battle_load_test.hpp"
#include "device_test.hpp"
#include "journal_test.hpp"
#include "window_test.hpp"
#include "movie_buffer_test.hpp"
#include "movie_runs_test.hpp"
#include "film_transfer_test.hpp"
static void testInput(){
 Repeat rep;FrontTouch gesture;Input in;
 PadMap pad;
 in.held=pad.decode(Back);rep.apply(in,.033f);assert(in.hit(Ok));
 rep.apply(in,.033f);assert(!in.pressed&&in.held==Ok);
 in=Input{};rep.apply(in,.033f);in.held=pad.decode(Ok);rep.apply(in,.033f);assert(in.hit(Back));
 in=Input{};gesture.sample(in,true,2,438,225);assert(in.tx<0);
 gesture.sample(in,true,2,441,225);assert(!in.dragX);
 gesture.sample(in,true);assert(in.tx==441&&in.ty==225);
 in=Input{};gesture.sample(in,true,1,100,100);
 gesture.sample(in,true,1,130,86);assert(in.dragX==30&&in.dragY==-14);
 in=Input{};gesture.sample(in,true);assert(in.tx<0);
 gesture.sample(in,false,2,100,203);assert(in.tx==100);
 in=Input{};gesture.sample(in,true,2,104,202);gesture.sample(in,true);assert(in.tx<0);
 printf("front touch tap, drag, menu handoff and default confirm mapping passed\n");
}
static void testMovieMasks(){
 // Exact LZ4 copies, including periodic 2-byte and 4-byte runs and tails.
 for(int back=1;back<=14;++back)for(int n:{4,5,6,7,8,9,14,15,16,17,18,19,20,31,32,33,273,274,275,532,4097}){
  Bytes packed{u8((back<<4)|min(15,n-4))},expected;
  for(int j=0;j<back;++j)packed.push_back(u8(43*j+37));
  for(int j=0;j<back+n;++j)expected.push_back(u8(43*(j%back)+37));
  packed.push_back(u8(back));packed.push_back(0);
  if(n>=19){
   int ext=n-19;
   while(ext>=255){packed.push_back(255);ext-=255;}
   packed.push_back(u8(ext));
  }
  packed.push_back(0x80);
  for(int j=0;j<8;++j){packed.push_back(u8(j));expected.push_back(u8(j));}
  for(int offset=0;offset<4;++offset){
   Bytes out(expected.size()+offset+1,0xa5);
   auto* pixels=out.data()+offset;
   assert(decompress(packed.data(),packed.size(),pixels,expected.size()));
   assert(!memcmp(pixels,expected.data(),expected.size()));
   assert(!decompress(packed.data(),packed.size(),pixels,expected.size()-1));
   assert(out.back()==0xa5&&(!offset||out[offset-1]==0xa5));
  }
 }
 printf("Movie masks: 14 distances, 21 lengths, four alignments passed.\n");
}
static void testCoverage(){
 assert(!Tex::constantRGB(nullptr,1,0)&&!Tex::constantRGB(nullptr,0,255));
 for(int fill:{0,255})for(int n:{1,3,7,8,15,16,19,128,255,257,513}){
  Bytes pixels(size_t(n)*4,u8(fill));
  for(int j=0;j<n;j++)pixels[j*4+3]=u8(j);
  assert(!Tex::constantRGB(pixels.data(),0,u8(fill)));
  assert(Tex::constantRGB(pixels.data(),n,u8(fill)));
  for(int j=0;j<n;j++)for(int k=0;k<3;k++){
   u8& v=pixels[4*j+k];
   v^=1;
   assert(!Tex::constantRGB(pixels.data(),n,u8(fill)));
   v^=1;
  }
 }
 printf("Constant mask colours including transparent texels checked\n");
 Tex surface;
 for(int n:{1,3,7,8,15,16,19,128,255,257,513}){
  Bytes pixels(size_t(n)*4);
  for(int j=0;j<n;j++)pixels[j*4+3]=255;
  assert(Tex::opaquePixels(pixels.data(),n));
  for(int j=0;j<n;j++){
   pixels[j*4+3]=u8(j%255);
   assert(!Tex::opaquePixels(pixels.data(),n));
   pixels[j*4+3]=255;
  }
 }
 surface.solid=true;surface.modified();
 assert(!surface.solid);
 printf("Opaque checks respect single partial texels and re-uploads\n");
}
static void testFramePreference(){
 static_assert(FramePacer::span==33367,"30 Hz interval");
 static_assert(FramePacer::period(60)==16683&&FramePacer::period(30)==33367,"Vita refresh intervals");
 static_assert(FramePacer::period(0)==33367&&FramePacer::period(120)==33367,"invalid cap fallback");
 assert(Options{}.fpsLimit==60);
 static_assert(FramePacer::schedule(33367,50000)==83367,"no 60 Hz catch-up");
 static_assert(FramePacer::schedule(33367,33200)==66734,"small wake jitter");
 for(u64 dt=0;dt<200000;dt+=237){
  auto delay=FramePacer::schedule(100000,100000+dt)-(100000+dt);
  assert(delay>=32667&&delay<=34067);
 }
 std::filesystem::create_directories("build/testsave");
 Storage db;db.directory="build/testsave/keys-";
 assert(db.saveHints(false)&&!db.readHints());
 assert(db.saveHints(true)&&db.readHints());
 assert(sizeof(Save)==816&&sizeof(Options)==60);
 // Verify the exact bytes for each supported cap before and after reload.
 for(int i:{0,1}){
  Save old;old.settings.fpsLimit=i?60:30;old.settings.swap=1;old.settings.showFps=1;
  old.current.profile.coins=38+i;old.current.checkpoint=InBar;
  old.other.profile.coins=111;old.other.run.challenge=1;old.other.checkpoint=BeforeDuel;
  old.writes=82+i;
  const u32 head[]={0x53554750u,5,sizeof(old),checksum(&old,sizeof(old))};
  FILE* f=fopen(db.filename(i).c_str(),"wb");assert(f);
  assert(fwrite(head,1,sizeof(head),f)==sizeof(head)&&fwrite(&old,1,sizeof(old),f)==sizeof(old)&&fclose(f)==0);
  Save got;assert(db.readOne(got,i));
  assert(!memcmp(&got,&old,sizeof(old)));
 }
 Save s;assert(db.read(s)&&s.writes==83&&s.current.profile.coins==39&&s.settings.fpsLimit==60&&s.settings.swap==1&&s.settings.showFps==1);
 s.settings.fpsLimit=30;assert(db.write(s)&&s.settings.fpsLimit==30);
 s.settings.fpsLimit=60;assert(db.request(s)&&s.settings.fpsLimit==60&&db.close());
 assert(db.read(s)&&s.writes==85&&s.settings.fpsLimit==60&&s.other.profile.coins==111);
 printf("Controls and both frame caps verified, intervals %u and %u us.\n",FramePacer::period(60),FramePacer::period(30));
}
static void testSaveWorker(){
 Storage db;db.directory="build/testsave/thread-";
 std::filesystem::create_directories("build/testsave");
 Save slot,disk;
 slot.current.checkpoint=BeforeDuel;
 for(int n=1;n<=320;n++){
  slot.current.profile.coins=n;
  assert(db.request(slot)&&slot.writes==u32(n));
  if(n%47==0){
   assert(db.read(disk)&&disk.writes==slot.writes&&disk.current.profile.coins==n);
   assert(db.poll(slot)&&!db.pending());
  }
 }
 // Finishing with a non-empty queue must retain the final two snapshots.
 assert(db.close());
 assert(db.read(disk)&&disk.current.profile.coins==320&&disk.writes==320);
 assert(db.readOne(disk,1)&&disk.current.profile.coins==319&&disk.writes==319);
 slot.writes=0xfffffffeu;
 slot.current.profile.coins=501;assert(db.request(slot));
 slot.current.profile.coins=502;assert(db.request(slot));
 assert(db.read(disk)&&disk.writes==0&&disk.current.profile.coins==502&&db.close());

 // An unwritable slot must not turn a future request into an overwrite
 // of the previous good save. Use a directory as the second file.
 db.directory=fmt("build/testsave/reject-%llu-",(unsigned long long)micros());
 slot.writes=0;slot.current.profile.coins=701;
 assert(db.request(slot)&&db.read(disk)&&disk.writes==1);
 // Fail the slot after startup to exercise worker rather than boot protection.
 assert(std::filesystem::create_directory(db.filename(0)));
 slot.current.profile.coins=702;assert(db.request(slot));
 assert(!db.read(disk)&&!db.poll(slot)&&slot.writes==1);
 assert(db.read(disk)&&disk.writes==1&&disk.current.profile.coins==701);
 std::filesystem::remove(db.filename(0));std::filesystem::remove(db.filename(1));std::filesystem::remove(db.recoveryPath());
 printf("Worker journal: 320 queued writes, alternating readback, shutdown, rollover and failed second file preserved\n");
}
static void testJournal(){
 Storage save;save.directory="build/testsave/";std::filesystem::create_directories(save.directory);
 Save slot,out;
 slot.current.checkpoint=BeforeDuel;
 slot.current.profile.coins=111;
 assert(save.write(slot));
 slot.current.profile.coins=222;
 assert(save.write(slot));
 assert(save.read(out)&&out.current.profile.coins==222);
 FILE*f=fopen(save.filename(0).c_str(),"wb");assert(f);fputs("partial",f);fclose(f);
 assert(save.read(out)&&out.current.profile.coins==111);
 slot.current.run.candles=4;assert(!slot.valid());
 slot.current.run.candles=2;
 slot.current.checkpoint=PostDuel;slot.last={Victory,4,2,5,7,9,15,9,7,91,0,1,1};
 slot.current.profile.endings=1<<2;slot.current.profile.award(24);
 slot.current.run.round=4;
 // In all prior versions the full four-byte value was a boolean.
 for(u32 flag:{0u,1u}){
  auto legacy=slot;
  memcpy(reinterpret_cast<u8*>(&legacy.current.run)+160,&flag,sizeof(flag));
  auto& r=legacy.current.run;
  assert(r.lastKiss==flag&&!r.boardEyes&&!r.boardRules[0]&&!r.boardRules[1]);
  assert(legacy.valid());
 }
 slot.current.run.boardEyes=2;slot.current.run.boardRules[0]=Spirit;slot.current.run.boardRules[1]=Limit;
 slot.selectRun(true);
 assert(!slot.hasRun(true)&&slot.hasRun(false)&&slot.current.profile.trophy(24));
 slot.current.checkpoint=PostDuel;slot.current.run.round=51;slot.current.profile.coins=520;
 slot.current.run.boardEyes=1;slot.current.run.boardRules[0]=Twice;slot.current.run.boardRules[1]=NoRule;
 slot.current.profile.endings|=1<<10;slot.last={Defeat,51,3,7,42,120,40,130,42,178,0,3,9};
 assert(save.write(slot)&&save.read(out)&&out.current.run.round==51&&out.last.life==3);
 out.selectRun(false);
 assert(out.last.round==4&&out.current.profile.coins==222&&out.current.run.candles==2);
 assert(out.current.profile.endings==((1<<10)|(1<<2))&&out.hasRun(true));
 out.selectRun(true);assert(out.last.round==51&&out.current.profile.coins==520&&out.other.run.round==4);
 assert(out.current.run.boardEyes==1&&out.current.run.boardRules[0]==Twice&&!out.current.run.boardRules[1]);
 assert(out.other.run.boardEyes==2&&out.other.run.boardRules[0]==Spirit&&out.other.run.boardRules[1]==Limit);
 out.other.run.boardEyes=4;assert(!out.valid());out.other.run.boardEyes=2;
 out.current.run.boardRules[0]=Tax+1;assert(!out.valid());out.current.run.boardRules[0]=Twice;
 out.other.run.challenge=1;assert(!out.valid());
 printf("Board eyes and both rule slots preserved in independent saves, legacy flags 0 and 1 accepted\n");
 printf("save journal fallback passed, %u bytes\n",unsigned(sizeof(Save)));
}
static void testShortEffects(){
 // Use two independent mixers. Disable the bank cursor in the first
 // after init to exercise the exact case of navigating on slow media.
 static Sound resident,reference;
 reference.streaming=false;
 assert(resident.init(false)&&reference.init(false));
 FileReader savedFile;resident.bank.file.swap(savedFile);
 int16_t expected[Sound::Frames*2],actual[Sound::Frames*2];
 const char* const effects[]={
  "FocusButton","ClickButton","CancelSelected","Error",
  "MoveSlider","CheckButton","Opendialog","SwitchTab",
  "OpenInfoPanel","FocusGlass","FocusHand","ClickHand",
  "SelectGlass","PutGlass","Drinking","TrickCard_Lost",
  "Framein","TrickCardServe","SearchFocus","Memo_Open",
  "Book_Open","ArtNext","BottleChange","RotateBoard",
  "GainCoins","LoseCoins","RackDown","JudgeBottleSlotin",
  "CheersReaction","DoorIsLocked","CloseFamDoor","OpenMenu",
  "TextNext","Soul_Interact","ClickRightHand2","TrickCardVanish","TrickCardError",
  "ExpGauge_Stop","Footstep_Bar_L","Footstep_Bar_R","Footstep_Toilet_L",
  "Footstep_Toilet_R","Baccuhs_NumberUp_1","Baccuhs_NumberUp_2",
  "Baccuhs_NumberUp_3","Baccuhs_NumberUp_4","Baccuhs_NumberUp_5",
  "Baccuhs_NumberUp_6","Baccuhs_NumberUp_7","Baccuhs_NumberUp_8",
  "Baccuhs_NumberUp_9","Baccuhs_NumberDown_1","Baccuhs_NumberDown_2",
  "Baccuhs_NumberDown_3","Baccuhs_NumberDown_4","Baccuhs_NumberDown_5",
  "Baccuhs_NumberDown_6","Baccuhs_NumberDown_7","Baccuhs_NumberDown_8",
  "Baccuhs_NumberDown_9","ExpGauge_Loop",
  "LevelUp","StatUp","RewardKey",
  "RoundStart","TakeTrickCard","ExtinguishLife",
  "ClickButton_Important","YourMemoOpen","Soul_Gain",
  "KeyReveal","Cointoss","Cointoss_Decided",
  "Trick_Check_Ignite","Trick_DemonBlessing_Effect","Trick_Breakthrough_Shatter",
  "Trick_MadnessBell_Fail","FemmeTrick_Bottle","FemmeTrick_Card",
  "FemmeTrick_Rule","FemmeTrick_Combo1","FemmeTrick_Combo2",
  "Trick_Lighter","Trick_IcePick","Trick_Bell",
  "Trick_Hammer","Trick_HeavenHell_Spirytus","Trick_HeavenHell_Water"
 };
 static_assert(sizeof(effects)/sizeof(effects[0])==88);
 int plays=0,chunks=0;
 for(int pass=0;pass<4;++pass){
  for(const char* item:effects){
   int gain=75+pass;
   float a=resident.se(item,gain),b=reference.se(item,gain);
   if(a<=0||a!=b||resident.misses){
    fprintf(stderr,"Short effect required storage at playback: %s (%d)\n",item,plays);
    resident.bank.file.swap(savedFile);
    std::exit(41);
   }
   for(int i=0;i<pass+1;++i){
    resident.mix(actual);reference.mix(expected);++chunks;
    assert(!memcmp(actual,expected,sizeof(actual)));
   }
   ++plays;
  }
 }
 // The looping bar and skill clips run on the cinematic channel. Exercise
 // a wrap, a fade, replacement by a new cue and a full drain.
 for(const char* item:{"ExpGauge_Loop","Trick_Lighter","Cointoss","Trick_IcePick","Trick_Bell","Trick_Hammer"}){
  bool loop=!strcmp(item,"ExpGauge_Loop");
  float a=resident.play(item,3,loop),b=reference.play(item,3,loop);
  assert(a>0&&a==b&&!resident.misses);
  ++plays;
  for(int i=0;i<(loop?96:18);++i){
   if(loop&&i==85){resident.stopCinematic();reference.stopCinematic();}
   resident.mix(actual);reference.mix(expected);++chunks;
   assert(!memcmp(actual,expected,sizeof(actual)));
  }
 }
 for(int i=0;i<100;++i){
  resident.mix(actual);reference.mix(expected);++chunks;
  assert(!memcmp(actual,expected,sizeof(actual)));
 }
 resident.bank.file.swap(savedFile);
 assert(plays==358&&!resident.gaps()&&!reference.misses);
 assert(resident.effectHits==358&&resident.effects.size()==88&&resident.effectBytes==1099808);
 assert(!reference.effectHits&&reference.effects.empty());
 // Missing or evicted entries still use the ordinary synchronous path.
 resident.effects.clear();
 float cold=resident.se("FocusButton");
 assert(cold>0&&cold==reference.se("FocusButton")&&!resident.misses);
 resident.mix(actual);reference.mix(expected);
 assert(!memcmp(actual,expected,sizeof(actual))&&resident.effectHits==358);
 assert(resident.voice("EVE_000_000")>0&&!resident.misses);
 resident.close();reference.close();
 printf("88 effects, %d starts without a file cursor, %d stereo chunks identical to direct reads\n",plays,chunks);
}
static void testMixerBalance(){
 // Use equal samples so that channel gains can be checked without any
 // particular recording, codec priming, or background file accesses.
 static Sound a;
 a.streaming=false;
 auto render=[&](int ch,bool dialogue=false,int peak=16384,int gain=29000){
  for(auto& t:a.track)t.id=0;
  auto tone=[&](int k,int v){
   auto& c=a.track[k];c.channels=1;c.id=1;c.frames=8;c.block=0;c.pos=0;
   c.gain=c.target=gain;c.ramp=0;c.loop=k<2;c.tail[0]=c.tail[1]=int16_t(v);
   for(int j=0;j<c.frames;j++)c.pcm[j]=int16_t(v);
  };
  if(dialogue)tone(2,0);
  tone(ch,peak);
  int16_t out[8]={};
  a.mix(out,4);
  for(auto v:out)assert(v==out[0]);
  return int(out[0]);
 };
 a.set(63,90,79); // master 90, music 70, dialogue 100 and effects 88
 const int bg=render(0),withVoice=render(1,true),speech=render(2),replay=render(4),fx=render(5);
 if(bg<9800||bg>10450||speech<5440||speech>5810||fx<11150||fx>11650||withVoice!=bg||speech!=replay){
  fprintf(stderr,"Audio balance outside capture range: music=%d speaking=%d voice=%d replay=%d fx=%d\n",bg,withVoice,speech,replay,fx);
  std::exit(73);
 }
 a.paused.store(true);assert(abs(render(0)*2-bg)<128&&render(2)==0&&render(4)==speech);
 a.paused.store(false);
 a.set(0,0,0);
 for(int i=0;i<Sound::Voices;i++)assert(render(i)==0);
 a.set(100,100,100);
 for(int i=0;i<Sound::Voices;i++){
  const int left=render(i,false,32767),right=render(i,false,-32768);
  assert(left>0&&right<0&&abs(left+right)<3);
 }
 const int hot=render(5,false,32767,87000),cold=render(5,false,-32768,87000);
 if(hot<30000||hot>32512||cold>-30000||cold<-32512){
  fprintf(stderr,"Coincident peaks lost headroom: %d / %d\n",hot,cold);std::exit(73);
 }
 // Scale both channels by the same amount, even when only one is hot.
 auto& c=a.track[5];c.pos=0;c.channels=2;c.tail[0]=30000;c.tail[1]=-15000;
 for(int k=0;k<8;k++){c.pcm[k*2]=30000;c.pcm[k*2+1]=-15000;}
 int16_t output[8]={};
 a.mix(output,4);
 for(int j=0;j<8;j+=2){
  assert(output[j]>30000&&output[j]<=32512);
  assert(abs(output[j]+2*output[j+1])<=3);
 }

 printf("Mix checks: music %d with voice %d, dialogue/replay %d, effects %d, mute and peak polarity passed\n",bg,withVoice,speech,fx);
}
static void testAudio(){
 static Sound a;assert(a.init(false));
 a.music("bgm010");
 float duration=a.voice("EVE_000_000");assert(duration>0);
 a.se("FocusButton");
 int16_t samples[Sound::Frames*2];
 long long mag=0;int clips=0;
 for(int k=0;k<200;k++){
  if(k==80)a.music("bgm020-1");
  a.mix(samples);
  for(auto s:samples){mag+=abs(int(s));clips+=abs(int(s))>32765;}
 }
 assert(mag>50000000&&clips<3000&&!a.misses);
 printf("music, SE, dialogue %.2fs and crossfade %.1f mean magnitude, %d peak samples\n",duration,mag/409600.,clips);
 a.close();
}
static void testSoundBank(){
 // Feed every authored block to the same IMA decoder used on the Vita.
 Bank bank,curves;assert(bank.open("sound")&&curves.open("speech"));
 Sound::Channel voice;Bytes bytes;
 long long frames=0,samples=0;int sounds=0,dialogues=0,quiet=0;
 for(const auto& entry:bank.list){
  assert(bank.bytes(entry.id,bytes)&&bytes.size()>=1036);
  int channels=int(get32(bytes.data())),len=int(get32(bytes.data()+4));
  int blocks=int(get32(bytes.data()+8))/1024;
  assert((channels==1||channels==2)&&bytes.size()==12+size_t(blocks)*1024);
  int stride=2048/channels-7;
  assert(len>0&&len<=stride*blocks);
  voice.start(bytes,entry.id,false,28800,0);
  bool audible=false;
  for(int n=0;n<blocks;n++){
   assert(voice.decode(n));
   int count=min(stride,len-stride*n)*channels;
   for(int i=0;i<count&&!audible;i++)audible=abs(int(voice.pcm[i]))>=8;
  }
  if(!audible)quiet++;
  if(curves.find(entry.id))++dialogues;
  frames+=len;samples+=len*channels;++sounds;
 }
 assert(sounds==int(bank.list.size())&&dialogues==int(curves.list.size()));
 printf("decoded %d audio tracks, %lld source samples, %.1f seconds, %d dialogue envelopes, %d quiet tracks\n",sounds,samples,frames/24000.,dialogues,quiet);
}
// Stop only the page reader. Compare all channels to the in-memory mixer,
// including the first buffer after the reader catches up.
static bool testReaderPauses(){
 bool ok=true;
 for(int mode=0;mode<5;mode++){
  auto live=std::make_unique<Sound>();
  auto ref=std::make_unique<Sound>();ref->streaming=false;
  if(!live->init(false)||!ref->init(false)||!live->pages.open("sound"))return false;
  live->readerReady=true;
  const char* const music="bgm010";
  const char* const voice="PAST_000_020";
  const char* const film="T_PRERENDER_OP_SC";
  if(mode==1){
   for(auto key:{music,voice,film}){live->prepare(key);live->pump();}
  }
  for(Sound*t:{live.get(),ref.get()}){
   if(mode==4){
    // Start 50 ms before the loop. The short page at the tail does
    // not count as a full page of lookahead after the wrap.
    t->music("bgm020-1");
    auto& song=t->track[t->bg];song.pos=song.frames-1200;
    t->music("bgm020-4",true);
    if(t->track[t->bg].pos!=song.pos||!song.pos)return false;
    // Leave only the synchronised track playing.
    song.id=0;
   }else{
    t->music(music);
    t->voice(voice);
    t->cinematic(film);
    if(!t->track[t->bg].id||!t->track[2].id||!t->track[3].id)return false;
   }
  }
  if(mode==2)for(int j=0;j<64;j++)live->pump();
  constexpr int callbacks[]={117,234,562,960,56};
  int16_t a[Sound::Frames*2],b[Sound::Frames*2];
  int first=-1;
  for(int i=0;i<callbacks[mode]+100;i++){
   if(i>=callbacks[mode]||(mode==3&&i%16==0))live->pump();
   live->mix(a);ref->mix(b);
   if(first==-1&&memcmp(a,b,sizeof(a)))first=i;
  }
  printf("Reader %d: %s %.3f s, first unequal buffer %d, page misses %d\n",
         mode,mode==3?"one read per 16 buffers for":"paused for",callbacks[mode]*Sound::Frames/48000.,first,live->gaps());
  ok=ok&&first<0&&!live->gaps()&&!live->misses&&!ref->misses;
  live->close();ref->close();
 }
 return ok;
}
// Keep the index, but close just the test instance's foreground bank.
// Bar entry and results must still start on time. The page reader can
// continue past each compressed prefix on its independent handle.
static bool transitionAudio(){
 static Sound buffered,reference;
 reference.streaming=false;
 if(!buffered.init(false)||!reference.init(false)||!buffered.pages.open("sound"))return false;
 buffered.readerReady=true;
 buffered.bank.file.close();
 int starts=0,expected=0,matched=0,buffers=0;
 int16_t left[Sound::Frames*2],right[Sound::Frames*2];
 auto run=[&](const string& key,int channel){
  ++expected;
  float a=buffered.play(key,channel,channel==0);
  float b=reference.play(key,channel,channel==0);
  if(a<=0||a!=b)return;
  ++starts;
  bool same=buffered.curve==reference.curve;
  for(int n=0;n<340;n++){
   buffered.pump();buffered.mix(left);reference.mix(right);
   same&=memcmp(left,right,sizeof(left))==0;
   ++buffers;
  }
  if(same)++matched;
 };
 run("SitDown",2);run("bgm070",0);run("EVE_000_030",1);
 for(int i=0;i<11;++i)run(fmt("END_%03d_VOICE",10*i),1);
 for(auto key:{"bgm160","bgm200","bgm210"})run(key,0);
 bool ok=matched==expected&&starts==expected&&!buffered.gaps()&&!buffered.misses;
 ok&=buffered.transitionHeads.size()==22&&buffered.transitionBytes==1515784&&buffered.transitionHits==17;
 ok&=reference.transitionHeads.empty()&&!reference.transitionBytes;
 printf("Transition audio: %d / %d starts without foreground I/O, %d matching, %d mixed buffers, %d gaps\n",
        starts,expected,matched,buffers,buffered.gaps());
 // A fast confirm can start a skill before there was a frame to
 // predict it. No access to the primary sound file is allowed here.
 const int nSkill=expected,mSkill=matched,bSkill=buffers;
 const u32 previousEffects=buffered.effectHits;
 for(const char* key:skillEffects)if(*key)run(key,3);
 printf("Skill audio: %d / %d starts without foreground I/O, %d matching, %d mixed buffers, %d gaps\n",
        starts-nSkill,expected-nSkill,matched-mSkill,buffers-bSkill,buffered.gaps());
 ok&=starts==27&&matched==27&&expected==27&&buffers-bSkill==3400&&
     buffered.effectHits==previousEffects+5&&buffered.transitionHits==22&&!buffered.misses&&!buffered.gaps();
 // A missed optional preload must still use the ordinary channel reader.
 // Evict the starts in the test instance and restore the foreground bank.
 const int beforeFallback=matched;
 buffered.transitionHeads.clear();
 if(!buffered.bank.open("sound"))return false;
 run("END_050_VOICE",1);run("bgm070",0);
 ok&=starts==29&&matched==29&&!buffered.gaps()&&!buffered.misses&&buffered.transitionHits==22;
 printf("Transition fallback: %d / %d matching, %d gaps\n",matched-beforeFallback,expected-27,buffered.gaps());
 const int skillFallback=matched;
 run("Trick_Doping",3);run("T_PLAYER_PUKEYKISS_A_SE",3);
 ok&=starts==31&&matched==31&&!buffered.gaps()&&!buffered.misses&&buffered.transitionHits==22;
 printf("Skill fallback: %d / %d matching, %d gaps\n",matched-skillFallback,expected-29,buffered.gaps());
 // Drive the same bounded queue used during the door and choice scenes.
 // Compare decoded samples and lip curves, with no foreground file.
 buffered.bank.file.close();
 const int n0=expected,m0=matched,b0=buffers;
 const u32 h0=buffered.hits;
 for(auto key:{"bgm010","DoorBell","SYS_NEWGAME_000","EVE_000_000","EVE_000_120","EVE_000_130"})
  buffered.prepare(key);
 for(int i=0;i<64;i++)buffered.pump();
 run("bgm010",0);run("DoorBell",2);run("SYS_NEWGAME_000",1);
 run("EVE_000_000",1);run("EVE_000_120",1);run("EVE_000_130",1);
 ok&=starts==expected&&matched==expected&&buffered.hits==h0+6&&!buffered.gaps()&&!buffered.misses;
 printf("Opening audio: %d / %d matching, %u ready, %d mixed buffers, %d gaps\n",
        matched-m0,expected-n0,buffered.hits-h0,buffers-b0,buffered.gaps());
 buffered.close();reference.close();
 return ok;
}
static void testStreaming(){
 static Sound streamed,reference;reference.streaming=false;
 assert(streamed.init(false)&&reference.init(false));
  assert(streamed.pages.open("sound"));streamed.readerReady=true;
  for(auto key:{"bgm010","FocusButton","EVE_000_000","bgm020-1","T_PRERENDER_OP_SC","bgm210","bgm070"}){
   streamed.prepare(key);streamed.pump();
  }
 int16_t a[Sound::Frames*2],b[Sound::Frames*2];
 long long frames=0;
 for(int i=0;i<20000;i++){
  for(Sound*t:{&streamed,&reference}){
   if(i==0)t->music("bgm010");
   if(i==11||i==5720||i==14038)t->voice("EVE_000_000");
   if(i==360)t->paused.store(true);
   if(i==582)t->paused.store(false);
   if(i==7320)t->music("bgm020-1");
   if(i==8380)t->music("bgm020-2",true);
   if(i==8640)t->music("bgm020-4",true);
   if(i==13648)t->play("T_PRERENDER_OP_SC",0,false);
   if(i==16792)t->music("bgm210");
   if(i==19457)t->music("bgm070",true);
   if(i%704==0)t->se("FocusButton");
  }
  int n=i%3==0?576:1024;
  streamed.pump();streamed.mix(a,n);reference.mix(b,n);
  assert(!memcmp(a,b,4*n));frames+=n;
  assert(streamed.track[streamed.bg].data.size()<=12+Sound::PageBytes*Sound::Slots);
 }
 // Four requests use the predictive cache. The two transition songs
 // are pinned, but synchronous bgm070 seeks must bypass the prefix.
 assert(streamed.prepared==4&&streamed.hits>=6&&streamed.effectHits==29);
 assert(streamed.transitionHits==1&&streamed.hits+streamed.transitionHits>=7);
 assert(streamed.hits+streamed.effectHits>30);
 assert(streamed.reads*Sound::PageBytes>400*16384&&!streamed.gaps()&&!streamed.misses);
 printf("music paging matched every sample for %.2f sec, %d reads, %d gaps\n",frames/48000.,streamed.reads.load(),streamed.gaps());
 streamed.close();reference.close();
}
static void testDuel(){
 Random gen;Profile p;Run r;Duel d;
 assert(p.stats().cap==15&&p.need(false)==30&&p.stats().lives==0&&p.coins==100);
 {
  Profile a;Run b;Duel test;Random seed;
  test.start(a,b,seed);
  assert(!test.count&&test.handMax==2&&test.cap==15&&test.fcap==6);
  assert(test.changeCost()==0);test.changes++;assert(test.changeCost()==10);
  auto price=[&](int x,int y,int z,int want,int extra,int base){
   test.bottles[0]=x;test.bottles[1]=y;test.bottles[2]=z;
   test.tallyBottles();
   assert(test.bonus==want&&test.special==extra&&test.base==base);
  };
  price(2,2,1,16,0,11);price(2,1,1,10,0,7);price(9,1,5,25,10,7);
  price(9,10,1,31,10,11);
  test.perk=2;price(2,2,5,48,5,11);price(4,4,5,72,5,19);
  test.perk=1;test.rules[0]=Triple;price(9,10,5,216,15,33);
  test.rules[0]=0;
  b.tier=3;test.choices[0]=LastCup;test.choices[1]=Limit;assert(test.ruleCost(b)==350);
  test.choices[0]=Triple;assert(test.ruleCost(b)==210);
  a.level=6;b.hard=1;b.tier=1;test.start(a,b,seed);
  assert(test.count==1&&test.handMax==4&&test.fcap==9&&test.cap==20&&a.need(true)==64);
  a.earn(1000);assert(a.coins==999);a.coins=1100;a.earn(1);assert(a.coins==1100);
  test.femme=5;test.player=5;test.fcap=6;test.cups[0].side=2;test.cups[1]={2,5,1,1,1};
  test.judge(a,b,seed);assert(test.reward==32&&test.result==Victory);
  for(int tier=1;tier<=5;tier++){
   b.tier=tier;b.challenge=tier==5;
   test.start(a,b,seed);
   for(int j=0;j<500;++j){
    test.rollRules(b,seed);
    assert(test.ruleCost(b)>0&&test.choices[0]&&test.choices[0]!=test.choices[1]);
   }
  }
  printf("PC levels, 7 offers, wallet, victory payout and 2500 weighted proposals passed\n");
 }
 {
  Save state;Profile& start=state.current.profile;
  const int cap=Profile::threshold(20,true);
  for(int points=0;points<=cap;points++){
   start=Profile{};start.coins=216;start.endings=17;start.addXP(points,false);
   assert(start.totalXP(false)==points&&state.valid());
   auto hard=start.atDifficulty(false,true);
   assert(hard.totalXP(true)==points&&hard.coins==216&&hard.endings==17);
   auto normal=hard.atDifficulty(true,false);
   assert(normal.level==start.level&&normal.xp==start.xp);
   if(normal.level==20)assert(!normal.visibleXP()&&normal.gaugeXP(false)==normal.gaugeLimit(false));
   if(points==252)assert(start.level==7&&start.xp==16&&hard.level==6&&hard.xp==30);
  }
  printf("Both difficulty tables, all %d experience balances preserved\n",cap+1);
 }
 assert(p.addXP(30+33,false)==1&&p.level==3&&p.xp==0);
 assert(p.addXP(5000,false)==2&&p.level==20&&p.need(false)==0);
 p.coins=100000;
 for(int i=0;i<SoulCount;i++){
  int n=0;do{assert(r.gainSoul(i,p));n++;}while(r.nextRank(i));
  assert(n==(i<=Gluttony?5:i==Ice||i==Dareka?3:1));
 }
 assert(r.keys==3&&r.maxDrunk(p)==100);
 for(int i=1;i<=10;i++)for(int l=1;l<=4;l++){
  d.start(p,r,gen);d.count=0;d.add(i);
  d.player=d.req(r,i,l);assert(d.levelFor(r,d.cards[0])==l);
  d.roll(p,r,gen);d.shuffle(p,gen);
  if(i==Smash||i==Check||i==Multiply||i==Flip){
   auto seed=gen.value;assert(!d.useCard(p,r,gen,0,-1));
   assert(seed==gen.value&&d.count==1&&!d.usedCards);
  }
  assert(d.useCard(p,r,gen,0,1));
  if(i==Flip){
   assert(d.coinGlass==1&&!d.choose(0,gen));
   bool devil=(l&1)!=0;
   assert(d.settleCoin(p,devil)&&d.cups[1].kind==(devil?4:3)&&d.cups[1].power==(devil?9:-3));
   assert(!d.settleCoin(p,!devil));
  }
  if(i==Cool)assert(d.cap==100-max(1,4-l));
  if(i==Check||i==Flip)assert(d.cups[1].known);
  if(i==Multiply)assert(d.cups[1].factor==l+1);
  if(i==Smash)assert(d.chosen==1&&d.cups[1].side==3&&!d.choose(0,gen));
  else{assert(d.choose(0,gen));if(d.needed>1)assert(d.choose(1,gen));}
  d.judge(p,r,gen);
  if(i==Kiss)assert(d.deltaP<=0);
  if(i==Smash)assert(d.drinkP==0);
  if(i==DoubleDrink)assert(d.drinkP==2);
  if(i==Bell&&l==4)assert(d.drinkF==2);
 }
 for(int id=1;id<=19;id++)if(id!=10){
  d.start(p,r,gen);d.choices[0]=id;d.acceptRules(p,gen);d.roll(p,r,gen);d.shuffle(p,gen);assert(d.has(id));
  if(id==EndTimes)for(auto&c:d.cups)assert(c.kind==3||c.kind==4);
  if(id==Sudden)for(auto&c:d.cups)assert(c.power>=5);
 }
 {
  Profile test;Random rng{0x817503ad};
  Duel hand;hand.add(Check);hand.add(DoubleDrink);hand.add(Cool);
  hand.choices[0]=Headache;
  Random expect=rng;int slot=expect.pick(3);int severity=1+expect.pick(4);
  hand.acceptRules(test,rng);assert(test.trophy(25));
  assert(hand.cards[slot].id==Hangover&&hand.cards[slot].lv==severity&&rng.value==expect.value);
 }
 r=Run{};p=Profile{};d.start(p,r,gen);d.player=14;d.femme=5;
 d.cups[0].side=1;d.cups[1].side=2;d.judge(p,r,gen);
 assert(d.result==Draw&&d.player==15&&d.femme==6);
 d.start(p,r,gen);d.count=0;d.player=2;d.cap=3;d.add(Cool);
 assert(d.useCard(p,r,gen,0,0)&&d.result==IceDeath);
 d.start(p,r,gen);d.choices[0]=LastCup;d.acceptRules(p,gen);d.cups[1]={2,12,1,2,1};d.judge(p,r,gen);assert(d.result==Continue&&d.femme==0);
 d.cups[1].power=16;d.judge(p,r,gen);assert(d.over&&d.result==Victory);
 // Three consecutive boards in the self-harm ending and the level 7
 // threshold in the long recording. No scripted correction between duels.
 r=Run{};p=Profile{};r.coolLoss=3;
 for(int opening:{12,6,3}){
  d.start(p,r,gen);assert(d.cap==opening);
  int n=opening==12?2:1;
  for(int j=0;j<n;j++){
   d.count=0;d.add(Cool);d.player=2;
   assert(d.useCard(p,r,gen,0,0)&&d.cap==opening-(j+1)*3);
  }
  if(opening==3){assert(d.result==IceDeath);break;}
  d.result=Victory;d.end(p,r);
 }
 r=Run{};p=Profile{};p.level=7;p.xp=53;r.coolLoss=2;r.soul[Dareka]=2;
 for(int i=Charity;i<=Prudence;i++)r.soul[i]=1;
 d.start(p,r,gen);assert(d.cap==39);
 for(int v:{28,18,16,16}){d.count=0;d.player=v;d.add(Cool);assert(d.useCard(p,r,gen,0,0));}
 assert(d.cap==32);d.result=Victory;d.xp=1;d.end(p,r);d.start(p,r,gen);
 assert(p.level==8&&d.cap==33&&r.coolLoss==9&&r.capBonus()==20);
 p.level=20;p.xp=0;
 assert(p.gaugeXP(false)==125&&p.gaugeLimit(true)==191&&p.xp==0);
 printf("cards, levels, rules, endings and draw passed\n");
}
static void simulate(){
 int turns=0,win=0,lose=0,tie=0;Random gen;
 for(int test=0;test<10000;test++){
  Profile p;Run r;Duel d;
  p.level=1+gen.pick(20);p.coins=gen.pick(2000);r.candles=p.stats().lives;
  r.hard=gen.pick(2);r.challenge=gen.pick(2);r.round=gen.pick(99)+1;
  r.tier=1+gen.pick(4);r.wins=gen.pick(4);
  for(int i=0;i<7;i++)r.soul[i]=gen.pick(5);
  r.soul[Dareka]=gen.pick(4);
  d.start(p,r,gen);
  do{
   if(d.ruleDue()){d.rollRules(r,gen);d.acceptRules(p,gen);}
   d.roll(p,r,gen);d.shuffle(p,gen);
   assert(d.count>=0&&d.count<=d.handMax);
   for(int i=d.count-1;i>=0;i--)if(d.status(p,r,i)==Usable&&gen.chance(67)){
    d.useCard(p,r,gen,i,gen.pick(3));
    if(d.coinGlass>=0)assert(d.settleCoin(p,gen.pick(2)));
   }
   if(!d.chosen){int j=gen.pick(3);assert(d.choose(j,gen));if(d.needed==2)assert(d.choose((j+1)%3,gen));}
   d.judge(p,r,gen);turns++;
   assert(d.drinkP+d.drinkF<=3&&d.drinkF>=1&&d.turn<500&&d.femme>=0&&d.player>=0);
   if(d.result!=Continue)break;
   d.deal(r,gen);while(d.count>d.handMax)d.drop(gen.pick(d.count));d.turnStart();
  }while(true);
  win+=d.result==Victory;lose+=d.result==Defeat;tie+=d.result==Draw;
  d.end(p,r);assert(p.coins>=0&&p.xp>=0&&p.level<=20);
 }
 printf("simulation %d turns, win %d loss %d draw %d\n",turns,win,lose,tie);
}
int main(){
 if(!transitionAudio())return 8;
 if(journalTest::cases())return 7;
 windowTest::run();testMovieBuffer();testMovieRuns();testMovieMasks();testFilmTransfer();
 testMixerBalance();timingTest::run();loadTest::run();deviceTest::run();testCoverage();testInput();testFramePreference();testJournal();testSaveWorker();testShortEffects();testAudio();testSoundBank();if(!testReaderPauses())return 2;testStreaming();testDuel();simulate();Texts t;assert(t.load());
 auto ids=t.keys;
 for(int k=0;k<int(Language::Count);k++){
  assert(t.load(Language(k))&&t.keys==ids&&ids.size()==1442);
  assert(!t.get("PSV_KEYS").empty()&&!t.get("PSV_SETTINGS_GUIDE").empty());
  assert(t.get("SYS_05BTN_TURN_010").find("{0}")!=string::npos);
 }
 printf("all passed, %zu game strings and %zu port labels per language\n",ids.size(),t.data.size()-ids.size());return 0;
}
