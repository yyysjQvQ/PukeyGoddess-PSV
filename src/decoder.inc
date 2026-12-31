// Only replace JPEG's fully opaque alpha bytes. Consecutive groups
// let the ARM scheduler overlap independent loads and byte stores.
template<bool opaqueSource=false> static void writeMask(u8* rgba,const u8* mask,size_t count){
#ifdef __vita__
 for(;count>=16;count-=16,rgba+=64,mask+=16){
  // JPEG RGBA is already opaque. Avoid touching a full cache line
  // if none of its sixteen alpha bytes need to change.
  if constexpr(opaqueSource){
   u32 words[4];memcpy(words,mask,16);
   if((words[0]&words[1]&words[2]&words[3])==0xffffffffu)continue;
  }
  auto v=vld4q_u8(rgba);v.val[3]=vld1q_u8(mask);vst4q_u8(rgba,v);
 }
#endif
 for(;count>=8;count-=8,rgba+=32,mask+=8){
  rgba[3]=mask[0];rgba[7]=mask[1];rgba[11]=mask[2];rgba[15]=mask[3];
  rgba[19]=mask[4];rgba[23]=mask[5];rgba[27]=mask[6];rgba[31]=mask[7];
 }
 for(size_t n=0;n<count;n++)rgba[n*4+3]=mask[n];
}
// An overlay can cover the table only after we have decoded and checked
// its alpha. Keep one small, exact compressed copy per decoder. This
// is a byte comparison, never a guess based on frame number or length.
struct CheckedAlpha{
 Bytes packet;
 size_t pixels=0;
 bool solid=false;
 bool same(const u8* b,size_t bytes,size_t count)const{
  return pixels==count&&bytes&&packet.size()==bytes&&!memcmp(packet.data(),b,bytes);
 }
 bool accept(const u8* b,size_t bytes,const Bytes& alpha){
  if(alpha.empty()||!std::all_of(alpha.begin(),alpha.end(),[](u8 v){return v==255;}))return false;
  if(bytes&&bytes<=2048){packet.assign(b,b+bytes);pixels=alpha.size();}
  solid=true;return true;
 }
};
// A 64 px scissor at 960 x 544 reaches less than 52 texels into a
// full 768 x 432 film. Include the linear footprint and rounding room.
// Check the actual decompressed mask, never an animation name or time.
static bool framedMask(const Bytes& alpha,size_t band=54){
 constexpr size_t width=768,height=432;
 if(band!=54&&band!=28)return false;
 if(alpha.size()!=width*height)return false;
 static constexpr auto whiteRow=[]{
  std::array<u8,768> row{};
  for(auto& v:row)v=255;
  return row;
 }();
 for(size_t y=0;y<height;++y){
  const auto* row=alpha.data()+y*width;
  if(y<band||y>=height-band){
   if(memcmp(row,whiteRow.data(),width))return false;
  }else if(memcmp(row,whiteRow.data(),band)||memcmp(row+width-band,whiteRow.data(),band))return false;
 }
 return true;
}
// While the hand frame moves into view it can already hide one
// 32-pixel tile on every edge. Check a 28-texel guard before clipping.
static u8 filmBorder(const Bytes& alpha){
 if(framedMask(alpha))return Tex::border;
 return framedMask(alpha,28)?Tex::narrowBorder:0;
}
// Decode into cached CPU memory. GXM texture uploads stay on the main thread.
static bool decodePicture(const u8* b,const Movie::Frame& f,Bytes& rgba,Bytes& alpha,bool half=false,CheckedAlpha* cover=nullptr,u8* border=nullptr){
 if(border)*border=0;
 if(cover)cover->solid=false;
 const size_t count=size_t(f.w)*f.h;
 // The title loop is the sole compact stream. Never accept a scaled
 // request for a masked picture, even from a stale worker slot.
 if(half&&(f.mask||((f.w|f.h)&1)))return false;
 rgba.resize(half?count:count*4);
#ifdef __vita__
 const int scale=half?2:1;
 if(!decodeJpeg(b,f.jpeg,rgba.data(),f.w/scale,f.h/scale,half))return false;
#else
 if(half)return false;
 int iw=0,ih=0,c=0;u8* pixels=stbi_load_from_memory(b,f.jpeg,&iw,&ih,&c,4);
 if(!pixels||iw!=f.w||ih!=f.h){stbi_image_free(pixels);return false;}
 memcpy(rgba.data(),pixels,count*4);stbi_image_free(pixels);
#endif
 if(f.mask){
  // The JPEG decoder supplies 255 in the alpha channel. An identical
  // verified mask would only write those same bytes.
  if(cover&&cover->same(b+f.jpeg,f.mask,count)){cover->solid=true;return true;}
  alpha.resize(count);
  if(!decompress(b+f.jpeg,f.mask,alpha.data(),count))return false;
  if(cover&&cover->accept(b+f.jpeg,f.mask,alpha))return true;
  if(border&&f.w==768&&f.h==432&&!f.x&&!f.y)*border=filmBorder(alpha);
  writeMask<true>(rgba.data(),alpha.data(),count);
 }
 return true;
}
#include "movie_starts.inc"
#ifdef __vita__
static bool handAction(u32 id);
// One producer on the frame thread and one decoder. A semaphore is posted
// per slot in submission order. Only the producer advances head or count.
// The decoder can work three *distinct* pictures ahead during held frames.
struct PictureWorker {
 static constexpr int capacity=3;
 struct Slot{
  Movie::Frame frame{};
  u32 position=0,base=0,size=0,film=0;
  Bytes rgba,lit;Movie::Pixels shared{};
  int light=0;
  bool successful=false,fill=false,half=false,stream=false,once=false,checkAlpha=false,solid=false;u8 border=0;
#ifdef PGST_VIDEO_TEST
  bool cached=false;
#endif
 };
 Slot queue[capacity];
 SceUID request=-1,ready=-1,thread=-1;
 Bank input;Bytes alpha,buffer;
 CheckedAlpha coverage;
 // The render thread only submits validated offsets. This one decoder
 // owns the file and the page map. A title/idle loop keeps its compressed
 // pages after wrap without forcing a whole-clip read on entry.
 static constexpr u32 pageBytes=64u*1024u,smallClip=1100u*1024u;
 static_assert((smallClip+pageBytes-1)/pageBytes<=32,"movie page bitmap");
 u32 pageBase=0,pageSize=0,validPages=0;
 Bytes pages;
 // A highlighted card usually leaves its foreground movie idle between
 // the third primed picture and the actual press. In that interval read
 // a bounded compressed prefix. Only this worker owns the bytes and file.
 // Never make the game or the GPU wait for a speculative request at a
 // card change: acknowledge the last picture before reading more data.
 static constexpr u32 actionLimit=ActionWindow::capacity;
 ActionWindow action;
#if defined(PGST_VIDEO_TEST) || defined(PGST_ENDURANCE)
 u32 openingHits=0;
#endif
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE)
 u32 prefixHits=0;
