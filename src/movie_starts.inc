// Prepared initial frames and the three most frequently re-entered idle
// loops. Decoded by the exact same JPEG + alpha path used during playback.
// This optional CPU buffer is shared between the two movie streams.
#ifdef __vita__
struct FrameStarts{
 static constexpr u32 streamBytes=8u*1024u*1024u;
 static constexpr const char* hands[]={
  "T_PLAYER_LIGHTER_A","T_PLAYER_TWOHAND_A","T_PLAYER_ICEPICK_A","T_PLAYER_PRAY_A",
  "T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A","T_PLAYER_COINTOSS_A_01",
  "T_PLAYER_PUKEYKISS_A","T_PLAYER_RESETSHOT_A"
 };
 struct Slot{u32 pos,offset,bytes,stored;};
 Slot slots[112]{};
 std::atomic<int> count{0};
 std::atomic<bool> stop{false};
 SceUID block=-1,thread=-1;
 u8* storage=nullptr;
 u32 used=0,limit=0;
 bool started=false;
 const Slot* get(u32 pos,u32 bytes)const{
  int n=count.load(std::memory_order_acquire);
  for(int i=0;i<n;++i)if(slots[i].pos==pos&&slots[i].bytes==bytes)
   return &slots[i];
  return nullptr;
 }
 bool init(){
  // Leave the system enough space for the scene, all GPU textures and
  // audio. A failed/low-memory allocation falls back to streamed decode.
  SceKernelFreeMemorySizeInfo mem{};mem.size=sizeof(mem);
  if(sceKernelGetFreeMemorySize(&mem)<0||mem.size_user<178*1024*1024)return false;
  // A fast double-tap may play a skill before the focus prefetch.
  // Additional skill openings only use the surplus above the previous
  // free-memory margin. Devices with tighter budgets keep streaming.
  u32 mb=mem.size_user/(1024*1024);
  limit=(mb>=199?min(38u,mb-175u):10u)*1024*1024;
  // Leave room for the six streaming textures and the optional pose
  // cache. On tighter devices use only space left in the existing block.
  if(mb>=240){
   constexpr u32 extra=5*1024u*1024u;
   block=sceKernelAllocMemBlock("PGST.motion",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,limit+extra,nullptr);
   if(block>=0)limit+=extra;
  }
  if(block<0)block=sceKernelAllocMemBlock("PGST.motion",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,limit,nullptr);
  void* ptr=nullptr;
  if(block<0||sceKernelGetMemBlockBase(block,&ptr)<0)return false;
  storage=static_cast<u8*>(ptr);
  // Optional system RAM only. Preserve at least the existing free-space
  // margin, including the larger pool for prepared pictures.
  if(mb>=248){
   constexpr u32 bytes=streamBytes;
   aheadBlock=sceKernelAllocMemBlock("PGST.stream",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,bytes,nullptr);
   void* buffer=nullptr;
   if(aheadBlock>=0&&sceKernelGetMemBlockBase(aheadBlock,&buffer)>=0&&buffer){
    ahead.attach(static_cast<u8*>(buffer),bytes);hasBuffer=true;
   }else if(aheadBlock>=0){
    sceKernelFreeMemBlock(aheadBlock);aheadBlock=-1;
   }
  }
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE)
  log("Compressed buffer: free before preload=%u MiB, capacity=%d MiB",mb,hasBuffer?8:0);
#endif
  thread=sceKernelCreateThread("PGST.cels",run,0x10000118,0x18000,0,0,nullptr);
  FrameStarts* self=this;
  started=thread>=0&&sceKernelStartThread(thread,sizeof(self),&self)>=0;
  return started;
 }
 // The two movie streams use the same immutable directory. Read it on
 // this existing I/O thread after the initial frames are available.
 // Publishing once prevents a reader seeing a vector during resize.
 struct Clip {
  Bank::Entry source;
  Movie::Header header{};
  vector<Movie::Frame> entries;
 };
 vector<Clip> directory;
 std::atomic<bool> published{false};
 const Clip* lookup(const Bank::Entry& file)const{
  if(!published.load(std::memory_order_acquire))return nullptr;
  for(const auto& item:directory)if(item.source.id==file.id&&item.source.off==file.off&&item.source.sz==file.sz)return &item;
  return nullptr;
 }
 void indexMovies(Bank& input){
  if(input.list.size()>128)return;
  directory.reserve(input.list.size());
  u32 bytes=0;
  for(const auto& file:input.list){
   if(stop.load())return;
   Movie::Header h{};
   if(file.sz<=sizeof(h)||!input.read(file.off,&h,sizeof(h))||!h.count||h.count>4096)continue;
   const u32 table=h.count*sizeof(Movie::Frame),prefix=sizeof(h)+table;
   if(prefix>=file.sz||bytes+prefix>256*1024)continue;
   Clip item{};item.source=file;item.header=h;
   item.entries.resize(h.count);
   if(!input.read(file.off+sizeof(h),item.entries.data(),table))continue;
   bytes+=prefix;
   directory.push_back(std::move(item));
  }
  published.store(true,std::memory_order_release);
#if defined(PGST_VIDEO_TEST) || defined(PGST_ENDURANCE)
  log("Movie index: %u headers and frame tables, %u bytes",unsigned(directory.size()),bytes);
#endif
 }
 // Let the normal decoder handle a late start, seek or failed transfer.
 // Only the existing movie preload thread will write this memory.
 MovieBuffer ahead;
 u32 opening=0;
 SceUID aheadBlock=-1;
 bool hasBuffer=false;
 std::atomic<bool> leftOpening{false};
