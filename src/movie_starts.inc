// Prepared initial frames and the three most frequently re-entered idle
// loops. Decoded by the exact same JPEG + alpha path used during playback.
// This optional CPU buffer is shared between the two movie streams.
#ifdef __vita__
struct FrameStarts{
 struct Slot{u32 pos,offset,bytes;};
 Slot slots[72]{};
 std::atomic<int> count{0};
 std::atomic<bool> stop{false};
 SceUID block=-1,thread=-1;
 u8* storage=nullptr;
 u32 used=0,limit=0;
 bool started=false;
 const u8* get(u32 pos,u32 bytes)const{
  int n=count.load(std::memory_order_acquire);
  for(int i=0;i<n;++i)if(slots[i].pos==pos&&slots[i].bytes==bytes)
   return storage+slots[i].offset;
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
 void load(){
  Bank input;
  if(!input.open("movie"))return;
  Bytes jpeg,rgba,mask;
  vector<Movie::Frame> frames;
  auto warm=[&](const char* name,bool all=false,int extra=0){
   const bool compact=extra&&tag(name)==tag("T_PRERENDER_TITLE");
   auto file=input.find(tag(name));
   Movie::Header h{};
   if(!file||stop.load()||!input.read(file->off,&h,sizeof(h))||!h.count||h.count>4096)return;
   u32 prefix=16+h.count*20;
   if(prefix>=file->sz)return;
   frames.resize((all||extra)?h.count:1);
   if(!input.read(file->off+16,frames.data(),frames.size()*20))return;
   for(const auto&f:frames){
    int i=count.load(std::memory_order_relaxed);
    if(stop.load()||i>=int(sizeof(slots)/sizeof(slots[0])))return;
    if(!f.w||!f.h||f.w>768||f.h>432||f.offset>=file->sz-prefix)return;
    u32 available=file->sz-prefix-f.offset;
    if(f.jpeg>available||f.mask>available-f.jpeg)return;
    // One full first picture per action is already resident. Extra
    // slots prefer the rapid hand changes without reducing resolution.
    if(extra&&h.keyed&&f.offset==frames[0].offset)continue;
    u32 pos=file->off+prefix+f.offset,n=u32(f.w)*f.h*(compact?1u:4u);
    if(n>limit-used||get(pos,n))continue;
    jpeg.resize(f.jpeg+f.mask);
    if(!input.read(pos,jpeg.data(),jpeg.size())||!decodePicture(jpeg.data(),f,rgba,mask,compact!=0))continue;
    memcpy(storage+used,rgba.data(),n);
    slots[i]={pos,used,n};used+=n;
    count.store(i+1,std::memory_order_release);
    sceKernelDelayThread(2000);
    if(extra&&--extra==0)break;
   }
  };
  for(auto name:{"T_FAM_YES_A_TYPEA","T_PRERENDER_DOOR_OPEN","T_FAM_STANDBY_A_TYPEA_MABATAKI",
       "T_FAM_SUGGEST_A_TYPEA","T_FAM_RESULT_A_TYPEA_02","T_FAM_WIN_A_TYPEB",
       "T_PLAYER_LIGHTER_A","T_PLAYER_PRAY_SOUL_A","T_EVENT_010_090",
       "T_FAM_YES_A_TYPEB","T_FAM_STANDBY_A_TYPEA_04","T_FAM_BOW_A"})warm(name);
  for(auto name:{"T_FAM_STANDBY_A_TYPEA_01","T_FAM_STANDBY_A_TYPEA_02",
       "T_FAM_STANDBY_A_TYPEA_03"})warm(name,true);
  for(auto name:{"T_FAM_SUGGEST_A_TYPEB","T_FAM_RESULT_A_TYPEB_02","T_FAM_YES_A_TYPEC",
       "T_PLAYER_ICEPICK_A","T_FAM_RESULT_A_TYPEC","T_PRERENDER_CRIME",
       "T_FAM_SUGGEST_A_TYPEC","T_FAM_STANDBY_A_TYPEB_02"})warm(name);
  for(auto name:{"T_PLAYER_TWOHAND_A","T_PLAYER_PRAY_A",
      "T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A","T_PLAYER_COINTOSS_A_01",
      "T_PLAYER_PUKEYKISS_A","T_PLAYER_RESETSHOT_A"})warm(name);
  indexMovies(input);
  const int whole=count.load();
  if(limit-used>=384u*216*4){
   // The double-hand cut changes five times in its first quarter second.
   // Warm the high-frequency starts after publishing the movie directory.
   warm("T_PLAYER_TWOHAND_A",false,5);
   warm("T_PRERENDER_TITLE",false,5);
   for(auto name:{"T_PLAYER_LIGHTER_A","T_PLAYER_ICEPICK_A","T_PLAYER_PRAY_A",
       "T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A",
       "T_PLAYER_COINTOSS_A_01","T_PLAYER_RESETSHOT_A"})warm(name,false,1);
  }
  log("Movie preload: %d surfaces, %.2f MiB, extra=%d",count.load(),used/1048576.f,count.load()-whole);
 }
 static int run(SceSize,void* arg){(**static_cast<FrameStarts**>(arg)).load();return 0;}
 ~FrameStarts(){
  if(started){stop.store(true);sceKernelWaitThreadEnd(thread,nullptr,nullptr);}
  if(thread>=0)sceKernelDeleteThread(thread);
  if(block>=0)sceKernelFreeMemBlock(block);
 }
};
static FrameStarts* starts=nullptr;
static bool preparedPicture(u32 pos,const Movie::Frame& f,Movie::Pixels& pixels,bool half){
 if(!starts)return false;
 u32 size=u32(f.w)*f.h*(half?1u:4u);
 auto* src=starts->get(pos,size);
 if(!src)return false;
 pixels={src,size};return true;
}
#endif
void Movie::prepareShared(){
#ifdef __vita__
 if(starts)return;
 auto* p=new FrameStarts;
 if(p->init())starts=p;else{delete p;log("Using streamed movie playback");}
#endif
}
void Movie::releaseShared(){
#ifdef __vita__
 delete starts;starts=nullptr;
#endif
}
