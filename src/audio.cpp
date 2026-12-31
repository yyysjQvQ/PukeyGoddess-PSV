#include "audio.hpp"
#ifdef __vita__
#include <vitasdk.h>
#else
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#endif
namespace pg {
static int diff[89][16],nextIndex[89][16];
static void tables(){
 constexpr int step[]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
 constexpr int change[]={-1,-1,-1,-1,2,4,6,8};
 for(int i=0;i<89;i++)for(int j=0;j<16;j++){
  int s=step[i],v=(s>>3)+((j&1)?s>>2:0)+((j&2)?s>>1:0)+((j&4)?s:0);
  diff[i][j]=(j&8)?-v:v;nextIndex[i][j]=clamp(i+change[j&7],0,88);
 }
}
int Sound::Channel::needPage(int&slot,int&left)const{
 if(!id||!stream.source||(!loop&&pos>=frames))return -1;
 const int here=pos>=frames?0:pos;
 const int step=(2048/channels-7)*Blocks,first=here/step;
 const int count=stream.pages(),limit=min(Slots,count);
 for(int k=0;k<limit;k++){
  int p=first+k;
  if(p>=count){if(!loop)break;p-=count;}
  if(stream.slot(p)>=0)continue;
  // Compare time to starvation in 24 kHz samples, not in pages.
  // The last page of a loop can contain as little as a single sample.
  left=k==0?0:p*step+(p<first?frames:0)-here;
  if(target==0&&ramp&&ramp<=left)return -1;
  for(int j=0;j<limit;j++){
   int old=stream.page[j];
   if(old<0||(old+count-first)%count>=limit){slot=j;return p;}
  }
  break;
 }
 return -1;
}
bool Sound::Channel::decode(int n){
 int at=n;
 if(stream.source){
  int i=stream.slot(n/Blocks);
  if(i<0){++gaps;return false;}
  at=i*Blocks+n%Blocks;
 }
 block=n;const u8* b=data.data()+12+at*1024;
 for(int ch=0;ch<channels;ch++){
  int sample=int16_t(get16(b+4*ch)),idx=min(int(b[4*ch+2]),88);
  pcm[ch]=int16_t(sample);int at=channels+ch;
  for(int p=4*channels+4*ch;p<1024;p+=4*channels){
   u32 code=get32(b+p);
   for(int q=0;q<8;q++){
    int c=code&15;code>>=4;
    sample=clamp(sample+diff[idx][c],-32768,32767);
    idx=nextIndex[idx][c];pcm[at]=int16_t(sample);at+=channels;
   }
  }
 }
 return true;
}
void Sound::Channel::start(Bytes& b,u32 name,bool repeat,int volume,int offset){
 ++generation;stream=Stream{};data.swap(b);id=name;block=-1;pos=offset;tail[0]=tail[1]=0;loop=repeat;
 channels=data.empty()?0:int(get32(data.data()));
 frames=data.empty()?0:int(get32(data.data()+4));
 if(pos>=frames)pos=0;
 target=volume;gain=repeat?0:volume;ramp=repeat?7200:0;
}
void Sound::Channel::fade(int to,int samples){ramp=samples;target=to;}
void Sound::Channel::mix(int* dst,int framesOut,int volume){
 if(!id)return;
 int per=2048/channels-7;
 while(framesOut>1){
  if(pos>=frames){if(loop)pos=0;else{id=0;return;}}
  int n=pos/per,at=pos-n*per;
  if(block!=n&&!decode(n))return;
  int run=min(min(framesOut/2,per-at),frames-pos);
  const int16_t* samples=pcm+at*channels;
  for(int i=0;i<run;i++){
   if(ramp){
    gain+=(target-gain)/ramp;
    if(--ramp==0){gain=target;if(!gain){id=0;return;}}
   }
   int amp=(volume*gain)>>8;
   int l=samples[0],r=samples[channels-1];samples+=channels;
   // Several quiet, coincident effects share one channel. The widened
   // products preserve polarity even at full volume and full sample level.
   dst[0]+=int((int64_t(l+tail[0])*amp)>>16);dst[1]+=int((int64_t(r+tail[1])*amp)>>16);
   dst[2]+=int((int64_t(l)*amp)>>15);dst[3]+=int((int64_t(r)*amp)>>15);dst+=4;
   tail[0]=int16_t(l);tail[1]=int16_t(r);
  }
  pos+=run;framesOut-=run*2;
 }
}
// The menu, cursor and table effects are tiny, but a synchronous seek
// for every press can stall exploration. Keep their original ADPCM bytes
// outside the request queue. Only the main thread accesses this cache.
void Sound::loadEffects(){
 const char* const names[]={
  "FocusButton","ClickButton","CancelSelected","Error",
  "MoveSlider","CheckButton","Opendialog","SwitchTab",
  "OpenInfoPanel","FocusGlass","FocusHand","ClickHand",
  "SelectGlass","PutGlass","Drinking","TrickCard_Lost",
  "Framein","TrickCardServe","SearchFocus","Memo_Open",
  "Book_Open","ArtNext","BottleChange","RotateBoard",
  "GainCoins","LoseCoins","RackDown","JudgeBottleSlotin",
  "CheersReaction","DoorIsLocked","CloseFamDoor","OpenMenu",
  "TextNext","Soul_Interact","ClickRightHand2","TrickCardVanish","TrickCardError",
  "Footstep_Bar_L","Footstep_Bar_R","Footstep_Toilet_L",
  "Footstep_Toilet_R","ExpGauge_Stop","ExpGauge_Loop",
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
 static_assert(sizeof(names)/sizeof(names[0])==70);
 effectBytes=effectHits=transitionBytes=transitionHits=0;
 effects.clear();transitionHeads.clear();
 if(!streaming)return;
 const u64 started=micros();
 struct Request{Bank::Entry source;bool prefix;};
 vector<Request> todo;
 todo.reserve(110);
 auto add=[&](u32 id,bool prefix=false){
  const auto* entry=bank.find(id);
  if(entry&&entry->sz>=1036&&entry->sz<=(prefix?16u*1024*1024:12u+42*1024))todo.push_back({*entry,prefix});
 };
 for(auto name:names)add(tag(name));
 // Score sounds are selected from a signed one-digit change in either column.
 for(int i=1;i<=9;++i){
  add(tag(fmt("Baccuhs_NumberUp_%d",i)));
  add(tag(fmt("Baccuhs_NumberDown_%d",i)));
 }
 // Fast card selection can begin in the same frame as focus. Keep
 // the starts of the longer effects too. The five short cues already
 // present above must not be stored twice.
 for(auto name:skillEffects)if(*name){
  const u32 id=tag(name);
  if(std::none_of(todo.begin(),todo.end(),[&](const Request& req){return req.source.id==id;}))add(id,true);
 }
 // On entry the voice, music and illustration can all start on the same
 // frame. Keep their compressed audio starts outside the predictive LRU.
 // Include the direct/skip path, which has no preceding line to warm them.
 for(int i=0;i<11;++i)add(tag(fmt("END_%03d_VOICE",i*10)),true);
 for(auto key:{"SitDown","EVE_000_030","bgm070","bgm160","bgm200","bgm210"})add(tag(key),true);
 std::sort(todo.begin(),todo.end(),[](const auto& a,const auto& b){return a.source.off<b.source.off;});
 effects.reserve(88);transitionHeads.reserve(22);
 for(const auto& req:todo){
  const auto& entry=req.source;
  const u32 n=req.prefix?min<u32>(entry.sz,12+PageBytes*Prepared):entry.sz;
  u32& used=req.prefix?transitionBytes:effectBytes;
  if(n+used>(req.prefix?1504u:1088u)*1024u)continue;
  Effect fx;
  fx.bytes.resize(n);
  if(!bank.read(entry.off,fx.bytes.data(),n))continue;
  fx.id=entry.id;used+=n;
  (req.prefix?transitionHeads:effects).push_back(std::move(fx));
 }
 // Reads are ordered by file offset. Lookups are ordered by entry id.
 for(auto* list:{&effects,&transitionHeads})
  std::sort(list->begin(),list->end(),[](const auto& a,const auto& b){return a.id<b.id;});
 log("Short effects: %u cached, %u bytes in %.2f ms including transitions",unsigned(effects.size()),effectBytes,elapsed(started)*1000.f);
 log("Transition audio: %u compressed starts, %u bytes",unsigned(transitionHeads.size()),transitionBytes);
}
static const Bytes* cachedSound(const vector<Sound::Effect>& list,u32 id){
 auto it=std::lower_bound(list.begin(),list.end(),id,[](const Sound::Effect& fx,u32 value){return fx.id<value;});
 return it!=list.end()&&it->id==id?&it->bytes:nullptr;
}
const Bytes* Sound::effect(u32 id)const{return cachedSound(effects,id);}
const Bytes* Sound::transitionHead(u32 id)const{return cachedSound(transitionHeads,id);}
// The page reader handles live channels before any optional requests.
// Requests are keyed by the actual bank entry. Guesses never advance a
// random stream and a late prediction falls back to the normal path.
void Sound::prepare(const string& key){
 if(!readerReady||key.empty()||!streaming)return;
 u32 id=tag(key);
 if(!bank.find(id)||effect(id)||transitionHead(id))return;
 lock();Head* target=nullptr;
 for(auto& h:starts){
  if(h.id==id){h.stamp=++clock;unlock();return;}
  if(h.mode!=2&&(!target||target->stamp>h.stamp))target=&h;
 }
 if(target){target->id=id;target->stamp=++clock;target->mode=1;}
 unlock();
}
void Sound::prepareOne(){
 Head* target=nullptr;
 lock();
 for(auto& h:starts)if(h.mode==1&&(!target||h.stamp<target->stamp))target=&h;
 if(target)target->mode=2;
 unlock();
 if(!target)return;
 auto e=pages.find(target->id);
 bool ok=false;
 if(e&&e->sz>=1036){
  u32 n=min<u32>(e->sz,12+PageBytes*Prepared);
  target->bytes.resize(n);
  ok=pages.read(e->off,target->bytes.data(),n);
 }
 lock();
 if(ok){target->mode=3;++prepared;}
 else{target->mode=0;target->id=target->stamp=0;}
 unlock();
}
const Bytes* Sound::peek(u32 id){
 if(!streaming||!id)return nullptr;
 if(const Bytes* bytes=transitionHead(id)){++transitionHits;return bytes;}
 if(!readerReady)return nullptr;
 // Only the main thread may recycle a completed request. The reader
 // writes exclusively to mode 2, so the returned storage stays stable
 // while play() copies it outside the audio lock.
 const Bytes* out=nullptr;
 lock();
 for(auto& h:starts)if(h.mode==3&&h.id==id){
  h.stamp=++clock;out=&h.bytes;++hits;break;
 }
 unlock();return out;
}
void Sound::pump(){
 // One bounded read per invocation. Give the channel with the least buffered
 // playback time priority, including dialogue over a well-buffered song.
 lock();
 Channel* chosen=nullptr;
 int soonest=0,p=-1,slot=-1;
 for(auto& c:track){
  int dest=-1,left=0,nextPage=c.needPage(dest,left);
  if(nextPage<0||(chosen&&left>=soonest))continue;
  chosen=&c;soonest=left;p=nextPage;slot=dest;
 }
 if(chosen){
  auto& c=*chosen;
  u32 source=c.stream.source,token=c.id,generation=c.generation;
  int n=c.stream.size(p);
  unlock();
  scratch.resize(PageBytes);
  bool ok=(readerReady?pages:bank).read(source+u32(p*PageBytes),scratch.data(),n);
  ++reads;
  lock();
  if(c.id==token&&c.generation==generation&&c.stream.source==source){
   if(ok){
    memcpy(c.data.data()+12+slot*PageBytes,scratch.data(),n);
    c.stream.page[slot]=p;
   }else{c.id=0;++misses;}
  }
  unlock();return;
 }
 unlock();
 if(readerReady)prepareOne();
}
void Sound::mix(int16_t* out,int n){
 if(!active.load(std::memory_order_relaxed)&&streaming&&!readerReady)pump();
 int dst[Frames*2]{};
 n=clamp(n&~1,0,Frames);
 lock();
 // Match the measured ratio of music, dialogue and effects. The stereo
 // backing in the original remains steady while a voice is playing.
 const bool hold=paused.load();
 const int bgv=volumes[0]*284/100,voice=volumes[1]*111/100,fx=volumes[2]*256/100;
 for(int i=0;i<Voices;i++){
  if(hold&&(i==2||i==3||(i<2&&!track[i].loop)))continue;
  track[i].mix(dst,n,i<2?(hold?bgv/2:bgv):((i==2||i==4)?voice:fx));
 }
 position.store(track[2].id?track[2].pos:0);
 unlock();
 for(int i=0;i<n*2;i+=2){
  const int left=dst[i],right=dst[i+1];
  const int peak=max(abs(left),abs(right));
  constexpr int knee=28672,top=32512,span=top-knee;
  if(peak<=knee){
   out[i]=int16_t(left);out[i+1]=int16_t(right);
  }else{
   // Smooth, unity-slope knee. Both channels receive the same gain.
   // The product is bounded by top * 32768, even for coincident hits.
   const int target=top-span*span/(peak-knee+span);
   const int factor=(target<<15)/peak;
   out[i]=int16_t((left*factor)>>15);out[i+1]=int16_t((right*factor)>>15);
  }
 }
}
void Sound::set(int m,int v,int e){lock();volumes[0]=clamp(m,0,100);volumes[1]=clamp(v,0,100);volumes[2]=clamp(e,0,100);unlock();}
float Sound::play(const string& key,int kind,bool loop,int level,bool sync){
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE) || defined(PGST_STRESS)
 u64 before=micros();
#endif
 u32 id=key.empty()?0:tag(key);
 if(kind==0&&song==id)return 0;
 if(kind==1){
  curve.clear();position.store(0);
  auto e=id?curves.find(id):nullptr;
  if(e&&e->off<=curveBank.size()&&e->sz<=curveBank.size()-e->off)
   curve.assign(curveBank.begin()+e->off,curveBank.begin()+e->off+e->sz);
  else if(e)curves.bytes(id,curve);
 }
 Bytes data;Stream stream;int offset=0;
 if(kind==0&&sync){lock();offset=track[bg].pos;unlock();}
 if(id){
  auto entry=bank.find(id);
  if(!entry||entry->sz<1036||entry->sz>16u*1024*1024){
   if(misses++<6)log("Unknown sound %s",key.c_str());
   return 0;
  }
  // Keep the game thread's cold read at most 64 KiB plus header.
  // A prepared start can supply twice that without touching the card.
  bool paged=streaming&&entry->sz>12+PageBytes*Cold;
  // Channel 3 carries the looping gauge and short skill clips.
  const Bytes* direct=(kind==2||kind==3)?effect(id):nullptr;
  u32 loaded=0;
  if(direct&&!paged&&direct->size()==entry->sz){
   data=*direct;++effectHits;
  }else{
   const u32 capacity=12+PageBytes*min<u32>(Slots,(entry->sz-12+PageBytes-1)/PageBytes);
   data.resize(paged?capacity:entry->sz);
   const Bytes* hot=offset?nullptr:peek(id);
   if(hot&&hot->size()==min<u32>(12+PageBytes*Prepared,entry->sz)){
    memcpy(data.data(),hot->data(),hot->size());loaded=u32(hot->size())-12;
   }else{
    // At a synchronised song change the exact offset depends on its
    // ADPCM header. All other starts use one contiguous bank read.
    loaded=paged?(offset?0:PageBytes*Cold):entry->sz-12;
    if(!bank.read(entry->off,data.data(),12+loaded)){++misses;return 0;}
   }
  }
  u32 ch=get32(data.data()),count=get32(data.data()+4),size=get32(data.data()+8);
  if((ch!=1&&ch!=2)||!count||size!=entry->sz-12||size%1024||count>(size/1024)*(2048/ch-7)){
   ++misses;return 0;
  }
  if(paged){
   if(offset>=int(count))offset=0;
   stream.source=entry->off+12;stream.blocks=int(size/1024);
   int first=offset/int(2048/ch-7)/Blocks;
   const int initial=loaded?int((loaded+PageBytes-1)/PageBytes):Cold;
   for(int i=0;i<initial;i++){
    int p=first+i;if(p>=stream.pages()){if(!loop)break;p-=stream.pages();}
    if(!loaded&&!bank.read(stream.source+u32(p*PageBytes),data.data()+12+i*PageBytes,stream.size(p))){
     ++misses;return 0;
    }
    stream.page[i]=p;++reads;
   }
  }
 }
 int volume=clamp(level,0,kind==2?300:100)*29000/100,idx=2;
 lock();
 if(kind==0){
  track[bg].fade(0,7200);bg^=1;idx=bg;song=id;
 }else if(kind==3||kind==4)idx=kind;
 else if(kind==2){
  idx=next;next=next==Voices-1?5:next+1;
 }
 track[idx].start(data,id,loop,volume,offset);track[idx].stream=stream;
 float duration=track[idx].frames/24000.f;
 unlock();
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE) || defined(PGST_STRESS)
 if(elapsed(before)>.02f)log("Sound %s start %.2f ms",key.c_str(),elapsed(before)*1000.f);
#endif
 return duration;
}
#ifdef __vita__
static SceUID audioThread=-1,readThread=-1;
static int pageOutput(SceSize,void* arg){
 auto& audio=**static_cast<Sound**>(arg);
 while(audio.active.load()){
  audio.pump();
  sceKernelDelayThread(21000);
 }
 return 0;
}
static int soundOutput(SceSize,void* arg){(*static_cast<Sound**>(arg))->thread();return 0;}
void Sound::thread(){
 int port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN,Frames,48000,SCE_AUDIO_OUT_MODE_STEREO);
 if(port<0){log("Audio output unavailable %08x",port);return;}
 int16_t samples[2][Frames*2]{};int i=0;
 while(active.load()){
  mix(samples[i]);
  if(sceAudioOutOutput(port,samples[i])<0)break;
  i^=1;
 }
 sceAudioOutOutput(port,nullptr);
 sceAudioOutReleasePort(port);
}
#else
static HANDLE audioThread=nullptr;
static DWORD WINAPI soundOutput(LPVOID arg){static_cast<Sound*>(arg)->thread();return 0;}
void Sound::thread(){
 WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,48000,192000,4,16,0};
 HWAVEOUT port=nullptr;
 if(waveOutOpen(&port,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)return;
 int16_t samples[3][Frames*2]{};WAVEHDR hdr[3]{};
 for(int i=0;i<3;i++){hdr[i].lpData=(LPSTR)samples[i];hdr[i].dwBufferLength=sizeof(samples[i]);waveOutPrepareHeader(port,hdr+i,sizeof(WAVEHDR));}
 int i=0;
 while(active.load()){
  if(hdr[i].dwFlags&WHDR_INQUEUE){Sleep(1);continue;}
  mix(samples[i]);if(waveOutWrite(port,hdr+i,sizeof(WAVEHDR)))break;i=(i+1)%3;
 }
 waveOutReset(port);
 for(auto &h:hdr)waveOutUnprepareHeader(port,&h,sizeof(WAVEHDR));
 waveOutClose(port);
}
#endif
bool Sound::init(bool output){
 tables();
 if(!bank.open("sound")||!curves.open("speech"))return false;
 // All dialogue envelopes together take less than 200 KiB. Cache the
 // contiguous table so switching phonemes never waits on the card.
 u32 end=0;
 for(const auto& e:curves.list)if(e.off<=1048576u&&e.sz<=1048576u-e.off)end=max(end,e.off+e.sz);
 curveBank.resize(end);
 if(end&&!curves.read(0,curveBank.data(),end))curveBank.clear();
 loadEffects();
 if(!output)return true;
 active.store(true);
#ifdef __vita__
 Sound* ptr=this;
 if(pages.open("sound")){
  readThread=sceKernelCreateThread("PGST.musicIO",pageOutput,0x10000108,0x10000,0,0,nullptr);
  if(readThread>=0){
   readerReady=true;
   if(sceKernelStartThread(readThread,sizeof(ptr),&ptr)<0){
    sceKernelDeleteThread(readThread);readThread=-1;readerReady=false;
   }
  }
 }
 if(!readerReady)log("Audio pages will load during game updates");
 audioThread=sceKernelCreateThread("PGST.audio",soundOutput,0x10000100,0x10000,0,0,nullptr);
 if(audioThread<0||sceKernelStartThread(audioThread,sizeof(ptr),&ptr)<0){log("Audio thread failed");return false;}
#else
 audioThread=CreateThread(nullptr,0,soundOutput,this,0,nullptr);
 if(!audioThread)return false;
#endif
 return true;
}
void Sound::close(){
 active.store(false);
#ifdef __vita__
 if(readThread>=0){sceKernelWaitThreadEnd(readThread,nullptr,nullptr);sceKernelDeleteThread(readThread);readThread=-1;}
 if(audioThread>=0){sceKernelWaitThreadEnd(audioThread,nullptr,nullptr);sceKernelDeleteThread(audioThread);audioThread=-1;}
#else
 if(audioThread){WaitForSingleObject(audioThread,INFINITE);CloseHandle(audioThread);audioThread=nullptr;}
#endif
 if(readerReady)log("Prepared sound starts %u, used %u",prepared,hits);
 if(effectBytes)log("Short effects: %u memory starts",effectHits);
 if(transitionBytes)log("Transition audio: %u memory starts",transitionHits);
 effects.clear();effectBytes=0;transitionHeads.clear();transitionBytes=0;
 readerReady=false;pages.close();bank.close();curves.close();
 for(auto& item:starts)item=Head{};
 curveBank.clear();
}
}