#ifdef PGST_VIDEO_TEST
 std::atomic<bool> warmed{false};
#endif
 void prepareCompressed(Bank& input){
  if(!hasBuffer||!published.load(std::memory_order_acquire))return;
  auto locate=[&](u32 id)->const Clip*{
   const auto* file=input.find(id);
   return file?lookup(*file):nullptr;
  };
  if(!leftOpening.load())if(auto* info=locate(opening)){
   const u32 prefix=16+info->header.count*20;
   if(prefix<info->source.sz&&ahead.begin(info->source.off+prefix,info->source.sz-prefix)){
    while(!stop.load()&&!leftOpening.load()&&!ahead.drained()){
     int filled=ahead.pump(input);
     if(filled<0)break;
     if(!filled)sceKernelDelayThread(20000);
    }
   }
  }
  // An in-flight decoder copy owns its bytes until it returns. Only
  // the helper thread waits, even if an opening is skipped immediately.
  while(!ahead.retire())sceKernelDelayThread(500);
  if(stop.load())return;
  // Allow two further pictures per action when all results and drink
  // openings still fit. Size the complete set before reading any file.
  auto plan=[&](u32 handCount,bool load){
   u64 bytes=0;
   auto keep=[&](const char* name,u32 frames){
    if(stop.load())return;
    const Clip* p=locate(tag(name));
    if(!p||p->entries.empty())return;
    const u32 prefix=16+p->header.count*20;
    const u32 base=p->source.off+prefix,length=p->source.sz-prefix;
    const u32 count=min(frames,p->header.count);
    // Already decoded starts do not need a second copy.
    u32 first=0,end=0;
    bool need=false;
    for(u32 j=0;j<count;j++){
     const auto& f=p->entries[j];
     if(!Movie::fitsFrame(f.w,f.h)||f.offset>=length||!f.jpeg||
        f.jpeg>length-f.offset||f.mask>length-f.offset-f.jpeg)return;
     if(!need&&!get(base+f.offset,u32(f.w)*f.h*4)){first=f.offset;need=true;}
     end=max(end,f.offset+f.jpeg+f.mask);
    }
    if(need&&end>first){
     bytes+=end-first;
     if(load)ahead.keep(input,base,first,end-first);
    }
   };
   for(auto name:hands)keep(name,handCount);
   for(auto name:{"T_FAM_RESULT_A_TYPEA_02","T_FAM_RESULT_A_TYPEB_02","T_FAM_RESULT_A_TYPEC"})keep(name,4096);
   for(auto name:{"T_FAM_DRINK_A_TYPEA_01","T_FAM_DRINK_A_TYPEA_02"})keep(name,16);
   for(auto name:{"T_FAM_DRINK_A_KEY","T_FAM_DRINK_A_TYPEC_01","T_FAM_DRINK_A_TYPEC_02",
       "T_FAM_DRINK_B_TYPEA_01","T_FAM_DRINK_B_TYPEA_02"})keep(name,10);
   return bytes;
  };
  plan(plan(11,false)<=streamBytes?11:9,true);
#ifdef PGST_VIDEO_TEST
  warmed.store(true);
#endif
#if defined(PGST_VIDEO_TEST) || defined(PGST_STRESS) || defined(PGST_ENDURANCE)
  log("Compressed starts: %u records, %u bytes",ahead.records(),ahead.size());
#endif
 }
 void load(){
  Bank input;
  if(!input.open("movie"))return;
  Bytes jpeg,rgba,mask;

  vector<Movie::Frame> frames;
  auto warm=[&](const char* name,bool all=false,int extra=0){
   const bool compact=extra&&tag(name)==tag("T_PRERENDER_TITLE");
   // The default battle idle was already a zero-copy hit. Leave all
   // six cels directly addressable when the full pool is available.
   const bool direct=limit>=43u*1024*1024&&tag(name)==tag("T_FAM_STANDBY_A_TYPEA_01");
   auto file=input.find(tag(name));
   Movie::Header h{};
   if(!file||stop.load()||!input.read(file->off,&h,sizeof(h))||!h.count||h.count>4096)return;
   u32 prefix=16+h.count*20;
   if(prefix>=file->sz)return;
   const u32 first=tag(name)==tag("T_FAM_STANDBY_A_TYPEA_MABATAKI")?Movie::blinkFirst:0;
   if(first>=h.count)return;
   frames.resize((all||extra)?h.count-first:1);
   if(!input.read(file->off+16+first*20,frames.data(),frames.size()*20))return;
   u32 last=0xffffffffu;
   for(const auto&f:frames){
    if(f.offset==last)continue;
    last=f.offset;
    int i=count.load(std::memory_order_relaxed);
    if(stop.load()||i>=int(sizeof(slots)/sizeof(slots[0])))return;
    if(!Movie::fitsFrame(f.w,f.h)||f.x+f.w>h.w||f.y+f.h>h.h||f.offset>=file->sz-prefix)return;
    u32 available=file->sz-prefix-f.offset;
    if(f.jpeg>available||f.mask>available-f.jpeg)return;
    // One full first picture per action is already resident. Extra
    // slots prefer the rapid hand changes without reducing resolution.
    if(extra&&h.keyed&&f.offset==frames[0].offset)continue;
    u32 pos=file->off+prefix+f.offset,n=u32(f.w)*f.h*(compact?1u:4u);
    if(get(pos,n)||limit-used<n/8u||((!h.keyed||direct)&&n>limit-used))continue;
    jpeg.resize(f.jpeg+f.mask);
    if(!input.read(pos,jpeg.data(),jpeg.size())||!decodePicture(jpeg.data(),f,rgba,mask,compact!=0))continue;
    // A masked cel often has large regions of exactly the same RGBA.
    // Store these runs directly into the unused tail. No reader can
    // see them until the slot is published. Keep the streamed fallback.
    u32 room=limit-used;
    u32 size=h.keyed&&!direct?MovieRuns::store(storage+used,room,rgba.data(),n):0;
    if(!size){
     if(n>room)continue;
     memcpy(storage+used,rgba.data(),n);size=n;
    }
    slots[i]={pos,used,n,size};used+=size;
    count.store(i+1,std::memory_order_release);
    sceKernelDelayThread(2000);
    if(extra&&--extra==0)break;
   }
  };
  // If the full pool isn't available, a quick double press must not
  // block the frame thread on a hand movie's first file access.
  if(limit<38u*1024u*1024u)for(auto name:hands)warm(name);
  for(auto name:{"T_FAM_YES_A_TYPEA","T_PRERENDER_DOOR_OPEN","T_FAM_STANDBY_A_TYPEA_MABATAKI",
       "T_FAM_SUGGEST_A_TYPEA","T_FAM_RESULT_A_TYPEA_02","T_FAM_WIN_A_TYPEB",
       "T_PLAYER_LIGHTER_A","T_PLAYER_PRAY_SOUL_A","T_EVENT_010_090",
       "T_FAM_YES_A_TYPEB","T_FAM_STANDBY_A_TYPEA_04","T_FAM_BOW_A"})warm(name);
  for(auto name:{"T_FAM_SUGGEST_A_TYPEB","T_FAM_RESULT_A_TYPEB_02","T_FAM_YES_A_TYPEC",
       "T_PLAYER_ICEPICK_A","T_FAM_RESULT_A_TYPEC","T_PRERENDER_CRIME",
       "T_FAM_SUGGEST_A_TYPEC","T_FAM_STANDBY_A_TYPEB_02"})warm(name);
  for(auto name:{"T_PLAYER_TWOHAND_A","T_PLAYER_PRAY_A",
      "T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A","T_PLAYER_COINTOSS_A_01",
      "T_PLAYER_PUKEYKISS_A","T_PLAYER_RESETSHOT_A"})warm(name);
  // Reserve the first frame of the fast skills before spending the
  // remaining fixed budget on repeatable, higher resolution portraits.
  for(auto name:{"T_FAM_STANDBY_A_TYPEA_01","T_FAM_STANDBY_A_TYPEA_02",
       "T_FAM_STANDBY_A_TYPEA_03"})warm(name,true);
  warm("T_FAM_CHEERS_A_TYPEA_Still");
  warm("T_FAM_BOW_A",true);
  indexMovies(input);
  const int whole=count.load();
  if(limit-used>=384u*216*4){
   // The double-hand cut changes five times in its first quarter second.
   // Warm the high-frequency starts after publishing the movie directory.
   warm("T_PLAYER_TWOHAND_A",false,5);
   warm("T_PRERENDER_TITLE",false,5);
   // Two decoded cels let the subsequent read proceed without an
   // on-demand fetch even if the secondary buffer was unavailable.
   for(auto name:hands)if(tag(name)!=tag("T_PLAYER_TWOHAND_A"))warm(name,false,1);
  }
  // The eye closes over three distinct pictures. During the first
  // score movement the secondary decoder requests another three cels.
  warm("T_FAM_STANDBY_A_TYPEA_MABATAKI",true);
  warm("T_FAM_RESULT_A_TYPEA_02",false,3);
  log("Movie preload: %d surfaces, %.2f MiB, extra=%d, compressed=%d MiB",count.load(),used/1048576.f,count.load()-whole,hasBuffer?8:0);
  prepareCompressed(input);
 }
 static int run(SceSize,void* arg){(**static_cast<FrameStarts**>(arg)).load();return 0;}
 ~FrameStarts(){
  if(started){stop.store(true);sceKernelWaitThreadEnd(thread,nullptr,nullptr);}
  if(thread>=0)sceKernelDeleteThread(thread);
  if(aheadBlock>=0)sceKernelFreeMemBlock(aheadBlock);
  if(block>=0)sceKernelFreeMemBlock(block);
 }
};
static FrameStarts* starts=nullptr;
static bool preparedPicture(u32 pos,const Movie::Frame& f,Movie::Pixels& pixels,Bytes& buffer,bool half){
 if(!starts)return false;
 u32 size=u32(f.w)*f.h*(half?1u:4u);
 auto* src=starts->get(pos,size);
 if(!src)return false;
 const auto* data=starts->storage+src->offset;
 if(src->stored==size){pixels={data,size};return true;}
 // Expand into the worker's own buffer. A queued lighting change or an
 // in-flight texture never modifies the shared source.
 buffer.resize(size);
 if(!MovieRuns::load(buffer.data(),size,data,src->stored))return false;
 pixels={};return true;
}
#endif
void Movie::prepareShared([[maybe_unused]] u32 openingKey){
#ifdef __vita__
 if(starts)return;
 auto* p=new FrameStarts;p->opening=openingKey;
 if(p->init())starts=p;else{delete p;log("Using streamed movie playback");}
#endif
}
void Movie::releaseShared(){
#ifdef __vita__
 delete starts;starts=nullptr;
#endif
}