#endif
 std::atomic<u32> wanted{0};
#ifdef PGST_VIDEO_TEST
 std::atomic<u32> testComplete{0};
 std::atomic<int> testHits{0},testCold{0},testAhead{0};
#endif
 void anticipate(u32 base,u32 size,u32 first){
  const u32 end=min(size,actionLimit);
  if(!base||size<=smallClip||first>=end||wanted.load()!=base)return;
  if(!action.start(base,first))return;
  while(action.end<end&&wanted.load()==base&&!stop.load()){
   if(!action.extend(input,end,action.first))return;
  }
#ifdef PGST_VIDEO_TEST
  if(action.end==end)testComplete.store(base);
#endif
 }
 const u8* readFrame(const Slot& s){
  if(s.position<s.base||s.position-s.base>=s.size)return nullptr;
  u32 offset=s.position-s.base;
  if(!s.frame.jpeg||s.frame.jpeg>s.size-offset||s.frame.mask>s.size-offset-s.frame.jpeg)return nullptr;
  u32 n=s.frame.jpeg+s.frame.mask;
  if(starts){
   if(starts->ahead.copy(s.base,offset,n,buffer)){
#if defined(PGST_VIDEO_TEST) || defined(PGST_ENDURANCE)
    ++openingHits;
#endif
    return buffer.data();
   }
   if(const auto* raw=starts->ahead.get(s.base,offset,n)){
#ifdef PGST_VIDEO_TEST
    ++testHits;
#endif
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE)
    ++prefixHits;
#endif
    return raw;
   }
  }
  if(auto* bytes=action.get(s.base,offset,n,buffer)){
#ifdef PGST_VIDEO_TEST
   ++testHits;
#endif
   return bytes;
  }
  if(s.size>smallClip){
#ifdef PGST_VIDEO_TEST
   ++testCold;
#endif
   buffer.resize(n);
   return input.read(s.position,buffer.data(),n)?buffer.data():nullptr;
  }
  if(pageBase!=s.base||pageSize!=s.size){
   pageBase=s.base;pageSize=s.size;validPages=0;
   if(pages.empty())pages.resize(smallClip);
  }
  const u32 last=(offset+n-1)/pageBytes;
  for(u32 j=offset/pageBytes;j<=last;j++){
   if(validPages&(1u<<j))continue;
   const u32 start=j*pageBytes;
   if(cancel.load(std::memory_order_acquire)||
      !input.read(pageBase+start,pages.data()+start,min(pageBytes,pageSize-start)))return nullptr;
   validPages|=1u<<j;
  }
  return pages.data()+offset;
 }
