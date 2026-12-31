#pragma once
#include "base.hpp"
#include <atomic>
namespace pg {
// Indexed by the same card number for playback, preload and tests.
inline constexpr const char* skillEffects[]={
 "","Trick_Lighter","Trick_TwoHand","Trick_IcePick","Trick_DemonBlessing","Trick_Bell",
 "Trick_Hammer","Trick_Doping","Cointoss","T_PLAYER_PUKEYKISS_A_SE","Trick_ResetShot"
};
struct Sound {
 static constexpr int Frames=1024, Voices=10;
 // A 32 KiB page covers 1.356 s of stereo, twice as much in mono.
 // Reserve only as many pages as the recording needs, up to 384 KiB.
 // With live sound the Vita reader has its own file cursor. The mixer never
 // waits on the card. Host capture fills pages in lockstep with offline audio.
 static constexpr int Blocks=32, PageBytes=1024*Blocks, Slots=12, Cold=2, Prepared=4;
 static_assert(Cold<=Prepared&&Prepared<=Slots);
 struct Stream{
  u32 source=0;
  int blocks=0,page[Slots];
  Stream(){std::fill_n(page,Slots,-1);}
  int pages()const{return (blocks+Blocks-1)/Blocks;}
  int slot(int p)const{for(int j=0;j<Slots;j++)if(page[j]==p)return j;return -1;}
  int size(int p)const{return min(Blocks,blocks-p*Blocks)*1024;}
 };
 struct Channel{
  Bytes data;
  int channels=0,frames=0,block=-1,pos=0;
  int gain=0,target=0,ramp=0;
  int16_t pcm[4096]{},tail[2]{};
  bool loop=false;
  u32 id=0,generation=0;
  Stream stream;
  std::atomic<int> gaps{0};
  bool decode(int n);
  int needPage(int&slot,int&left)const;
  void start(Bytes&,u32 id,bool repeat,int volume,int offset);
  void fade(int to,int samples);
  void mix(int* dst,int frames,int volume);
 };
 Channel track[Voices];
 Bank bank,curves,pages;
 Bytes curve;
 std::atomic<int> position{0};
 std::atomic<bool> paused{false};
 int volumes[3]={65,100,80};
 u32 song=0;
 int bg=0,next=5;
 std::atomic_flag locked=ATOMIC_FLAG_INIT;
 std::atomic<bool> active{false};
 std::atomic<int> misses{0},reads{0};
 bool readerReady=false;
 bool streaming=true;
 Bytes scratch,curveBank;
 struct Effect{u32 id=0;Bytes bytes;};
 vector<Effect> effects,transitionHeads;
 u32 effectBytes=0,effectHits=0,transitionBytes=0,transitionHits=0;
 const Bytes* transitionHead(u32 id)const;
 void loadEffects();
 const Bytes* effect(u32 id)const;
 struct Head{u32 id=0,stamp=0;int mode=0;Bytes bytes;};
 Head starts[16];u32 clock=0,prepared=0,hits=0;
 void prepare(const string& key);
 void prepareOne();
 const Bytes*peek(u32 id);
 void pump();
 int gaps()const{int n=0;for(auto&c:track)n+=c.gaps;return n;}
 bool init(bool output);
 void close();
 void set(int music,int voice,int fx);
 float play(const string& key,int kind,bool loop=false,int level=100,bool sync=false);
 void music(const string& key,bool sync=false){play(key,0,true,100,sync);}
 float voice(const string& key){return play(key,1);}
 int mouth(float time)const{
  int i=active.load()?max(0,position.load()-900)/512:int(time*46.875f);
  return i>=0&&i<int(curve.size())?curve[i]:0;
 }
 int battleMouth(float time)const{
  // Preserve the original speech envelope. The battle pose opens through
  // the small mouth and holds it briefly on release. Use the mixer clock
  // during live playback, and continue the release after the voice ends.
  int head=active.load()?position.load():0;
  int i=head>0?max(0,head-900)/512:int(time*46.875f);
  if(i<0||i>=int(curve.size())+6)return 0;
  auto sample=[&](int n){return n>=0&&n<int(curve.size())?int(curve[n]):0;};
  bool open=true;
  for(int n=i-4;n<=i+2;n++)if(sample(n)<2){open=false;break;}
  if(open)return 2;
  for(int n=i-1;n>=i-6;n--)if(sample(n))return 1;
  return 0;
 }
 float se(const string& key,int v=100){return play(key,2,false,v);}
 float replay(const string& key){return play(key,4,false);}
 void stopReplay(){lock();if(track[4].id)track[4].fade(0,480);unlock();}
 void cinematic(const string& key){play(key,3,false);}
 void stopCinematic(){lock();if(track[3].id)track[3].fade(0,480);unlock();}
 void hush(){play("",1);}
 bool has(const string& key)const{return bank.find(tag(key))!=nullptr;}
 void mix(int16_t* out,int n=Frames);
 void thread();
 private:
 void lock(){while(locked.test_and_set(std::memory_order_acquire))sleepUs(80);}
 void unlock(){locked.clear(std::memory_order_release);}
};
}
