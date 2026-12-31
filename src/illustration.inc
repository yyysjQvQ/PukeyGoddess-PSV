// Read and expand large story pictures while the preceding line is visible.
// This worker has its own file cursor. Only Art::update creates GPU textures.
#ifdef __vita__
struct IllustrationWorker {
 SceUID wake=-1,thread=-1;
 std::atomic<bool> stop{false},complete{false};
 Bank input;
 WaveCache entrance;
 Bytes packed,pixels;
 int w=0,h=0,light=0;
 std::atomic<u32> requested{0};
 bool started=false,ok=false,art=false,solid=false;
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
 float unpackMs=0;
#endif
 static int run(SceSize,void* arg){
  auto& w=**static_cast<IllustrationWorker**>(arg);
  if(w.art)w.entrance.plan(w.input);
  while(!w.stop.load()){
   // Check for a queued picture between every two speculative reads.
   // Only the worker touches its file cursor. Posting an ordinary job
   // never waits for the full preload, even during a fast menu skip.
   if(w.entrance.pending()){
    if(sceKernelPollSema(w.wake,1)<0){w.entrance.readNext(w.input);continue;}
   }else if(sceKernelWaitSema(w.wake,1,nullptr)<0)break;
   if(w.stop.load())break;
   std::atomic_thread_fence(std::memory_order_acquire);
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
   u64 before=micros();
#endif
   w.ok=w.readImage();
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
   w.unpackMs=elapsed(before)*1000.f;
#endif
   w.complete.store(true,std::memory_order_release);
  }
  return 0;
 }
 bool init(bool scene=false){
  art=!scene;
  if(!input.open(scene?"materials":"art"))return false;
  wake=sceKernelCreateSema(scene?"PGST.grade":"PGST.picture",0,0,1,nullptr);
  if(wake<0)return false;
  thread=sceKernelCreateThread(scene?"PGST.bg":"PGST.art",run,scene?0x10000116:0x10000112,0x10000,0,0,nullptr);
  IllustrationWorker* self=this;
  started=thread>=0&&sceKernelStartThread(thread,sizeof(self),&self)>=0;
  return started;
 }
 bool readImage(){
  if(const auto* local=entrance.find(requested))packed=*local;
  else if(!input.bytes(requested,packed)||packed.size()<=8)return false;
  w=get16(packed.data());h=get16(packed.data()+2);
  if(w<1||w>2048||h<1||h>2048)return false;
  pixels.resize(w*h*4);
  if(!decompress(packed.data()+8,packed.size()-8,pixels.data(),pixels.size()))return false;
  if(art)lightMouth(requested,pixels.data(),w,h);
  else cabinetLight(requested,pixels.data(),w,h);
  if(light)applyActorLUT(pixels.data(),w*h,light);
  solid=!art&&Tex::opaquePixels(pixels.data(),w*h);
  return true;
 }
 void submit(u32 id,int stage=0){
  if(requested)return;
  light=stage;requested=id;
  complete.store(false,std::memory_order_release);
  std::atomic_thread_fence(std::memory_order_release);
  if(sceKernelSignalSema(wake,1)<0){ok=false;complete.store(true);}
 }
 ~IllustrationWorker(){
  if(started){
   stop.store(true);sceKernelSignalSema(wake,1);
   sceKernelWaitThreadEnd(thread,nullptr,nullptr);
  }
  if(thread>=0)sceKernelDeleteThread(thread);
  if(wake>=0)sceKernelDeleteSema(wake);
 }
};
#endif
bool Art::init(){
 if(!bank.open("art"))return false;
#ifdef __vita__
 auto *job=new IllustrationWorker;
 if(job->init())worker=job;
 else{delete job;log("Static pictures will load on demand");}
#endif
 return true;
}
void Art::releaseWorker(){
#ifdef __vita__
 delete static_cast<IllustrationWorker*>(worker);worker=nullptr;
#endif
}
void Art::update(){
#ifdef __vita__
 auto* job=static_cast<IllustrationWorker*>(worker);
 if(!job||!job->requested||!job->complete.load(std::memory_order_acquire))return;
 u32 id=job->requested,key=imageKey(id,job->light);
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
 // Report after completion on the render thread. Concurrent writes to
 // the test log could interleave the asset IDs of slow reads.
 if(job->unpackMs>25)log("Image unpack %08x %dx%d %.2f ms",id,job->w,job->h,job->unpackMs);
 u64 before=micros();
#endif
 if(!images.count(key)){
  if(job->ok){
#ifdef PGST_PREFETCH_TEST
   if(job->entrance.find(id))waveWarm.push_back(id);
#endif
   Sprite& s=images[key];
   if(uploadImage(s.t,id,job->pixels.data(),job->w,job->h,get32(job->packed.data()+4),false)){
    s.keepCard(id,job->pixels);
    s.last=frame;bytes+=s.t.w*s.t.h*4;peak=max(peak,bytes);prepared++;
   }else{forget();images.erase(key);failed=key;}
  }else failed=key;
 }
#if defined(PGST_TRANSITIONS) || defined(PGST_ENDURANCE)
 float ms=elapsed(before)*1000.f;
 if(ms>20)log("Image upload %08x %dx%d %.2f ms",id,job->w,job->h,ms);
#endif
 job->requested=0;
#endif
}
bool Art::prepare(u32 id,int look){
 int stage=actorStage(id,look);
 u32 key=imageKey(id,stage);
 auto it=images.find(key);
 if(it!=images.end()){it->second.last=frame;return true;}
 if(!bank.find(id))return true;
#ifdef __vita__
 if(worker&&failed!=key){
  static_cast<IllustrationWorker*>(worker)->submit(id,stage);
  return false;
 }
#endif
 int original=grade;grade=stage;
 get(id);grade=original;return true;
}
bool Art::anticipate(u32 id,int look){
#ifdef __vita__
 if(!worker||!bank.find(id))return true;
 int stage=actorStage(id,look);
 u32 key=imageKey(id,stage);
 auto found=images.find(key);
 if(found!=images.end()){found->second.last=frame;return true;}
 if(failed==key)return true;
 if(bytes<52u*1024*1024)static_cast<IllustrationWorker*>(worker)->submit(id,stage);
 return false;
#else
 (void)id;(void)look;return true;
#endif
}
