// Included from movie.cpp inside pg so the independent path can call the
// very same Vita JPEG/alpha operations without going through the read queue.
int verifyVideo(Paint& paint){
 // Partial blocks, arbitrary start offsets, and untouched pixels before
 // and after the output. Check alpha independently of the movie worker.
 Bytes src(4100),dst(4100),ref(4100),a(1040);
 for(size_t j=0;j<src.size();j++)src[j]=u8(j*12347u+j/5);
 for(size_t j=0;j<a.size();j++)a[j]=u8(j*943u+5);
 for(int n:{0,1,2,3,7,8,15,16,17,31,32,63,64,65,112,239,254,255,256,257,511,1021}){
  for(int off=0;off<4;off++){
   dst=ref=src;
   for(int j=0;j<n;++j)ref[4*j+3+off]=a[j+off];
   writeMask(dst.data()+off,a.data()+off,n);
   if(ref!=dst)return 62;
   for(int light=0;light<=9;light++){
    dst=ref=src;
    applyActorLUT(ref.data()+off,n,light,src.data()+off);
    applyActorLUT(dst.data()+off,n,light);
    if(ref!=dst)return 63;
    for(int j=0;j<n;++j)if(ref[4*j+3+off]!=src[4*j+3+off])return 64;
   }
  }
 }
 log("Pixel kernels: 22 lengths x four alignments, mask, alpha, in-place and separate light.");
 Bank direct;
 if(!direct.open("movie"))return 23;
 int frames=0,seeks=0,clips=0,distinct=0;
 Bytes data,tmp,expect;
 Movie& m=paint.actor;Movie& second=paint.overlay;
 // Suppress drawing while preserving the decode, grade and upload paths.
 m.bottom=second.bottom=0;m.grade=second.grade=0;
 // A transparent span optimisation must never halve a card action.
 // Verify every source crop, seek, relight and alpha byte independently.
 {
  int halves=0,whole=0,visits=0,windows=0,restores=0;u64 fullBytes=0,uploadBytes=0;
  u64 saved=0;
  m.grade=0;
  for(const char* label:{"T_PLAYER_LIGHTER_A","T_PLAYER_TWOHAND_A","T_PLAYER_ICEPICK_A",
      "T_PLAYER_PRAY_A","T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A",
      "T_PLAYER_COINTOSS_A_01","T_PLAYER_RESETSHOT_A","T_PLAYER_PUKEYKISS_A"}){
   const u32 id=tag(label);
   const bool hands=id!=tag("T_PLAYER_PUKEYKISS_A");
   const auto* file=direct.find(id);
   Movie::Header hd{};
   if(!file||!direct.read(file->off,&hd,sizeof(hd))||hd.w!=768||hd.h!=432||hd.rate!=24000||!hd.count||hd.count>300)return 72;
   vector<Movie::Frame> fs(hd.count);
   const u32 prefix=sizeof(hd)+hd.count*sizeof(fs[0]);
   if(!direct.read(file->off+sizeof(hd),fs.data(),prefix-sizeof(hd)))return 73;
   auto visit=[&](u32 tick,bool fast,int level=0){
    u32 n=min(tick,hd.count-1);
    const auto& f=fs[n];
    const bool restore=m.partial&&!fast&&m.previous==f.offset;
    m.grade=level;
    m.play(paint.movies,id,(tick+.23f)*1000.f/hd.rate,false,0,0,W,H,white,0,fast);
    if(m.reduced(f))++halves;else ++whole;
    if(m.compact||halves||m.clip!=id||m.index!=int(n)||m.previous!=f.offset||m.loadedGrade!=level||
       memcmp(&hd,&m.head,sizeof(hd))||memcmp(&f,&m.entries[n],sizeof(f)))return false;
    int w=f.w,h=f.h;
    if(m.rawPixels().size()!=size_t(w*h*4)||m.uploadSource().size()!=m.rawPixels().size())return false;
    data.resize(f.jpeg+f.mask);expect.resize(w*h*4);tmp.resize(f.w*f.h);
    if(!direct.read(file->off+prefix+f.offset,data.data(),data.size())||
       !decodeJpeg(data.data(),f.jpeg,expect.data(),w,h,false)||
       !decompress(data.data()+f.jpeg,f.mask,tmp.data(),tmp.size()))return false;
    for(int i=0;i<w*h;++i)expect[i*4+3]=tmp[i];
    if(m.rawPixels()!=expect)return false;
    if(level)applyActorLUT(expect.data(),w*h,level);
    if(m.uploadSource()!=expect)return false;
    // Also verify what reached the actual GPU allocation. The reference
    // includes both bilinear neighbours outside each submitted triangle.
    Tex& t=m.visible?m.visible->tex:m.buffers[m.buf];
    if(m.partial){
     auto* span=filmMask(id,f);
     if(!fast||level||!hands||!span||m.visible)return false;
     for(int j=0;j<span->n;++j){
      const FilmPiece& a=filmPieces[span->begin+j];
      if(!gpu::matchesFilm(t,expect,w,h,max(0,4*a.left-2),max(0,4*a.top-2),
              min(w,4*a.right+2),min(h,4*a.bottom+2)))return false;
      ++windows;
     }
    }else{
     if(!gpu::matchesFilm(t,expect,w,h))return false;
     if(restore)++restores;
    }
    ++visits;return true;
   };
   if(!m.prime(paint.movies,id,0,-1,true))return 74;
   for(u32 n=0;n<hd.count;n++){
    const u64 was=m.trimSaved;
    if(!visit(n,true)){
     log("Action quality mismatch %s frame %u, %u bytes",label,n,unsigned(m.rawPixels().size()));
     return 75;
    }
    if(hands&&(!n||fs[n].offset!=fs[n-1].offset)){
     fullBytes+=fs[n].w*fs[n].h*4;uploadBytes+=m.rawPixels().size();saved+=m.trimSaved-was;
    }
   }
   for(u32 n:{hd.count/2,hd.count+1,2u,0u}){
    if(!visit(n,false)||!visit(n,true,3)||!visit(n,true)||!visit(n,false))return 76;
   }
  }
  if(visits!=1293||halves||whole!=visits||uploadBytes!=fullBytes)return 77;
  log("Action quality: %d RGBA matches, %d half, %d native, hand upload bytes %llu -> %llu",
    visits,halves,whole,(unsigned long long)fullBytes,(unsigned long long)(uploadBytes-saved));
  log("Film bounds: %d guarded windows, %d whole-frame restores, %llu saved",windows,restores,(unsigned long long)saved);
  if(windows<1000||restores<5||saved<fullBytes/4||saved>=fullBytes)return 106;
 }
 auto compare=[&](Movie& stream,u32 id,u32 raw,bool loop,int grade=0){
  if(!stream.head.count||stream.clip!=id)return false;
  auto n=loop?raw%stream.head.count:min(raw,stream.head.count-1);
  auto f=stream.entries[n];auto pos=stream.base+f.offset;
  stream.grade=grade;
  stream.play(paint.movies,id,(raw+.23f)*1000.f/stream.head.rate,loop,0,0,W,H);
  if(stream.index!=int(n)||stream.previous!=f.offset||stream.loadedGrade!=grade)return false;
  data.resize(f.jpeg+f.mask);
  if(!direct.read(pos,data.data(),data.size())||!decodePicture(data.data(),f,expect,tmp))return false;
  if(stream.rawPixels()!=expect){log("Source was modified %08x frame %u grade %d",id,n,grade);return false;}
  if(grade)applyActorLUT(expect.data(),int(f.w)*f.h,grade);
  if(stream.visible?!gpu::matchesFilm(stream.visible->tex,expect,f.w,f.h):stream.uploadSource()!=expect){log("Movie pixel mismatch %08x frame %u grade %d",id,n,grade);return false;}
  return true;
 };
 // Re-enter a six-cel loop under the same and different lighting.
 // Compare with fresh decodes, including held frames and backward seeks.
 // Only the cold pass should update the six image surfaces.
 {
  constexpr u32 idle=tag("T_FAM_STANDBY_A_TYPEA_01");
  constexpr u32 other=tag("T_FAM_STANDBY_A_TYPEA_02");
  const u32 initial=Tex::uploads;
  if(!m.open(paint.movies,idle))return 117;
  int visits=0;
  for(int k=0;k<4;++k){
   if(k==2&&!m.open(paint.movies,idle))return 117;
   for(int j=0;j<6;++j){
    const int n=(k==3?5-j:j)*8;
    if(!compare(m,idle,n,true,6)||!compare(m,idle,n+7,true,6))return 118;
    visits+=2;
   }
  }
  const u32 cold=Tex::uploads-initial;
  log("Repeated film: %d comparisons, %u distinct uploads",visits,cold);
  if(cold!=6)return 119;
  for(u32 clip:{idle,other,idle}){
   if(!m.open(paint.movies,clip))return 120;
   for(int n:{0,24,16,8,32,40})for(int light:{4,6,0,5,1,4}){
    if(!compare(m,clip,n,true,light))return 121;
    ++visits;
   }
  }
  log("Loop lighting: %d RGBA checks including grade changes and eviction",visits);
  m.grade=0;
 }
 // A quick press may start a skill without priming even its first three
 // pictures. After the first worker read, stay ahead of the playback head.
 int rapidChecks=0,rapidReads=0,rapidWorst=0,rapidHits=0,rapidAhead=0,prepared=0,unique=0;
 for(auto label:{"T_PLAYER_LIGHTER_A","T_PLAYER_TWOHAND_A","T_PLAYER_ICEPICK_A",
                 "T_PLAYER_PRAY_A","T_PLAYER_BELL_A","T_PLAYER_HAMMER_A",
                 "T_PLAYER_DOPING_A","T_PLAYER_RESETSHOT_A","T_PLAYER_PUKEYKISS_A"}){
  u32 id=tag(label);
  if(!second.open(paint.movies,id)||!second.decoder)return 100;
  auto* work=static_cast<PictureWorker*>(second.decoder);
  const int startAhead=work->testAhead.load();
  const int hits=work->testHits.load(),inlineFrames=second.syncs,miss=work->testCold.load();
  for(u32 n=0;n<second.head.count;n++){
   if(!compare(second,id,n,false,int((n/8)%6)))return 101;
   if(!n||second.entries[n-1].offset!=second.entries[n].offset){
    ++unique;if(second.shared.p)++prepared;
   }
   ++rapidChecks;
  }
  int cold=work->testCold.load()-miss,hit=work->testHits.load()-hits;
  log("Quick action %s cache=%d direct_reads=%d foreground=%d",label,hit,cold,second.syncs-inlineFrames);
  if(second.syncs-inlineFrames>1)return 102;
  rapidAhead+=work->testAhead.load()-startAhead;
  rapidReads+=cold;rapidHits+=hit;rapidWorst=max(rapidWorst,cold);
 }
 log("Quick actions: %d comparisons, %d hits, %d demand reads, worst %d",
     rapidChecks,rapidHits,rapidReads,rapidWorst);
 log("Quick action transfers: %d reads after frame delivery",rapidAhead);
 // Full hand frames can now hit the shared, decoded prefix. Every
 // distinct source must be accounted for exactly once across the
 // decoded prefix, compressed-page hits and on-demand reads.
 log("Action sources: %d shared, %d compressed, %d demand out of %d",prepared,rapidHits,rapidReads,unique);
 if(rapidAhead!=264||rapidChecks!=1103||unique!=674||prepared<9||
    rapidHits+rapidReads+prepared!=unique||rapidWorst>1)return 103;
 // A selected long action may exceed the worker's three MiB prefix.
 // Finish the initial prefetch before playback. Every subsequent picture
 // must still match a direct decode and allow a second pass after wrap.
 int misses=0,ahead=0;
 for(auto label:{"T_PLAYER_PRAY_A","T_PLAYER_PUKEYKISS_A"}){
  u32 id=tag(label);
  if(!second.prime(paint.movies,id,0,-1,true)||!second.decoder)return 91;
  auto* work=static_cast<PictureWorker*>(second.decoder);
  const u64 start=micros();
  while(work->testComplete.load()!=second.base&&elapsed(start)<6.f)sceKernelDelayThread(1000);
  if(work->testComplete.load()!=second.base||second.size<=PictureWorker::actionLimit)return 92;
  const int startAhead=work->testAhead.load();
  const int hits=work->testHits.load(),inlineFrames=second.syncs,miss=work->testCold.load();
  for(u32 n=0;n<second.head.count;n++){
   if(!compare(second,id,n,false,int((n/5)%6)))return 93;
  }
  int cold=work->testCold.load()-miss,hit=work->testHits.load()-hits;
  log("Long action %s frames=%u bytes=%u cache=%d direct_reads=%d foreground=%d",label,second.head.count,second.size,hit,cold,second.syncs-inlineFrames);
  if(second.syncs!=inlineFrames||hit<10)return 94;
  misses+=cold;ahead+=work->testAhead.load()-startAhead;
  for(u32 n:{0u,2u,second.head.count/2,second.head.count-1,4u,second.head.count-2})
   if(!compare(second,id,n,false,0))return 95;
 }
 log("Long action transfers: %d reads after frame delivery",ahead);
 if(misses||ahead!=95)return 96;
 log("Long actions: no demand reads after priming, 12 seek checks.");
 // Query all durations after publishing the movie index. The test
 // detaches the foreground handle only. The validation copy stays open.
 int indexedDurations=0;
 for(const auto& item:direct.list){
  Movie::Header h{};
  if(!direct.read(item.off,&h,sizeof(h))||!h.rate||!h.count)return 97;
  FileReader saved;paint.movies.file.swap(saved);
  float seconds=Movie::duration(paint.movies,item.id);
  paint.movies.file.swap(saved);
  if(seconds!=h.count*1000.f/h.rate)return 98;
  ++indexedDurations;
 }
 if(indexedDurations!=85||Movie::duration(paint.movies,tag("invalid-movie"))!=0)return 99;
 log("Movie index: %d durations without the foreground file and clocks identical",indexedDurations);
 // A stable light should be ready with the next picture. Change it in
 // the middle of a queue, then on a held picture. Pixels and original
 // alpha must agree even while the worker still has the old light.
 for(const char* label:{"T_FAM_CHEERS_A_TYPEA","T_FAM_DRINK_A_TYPEA_01","T_FAM_STANDBY_A_TYPEA_02"}){
  u32 id=tag(label);
  if(!m.prime(paint.movies,id,0,4))return 34;
  for(u32 n=0;n<m.head.count;n++){
   int light=n<m.head.count/2?4:6;
   if(!compare(m,id,n,false,light))return 35;
   if(n==m.head.count/3){
    int taken=m.hits+m.prepared+m.syncs;
    for(int q:{2,0,1,light})if(!compare(m,id,n,false,q))return 36;
    if(taken!=m.hits+m.prepared+m.syncs)return 37;
   }
  }
 }
 log("Worker light test: ready=%d fallback=%d",m.gradedAhead,m.gradedHere);
 if(m.gradedAhead<12)return 38;
 m.grade=0;
 // Once the index is available, a short loop, a skill and the title
 // should prime without reading compressed data on the render thread.
 for(const char* label:{"T_PRERENDER_TITLE","T_PLAYER_COINTOSS_A_01","T_FAM_STANDBY_A_TYPEA_09"}){
  auto id=tag(label);
  FileReader cursor;paint.movies.file.swap(cursor);
  bool ready=m.prime(paint.movies,id)&&m.cache.empty();
  paint.movies.file.swap(cursor);
  if(!ready){log("Foreground clip read %s",label);return 39;}
  for(u32 n=0;n<m.head.count+4;n++)if(!compare(m,id,n,true))return 40;
 }
 for(const auto& item:direct.list){
  u32 id=item.id;
  if(!m.prime(paint.movies,id))return 24;
  u32 prior=0xffffffff;
  for(u32 n=0;n<m.head.count;n++){
   if(!compare(m,id,n,false)){log("Movie forward failed %08x / %u",id,n);return 25;}
   if(m.previous!=prior)++distinct;
   prior=m.previous;frames++;
  }
  u32 c=m.head.count;
  // Reverse, wrap and step past the last frame. Simultaneously cancel and
  // reprime the other stream to stress cache lifetime on shot changes.
  u32 other=direct.list[(clips+12)%direct.list.size()].id;
  if(!second.prime(paint.movies,other))return 26;
  for(u32 at:{0u,2u,c-1,c,c+2,c/2,c/3,0u}){
   if(!compare(m,id,at,true))return 27;
   ++seeks;
  }
  if(!compare(m,id,c+3,false)||!compare(second,other,0,false))return 28;
  seeks+=2;
  if(m.head.keyed)for(int level:{1,2,3,4,5,6,0}){
   const int reads=m.hits+m.prepared+m.syncs;
   if(!compare(m,id,c/2,true,level))return 29;
   if(level!=1&&reads!=m.hits+m.prepared+m.syncs){log("Re-read held frame at light change");return 31;}
   ++seeks;
  }
  ++clips;
  if(clips%8==0)log("Video check %d clips, %d frames, %d seeks",clips,frames,seeks);
 }
 // A title picture can also be used in the opening. Exercise both
 // requests and assorted seeks, comparing every pixel to a fresh decode.
 {
  constexpr u32 id=tag("T_PRERENDER_TITLE");
  const auto* file=direct.find(id);
  if(!file)return 65;
  Movie::Header head{};
  if(!direct.read(file->off,&head,sizeof(head))||head.w!=768||head.h!=432||head.count!=90)return 66;
  Movie::Frame fs[90]{};
  if(!direct.read(file->off+sizeof(head),fs,sizeof(fs)))return 67;
  int checks=0,large=0,reduced=0;
  auto visit=[&](u32 tick,bool fast,bool repeat=true){
   auto n=repeat?tick%head.count:min(tick,head.count-1);
   const auto& f=fs[n];
   const bool half=fast&&repeat;
   auto pos=file->off+sizeof(head)+sizeof(fs)+f.offset;
   m.play(paint.movies,id,(tick+.23f)*1000.f/head.rate,repeat,0,0,W,H,white,0,fast);
   if(m.clip!=id||m.index!=int(n)||m.previous!=f.offset)return false;
   int w=half?384:768,h=half?216:432;
   if(m.rawPixels().size()!=size_t(w*h*4)||m.uploadSource().size()!=m.rawPixels().size())return false;
   data.resize(f.jpeg);expect.resize(w*h*4);
   if(!direct.read(pos,data.data(),f.jpeg)||!decodeJpeg(data.data(),f.jpeg,expect.data(),w,h,half))return false;
   if(m.rawPixels()!=expect)return false;
   ++checks;if(half)++reduced;else ++large;
   return true;
  };
  m.grade=0;
  if(!m.prime(paint.movies,id,0,0,false,true))return 68;
  int immediate=m.syncs;
  for(u32 n=0;n<94;n++)if(!visit(n,true))return 69;
  if(immediate!=m.syncs)return 70;
  for(u32 tick:{3u,31u,0u,89u,90u,177u}){
   if(!visit(tick,false)||!visit(tick,true)||!visit(tick,true,false))return 71;
  }
  log("Title quality: %d samples, %d half, %d native, all pixels equal to independent decode",checks,reduced,large);
 }
 // A primed toast, drink or loop must not block the frame thread on a
 // directory seek or full-clip read. The decoder owns its own file cursor.
 int primed=0;
 for(const char* name:{"T_FAM_CHEERS_A_TYPEA","T_FAM_CHEERS_A_TYPEB","T_FAM_CHEERS_A_TYPEC_01",
                       "T_FAM_CHEERS_A_TYPEC_02","T_FAM_DRINK_A_TYPEA_01","T_FAM_DRINK_B_TYPEA_01",
                       "T_FAM_STANDBY_A_TYPEA_01","T_FAM_STANDBY_A_TYPEA_02","T_FAM_STANDBY_A_TYPEA_03"}){
  u32 id=tag(name);
  if(m.clip==id&&!m.prime(paint.movies,tag("T_PRERENDER_OP_SC")))return 32;
  FileReader cursor;paint.movies.file.swap(cursor);
  bool ready=m.prime(paint.movies,id)&&m.cache.empty();
  paint.movies.file.swap(cursor);
  if(!ready||!compare(m,id,0,false)||!compare(m,id,m.head.count-1,false)){
   log("Priming required the foreground file: %s",name);return 33;
  }
  ++primed;
 }
 log("Movie metadata: %d primes without foreground file access, first and last RGBA matched",primed);
 // A held hand can read the remaining compressed action while the
 // decoder has no requests. Compare the raw frame, its alpha and the
 // relit copy, then interrupt queued actions without letting them finish.
 int warmChecks=0,fromCache=0;
 for(const char* label:{"T_PLAYER_LIGHTER_A","T_PLAYER_TWOHAND_A","T_PLAYER_HAMMER_A","T_PLAYER_PRAY_A"}){
  auto id=tag(label);
  if(!second.prime(paint.movies,id,0,-1,true)||!second.decoder)return 41;
  auto* work=static_cast<PictureWorker*>(second.decoder);
  const u64 start=micros();
  while(work->testComplete.load()!=second.base&&elapsed(start)<6.f)sceKernelDelayThread(1000);
  if(work->testComplete.load()!=second.base){log("Action preload timed out %s",label);return 42;}
  const int hits=work->testHits.load(),inlineFrames=second.syncs;
  for(u32 n=0;n<second.head.count;n++){
   if(!compare(second,id,n,false,int((n/5)%6)))return 43;
   ++warmChecks;
  }
  if(second.syncs!=inlineFrames||work->testHits.load()-hits<10)return 44;
  fromCache+=work->testHits.load()-hits;
 }
 for(int n=0;n<64;n++){
  u32 id=tag(n%2?"T_PLAYER_LIGHTER_A":"T_PLAYER_DOPING_A");
  if(!second.prime(paint.movies,id,0,-1,true))return 45;
  if(n%4==0)sceKernelDelayThread(2000);
  if(n%3==0&&!compare(second,id,n%10,false))return 46;
 }
 log("Skill prefetch: %d RGBA matches, %d cache hits, 64 focus changes",warmChecks,fromCache);
 m.bottom=second.bottom=H;
 log("VIDEO clips=%d frames=%d distinct=%d seeks=%d matched RGBA with direct decode",clips,frames,distinct,seeks);
 return clips==85&&frames==8500&&m.hits>3500?0:30;
}