#ifdef PGST_VIDEO_TEST
 int testPrepared=0;
#endif
 int head=0,count=0;
 bool started=false;
 std::atomic<bool> stop{false},cancel{false};
 static int run(SceSize size,void* ptr){
  auto& w=**static_cast<PictureWorker**>(ptr);
  int index=0;
  while(sceKernelWaitSema(w.request,1,nullptr)>=0){
   if(w.stop.load(std::memory_order_acquire))break;
   std::atomic_thread_fence(std::memory_order_acquire);
   auto& slot=w.queue[index];
   index=(index+1)%capacity;
   slot.successful=slot.solid=false;slot.border=0;slot.shared={};
#ifdef PGST_VIDEO_TEST
   slot.cached=false;
#endif
   if(!w.cancel.load(std::memory_order_acquire)&&preparedPicture(slot.position,slot.frame,slot.shared,slot.rgba,slot.half)){
    slot.successful=true;
#ifdef PGST_VIDEO_TEST
    slot.cached=true;
#endif
   }else if(!w.cancel.load(std::memory_order_acquire)){
    const u8* b=w.readFrame(slot);
    if(!w.cancel.load(std::memory_order_acquire)){
     CheckedAlpha* check=slot.checkAlpha?&w.coverage:nullptr;
     slot.successful=b&&decodePicture(b,slot.frame,slot.rgba,w.alpha,slot.half,check,handAction(slot.film)?&slot.border:nullptr);
     slot.solid=slot.successful&&check&&check->solid;
    }
   }
   // Grade only a private CPU copy. The producer may change lighting
   // before this slot is consumed. In that case the raw frame wins.
   if(slot.successful&&slot.light&&!w.cancel.load(std::memory_order_acquire)){
    size_t bytes=slot.shared.p?slot.shared.size():slot.rgba.size();
    if(bytes>slot.lit.capacity())Bytes(bytes).swap(slot.lit);
    else slot.lit.resize(bytes);
    applyActorLUT(slot.lit.data(),int(bytes/4),slot.light,slot.shared.p?slot.shared.data():slot.rgba.data());
   }else slot.light=0;
   // The slot belongs to the producer as soon as ready is posted.
   // Snapshot the request first and never touch the slot afterwards.
   const u32 base=slot.fill&&slot.successful?slot.base:0,sizeBytes=slot.size;
   const u32 next=slot.frame.offset+slot.frame.jpeg+slot.frame.mask;
   const u32 streamBase=slot.stream&&slot.successful?slot.base:0;
   std::atomic_thread_fence(std::memory_order_release);
   sceKernelSignalSema(w.ready,1);
   const u32 selected=w.wanted.load();
   const u32 start=(base||streamBase)&&starts?starts->ahead.until(base?base:streamBase):0;
   if(base&&selected==base)w.anticipate(base,sizeBytes,max(next,start));
   // The slot has already been published. A long skill or a rapid
   // selection may still need data beyond the primed part. Transfer
   // at most one chunk here. A miss always uses the direct file path.
   else if(streamBase&&!selected&&!w.stop.load()&&!w.cancel.load()){
    // Delay the next flash transfer until the resident prefix has
    // about two chunks left, and never fetch the same prefix twice.
    [[maybe_unused]] bool read=(next>=start||start-next<=2*ActionWindow::chunk)&&
     w.action.follow(w.input,streamBase,sizeBytes,max(start,next));
#ifdef PGST_VIDEO_TEST
    if(read)++w.testAhead;
#endif
   }
  }
  return 0;
 }
 bool init(){
  if(!input.open("movie"))return false;
  request=sceKernelCreateSema("PGST.prefetch",0,0,capacity,nullptr);
  ready=sceKernelCreateSema("PGST.image",0,0,capacity,nullptr);
  if(request<0||ready<0)return false;
  thread=sceKernelCreateThread("PGST.decode",run,0x10000110,0x18000,0,0,nullptr);
  PictureWorker* self=this;
  started=thread>=0&&sceKernelStartThread(thread,sizeof(self),&self)>=0;
  return started;
 }
 bool submit(const Movie::Frame& f,u32 pos,const Movie& m,int light,bool fill,bool once=false){
  if(light&&m.findPose(pos,f,light)>=0)light=0;
  return enqueue(f,pos,m.clip,m.base,m.size,light,m.reduced(f),fill,once);
 }
 bool enqueue(const Movie::Frame& f,u32 pos,u32 film,u32 base,u32 size,int light,bool half,bool fill,bool once){
  if(count>=capacity)return false;
  auto& slot=queue[(head+count)%capacity];
  slot.frame=f;slot.position=pos;slot.film=film;slot.base=base;slot.size=size;
  slot.fill=fill;slot.once=once;slot.half=half;
  slot.checkAlpha=film==tag("T_PLAYER_PUKEYKISS_A");
  slot.light=light;
  // Prepare all three immediate pictures before reading ahead on the
  // soul confirmation screen. Otherwise an early press can have to
  // wait for speculative I/O just to show the second picture.
  const bool prayer=film==tag("T_PLAYER_PRAY_SOUL_A")&&count+1==capacity;
  slot.stream=size>smallClip&&(handAction(film)||film==tag("T_PLAYER_PUKEYKISS_A")||prayer);
  std::atomic_thread_fence(std::memory_order_release);
  if(sceKernelSignalSema(request,1)<0)return false;
  count++;return true;
 }
 bool pop(Movie* target,bool* matched=nullptr,bool poll=false){
  if(!count||(poll?sceKernelPollSema(ready,1):sceKernelWaitSema(ready,1,nullptr))<0)return false;
  std::atomic_thread_fence(std::memory_order_acquire);
  auto& slot=queue[head];
  const bool success=slot.successful;
  if(target&&success){
#ifdef PGST_VIDEO_TEST
   testPrepared+=slot.cached;
#endif
   target->shared=slot.shared;
   if(!slot.shared.p)target->rgba.swap(slot.rgba);
   if(matched&&slot.light&&slot.light==target->grade&&slot.lit.size()==target->rawPixels().size()){
    target->a.swap(slot.lit);*matched=true;
   }
  }
  head=(head+1)%capacity;--count;
  return success;
 }
 bool retirePrediction(){
  if(!count)return true;
  // The render thread is the sole consumer. Collect all published
  // tickets atomically, or leave every slot intact if even one is busy.
  if(sceKernelPollSema(ready,count)<0)return false;
  std::atomic_thread_fence(std::memory_order_acquire);
  head=(head+count)%capacity;count=0;
  wanted.store(0);
  return true;
 }
 void clear(){
  wanted.store(0);
  if(!count)return;
  // Drain all submitted slots before reusing them for a new clip.
  cancel.store(true,std::memory_order_release);
  while(count)pop(nullptr);
  cancel.store(false,std::memory_order_release);
 }
 bool take(u32 pos,Movie& movie,bool& matched,bool& last,bool& solid,u8& border){
  if(wanted.load(std::memory_order_relaxed))wanted.store(0);
  for(int skip=0;skip<count;++skip)if(queue[(head+skip)%capacity].position==pos){
   // A slow frame can leave the clock two pictures ahead.
   for(int i=0;i<skip;i++)pop(nullptr);
   const int index=head;
   const bool ok=pop(&movie,&matched);
   solid=ok&&queue[index].solid;
   border=ok?queue[index].border:0;
   last=ok&&matched&&queue[index].once;
   return ok;
  }
  clear();return false;
 }
 void prefetch(const Movie& m,u32 n,bool loop,bool first=false,int hint=-1,bool actionPrime=false){
  const u32 frames=m.head.count;
  if(actionPrime)wanted.store(m.base);
  if(!frames)return;
  int i=0;
  const int light=m.head.keyed?(hint<0?m.grade:hint):0;
  u32 last=first?0xffffffffu:m.entries[n].offset;
  for(u32 j=first?0:1;j<frames&&i<capacity;++j){
   if(!loop&&n+j>=frames)break;
   const auto& ahead=m.entries[(n+j)%frames];
   if(ahead.offset==last)continue;
   last=ahead.offset;
   u32 pos=m.base+ahead.offset;
   if(i<count){
    if(queue[(head+i)%capacity].position!=pos)break;
   }else{
    // Do not fill the queue with another pass over a resident loop.
    // The consumer checks the actual position and grade on every hit.
    if(loop&&m.findPose(pos,ahead,light)>=0)break;
    if(!submit(ahead,pos,m,light,actionPrime&&i==capacity-1))break;
   }
   i++;
  }
 }
 ~PictureWorker(){
  clear();
  if(started){
   stop.store(true);sceKernelSignalSema(request,1);
   sceKernelWaitThreadEnd(thread,nullptr,nullptr);
#if defined(PGST_VIDEO_TEST) || defined(PGST_ENDURANCE)
   log("Opening packets from RAM: %u",openingHits);
#endif
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE)
   log("Action packets from RAM: %u",prefixHits);
#endif
  }
  if(thread>=0)sceKernelDeleteThread(thread);
  if(request>=0)sceKernelDeleteSema(request);
  if(ready>=0)sceKernelDeleteSema(ready);
 }
};
#endif
