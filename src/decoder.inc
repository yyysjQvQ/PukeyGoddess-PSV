// Decode into cached CPU memory. GXM texture uploads stay on the main thread.
static bool decodePicture(const u8* b,const Movie::Frame& f,Bytes& rgba,Bytes& alpha){
 size_t count=f.w*f.h;
 rgba.resize(count*4);
#ifdef __vita__
 if(!decodeJpeg(b,f.jpeg,rgba.data(),f.w,f.h))return false;
#else
 int iw=0,ih=0,c=0;u8* pixels=stbi_load_from_memory(b,f.jpeg,&iw,&ih,&c,4);
 if(!pixels||iw!=f.w||ih!=f.h){stbi_image_free(pixels);return false;}
 memcpy(rgba.data(),pixels,count*4);stbi_image_free(pixels);
#endif
 if(f.mask){
  alpha.resize(count);
  if(!decompress(b+f.jpeg,f.mask,alpha.data(),count))return false;
  for(size_t j=0;j<count;j++)rgba[j*4+3]=alpha[j];
 }
 return true;
}
#include "movie_starts.inc"
#ifdef __vita__
// One producer on the frame thread and one decoder. A semaphore is posted
// per slot in submission order. Only the producer advances head or count.
// The decoder can work three *distinct* pictures ahead during held frames.
struct PictureWorker {
 static constexpr int capacity=3;
 struct Slot{
  Movie::Frame frame{};
  u32 position=0;
  const u8* cached=nullptr;
  Bytes rgba;
  bool successful=false;
 };
 Slot queue[capacity];
 SceUID request=-1,ready=-1,thread=-1;
 Bank input;Bytes alpha,buffer;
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
   slot.successful=false;
   if(!w.cancel.load(std::memory_order_acquire)&&preparedPicture(slot.position,slot.frame,slot.rgba)){
    slot.successful=true;
   }else if(!w.cancel.load(std::memory_order_acquire)){
    const u8* b=slot.cached;
    if(!b){
     w.buffer.resize(slot.frame.jpeg+slot.frame.mask);
     if(w.input.read(slot.position,w.buffer.data(),u32(w.buffer.size())))b=w.buffer.data();
    }
    if(!w.cancel.load(std::memory_order_acquire))
     slot.successful=b&&decodePicture(b,slot.frame,slot.rgba,w.alpha);
   }
   std::atomic_thread_fence(std::memory_order_release);
   sceKernelSignalSema(w.ready,1);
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
 bool submit(const Movie::Frame& f,u32 pos,const u8* memory){
  if(count>=capacity)return false;
  auto& slot=queue[(head+count)%capacity];
  slot.frame=f;slot.position=pos;slot.cached=memory;
  std::atomic_thread_fence(std::memory_order_release);
  if(sceKernelSignalSema(request,1)<0)return false;
  count++;return true;
 }
 bool pop(Bytes* target){
  if(!count||sceKernelWaitSema(ready,1,nullptr)<0)return false;
  std::atomic_thread_fence(std::memory_order_acquire);
  auto& slot=queue[head];
  const bool success=slot.successful;
  if(target&&success)target->swap(slot.rgba);
  head=(head+1)%capacity;--count;
  return success;
 }
 void clear(){
  if(!count)return;
  // Do not release the source cache until all references are retired.
  cancel.store(true,std::memory_order_release);
  while(count)pop(nullptr);
  cancel.store(false,std::memory_order_release);
 }
 bool take(u32 pos,Bytes& pixels){
  for(int skip=0;skip<count;++skip)if(queue[(head+skip)%capacity].position==pos){
   // A slow frame can leave the clock two pictures ahead.
   for(int i=0;i<skip;i++)pop(nullptr);
   return pop(&pixels);
  }
  clear();return false;
 }
 void prefetch(const Movie& m,u32 n,bool loop,bool first=false){
  const u32 frames=m.head.count;
  if(!frames)return;
  int i=0;
  u32 last=first?0xffffffffu:m.entries[n].offset;
  for(u32 j=first?0:1;j<frames&&i<capacity;++j){
   if(!loop&&n+j>=frames)break;
   const auto& ahead=m.entries[(n+j)%frames];
   if(ahead.offset==last)continue;
   last=ahead.offset;
   u32 pos=m.base+ahead.offset;
   if(i<count){
    if(queue[(head+i)%capacity].position!=pos)break;
   }else if(!submit(ahead,pos,m.cache.empty()?nullptr:m.cache.data()+ahead.offset))break;
   i++;
  }
 }
 ~PictureWorker(){
  clear();
  if(started){
   stop.store(true);sceKernelSignalSema(request,1);
   sceKernelWaitThreadEnd(thread,nullptr,nullptr);
  }
  if(thread>=0)sceKernelDeleteThread(thread);
  if(request>=0)sceKernelDeleteSema(request);
  if(ready>=0)sceKernelDeleteSema(ready);
 }
};
#endif
