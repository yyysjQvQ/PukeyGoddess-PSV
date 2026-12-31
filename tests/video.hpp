// Included from movie.cpp inside pg so the independent path can call the
// very same Vita JPEG/alpha operations without going through the read queue.
int verifyVideo(Paint& paint){
 // A mask with even one partially transparent pixel must be composited.
 // Matching byte length or matching pixel count alone is insufficient.
 {
  CheckedAlpha test;
  const u8 a[]={0x00,0x33,0x42,0x18},b[]={0x00,0x33,0x43,0x18};
  Bytes mask(17,255);
  if(test.same(a,4,17)||!test.accept(a,4,mask)||!test.same(a,4,17)||test.same(b,4,17)||
     test.same(a,3,17)||test.same(a,4,16))return 201;
  for(unsigned i=0;i<mask.size();++i){
   mask[i]=254;if(test.accept(b,4,mask)||test.same(b,4,17))return 202;mask[i]=255;
  }
  Bytes large(2049,10);
  if(!test.accept(large.data(),large.size(),mask)||test.same(large.data(),large.size(),mask.size()))return 203;
  log("Mask proof: exact packet, 17 translucent positions, size, pixel count and retention bound passed");
 }
 // The 64 px scissor is permitted only with all four guard bands.
 // One translucent texel at the inside or outside edge forbids clipping.
 {
  Bytes mask(768*432,255);
  if(!framedMask(mask))return 246;
  for(unsigned i:{0u,53u,432u-54,431u}){
   for(unsigned x:{0u,53u,356u,768u-54,767u}){
    mask[i*768+x]=254;if(framedMask(mask))return 247;
    mask[i*768+x]=255;
   }
  }
  for(unsigned x:{0u,53u,768u-54,767u}){
   mask[208*768+x]=254;if(framedMask(mask))return 248;
   mask[208*768+x]=255;
  }
  mask[54*768+54]=0;
  if(!framedMask(mask))return 249;
  mask[30*768+210]=254;
  if(filmBorder(mask)!=32)return 251;
  for(unsigned i:{0u,27u,432u-28,431u}){
   mask[i*768+130]=254;if(filmBorder(mask))return 252;
   mask[i*768+130]=255;
  }
  for(unsigned x:{0u,27u,768u-28,767u}){
   mask[208*768+x]=254;if(filmBorder(mask))return 253;
   mask[208*768+x]=255;
  }
  mask.pop_back();if(filmBorder(mask))return 250;
  log("Hand guard: 24 single-texel changes, aperture and size passed");
 }
 // A normal skip switches the opening buffer to the short action starts.
 // Wait here only so that every compressed byte can be compared independently.
 if(starts&&starts->hasBuffer){
  starts->leftOpening.store(true);
  u64 begin=micros();
  while(!starts->warmed.load()&&elapsed(begin)<15.f)sceKernelDelayThread(1000);
  if(!starts->warmed.load()||starts->ahead.records()!=20)return 150;
  u32 matches=0,bytes=0;
  Bytes expected;
  for(const auto& item:starts->directory){
   const u32 offset=item.source.off+16+item.header.count*20;
   for(const auto& f:item.entries){
    const u32 size=f.jpeg+f.mask;
    auto* cached=starts->ahead.get(offset,f.offset,size);
    if(!cached)continue;
    expected.resize(size);
    if(!paint.movies.read(offset+f.offset,expected.data(),size)||memcmp(cached,expected.data(),size))return 151;
    ++matches;bytes+=size;
   }
  }
  log("Compressed source comparison: %u records, %u frame references, %u bytes",starts->ahead.records(),matches,bytes);
  if(matches<150||bytes<starts->ahead.size())return 152;
  if(starts->limit>=43u*1024u*1024u){
   // First meeting and the three common dialogue loops. Check every
   // distinct pixel buffer against an independent bank decode, including
   // the alpha and RGB hidden outside the actor silhouette.
   unsigned handStarts=0;
   for(auto label:{"T_PLAYER_LIGHTER_A","T_PLAYER_TWOHAND_A","T_PLAYER_ICEPICK_A",
        "T_PLAYER_PRAY_A","T_PLAYER_BELL_A","T_PLAYER_HAMMER_A","T_PLAYER_DOPING_A",
        "T_PLAYER_COINTOSS_A_01","T_PLAYER_PUKEYKISS_A","T_PLAYER_RESETSHOT_A"}){
    auto file=paint.movies.find(tag(label));
    auto item=file?starts->lookup(*file):nullptr;
    if(!item||item->entries.size()<11)return 182;
    const u32 base=file->off+16+20*item->header.count;
    for(int n=0;n<11;++n){
     const auto& f=item->entries[n];
     if(starts->get(base+f.offset,u32(f.w)*f.h*4)||starts->ahead.get(base,f.offset,f.jpeg+f.mask))++handStarts;
    }
   }
   log("Early hand references: %u/110 resident",handStarts);
   if(handStarts!=110)return 183;
   unsigned held=0,total=0;
   vector<int> plain,packed;
   auto median=[](vector<int>& v){std::sort(v.begin(),v.end());return v[v.size()/2];};
   Bytes packet,raw,alpha,expansion;
   for(auto label:{"T_FAM_STANDBY_A_TYPEA_01","T_FAM_STANDBY_A_TYPEA_02",
                   "T_FAM_STANDBY_A_TYPEA_03","T_FAM_BOW_A","T_FAM_CHEERS_A_TYPEA_Still"}){
    auto entry=paint.movies.find(tag(label));
    auto item=entry?starts->lookup(*entry):nullptr;
    if(!item)return 170;
    const u32 offset=item->source.off+16+item->header.count*20;
    vector<u32> seen;unsigned ready=0;
    for(const auto& f:item->entries){
     u32 pos=offset+f.offset,n=u32(f.w)*f.h*4;
     if(std::find(seen.begin(),seen.end(),pos)!=seen.end())continue;
     ++total;seen.push_back(pos);
     Movie::Pixels resident;
     if(!preparedPicture(pos,f,resident,expansion,false))continue;
     if(tag(label)==tag("T_FAM_STANDBY_A_TYPEA_01")&&!resident.p)return 175;
     auto* cached=resident.p?resident.p:expansion.data();
     packet.resize(f.jpeg+f.mask);
     if(!paint.movies.read(pos,packet.data(),packet.size())||
        !decodePicture(packet.data(),f,raw,alpha)||raw.size()!=n||memcmp(cached,raw.data(),n))return 171;
     vector<int> bank,cachedTime;
     for(unsigned iteration=0;iteration<5;iteration++){
      auto rawTime=[&](){
       const auto t=micros();
       bool ok=decodePicture(packet.data(),f,raw,alpha);
       bank.push_back(int(micros()-t));
       return ok&&raw.size()==n;
      };
      auto cacheTime=[&](){
       const auto t=micros();
       bool ok=preparedPicture(pos,f,resident,expansion,false);
       cachedTime.push_back(int(micros()-t));
       return ok&&(resident.p?resident.size():expansion.size())==n;
      };
      if(iteration%2?(!rawTime()||!cacheTime()):(!cacheTime()||!rawTime()))return 173;
      if(memcmp(resident.p?resident.p:expansion.data(),raw.data(),n))return 174;
     }
     plain.push_back(median(bank));packed.push_back(median(cachedTime));
     ++ready;++held;
    }
    log("Dialogue cache %s: %u/%u",label,ready,unsigned(seen.size()));
   }
   log("Dialogue frames resident: %u/%u, bytes=%u limit=%u",held,total,starts->used,starts->limit);
   if(held!=total||total!=28||starts->used>starts->limit)return 172;
   // Validate every published entry, not just the dialogue sample.
   // Look it up by bank position, and compare the entire expanded
   // payload with a fresh decode of those exact compressed bytes.
   u32 verified=0,expanded=0,compressed=0;
   for(int slotIndex=0;slotIndex<starts->count.load();++slotIndex){
    const auto& slot=starts->slots[slotIndex];
    if(slot.offset!=verified||verified>starts->used||!slot.stored||
       slot.stored>starts->used-verified||slot.stored>slot.bytes)return 176;
    verified+=slot.stored;expanded+=slot.bytes;compressed+=slot.stored!=slot.bytes;
    bool found=false;
    for(const auto& clip:starts->directory){
     const u32 base=clip.source.off+16+20*clip.header.count;
     if(slot.pos<base||slot.pos-clip.source.off>=clip.source.sz)continue;
     for(const auto& f:clip.entries){
      if(base+f.offset!=slot.pos)continue;
      Movie::Pixels resident;
      packet.resize(f.jpeg+f.mask);
      bool half=slot.bytes==u32(f.w)*f.h;
      if(half&&clip.source.id!=tag("T_PRERENDER_TITLE"))return 177;
      if(!paint.movies.read(slot.pos,packet.data(),packet.size())||
         !decodePicture(packet.data(),f,raw,alpha,half)||raw.size()!=slot.bytes||
         !preparedPicture(slot.pos,f,resident,expansion,half))return 178;
      if((resident.p?resident.size():expansion.size())!=slot.bytes||
         memcmp(raw.data(),resident.p?resident.p:expansion.data(),slot.bytes))return 179;
      found=true;break;
     }
     if(found)break;
    }
    if(!found)return 180;
   }
   if(verified!=starts->used||!compressed||expanded<verified||starts->count<79)return 181;
   log("Verified movie starts: %d surfaces (%u encoded) %u bytes stored, %u decoded",starts->count.load(),compressed,verified,expanded);
   log("Prepared dialogue timings: frames=%u passes=5 JPEG=%d us cached=%d us",held,median(plain),median(packed));
  }
 }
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
   // JCS_EXT_RGBA supplies 255 on every unmasked pixel. Include
   // opaque blocks, nearly-opaque blocks and unaligned short tails.
   for(int hole=-1;hole<16;++hole){
    dst=ref=src;
    Bytes coverage(n+off,255);
    for(int j=0;j<n;++j){
     if((j&15)==hole&&!(j&16))coverage[off+j]=u8(j%255);
     dst[off+4*j+3]=255;ref[off+4*j+3]=coverage[off+j];
    }
    writeMask<true>(dst.data()+off,coverage.data()+off,n);
    if(ref!=dst)return 154;
   }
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
 // Idle and blink use only the six actor textures plus the three
 // normal upload slots. The overlay never lends a surface.
 {
  int owned=0;u32 bytes=0;
  auto charge=[&](const Tex& t){if(t.handle){++owned;bytes+=t.w*t.h*4u;}};
  for(auto& t:m.buffers)charge(t);
  for(auto& p:m.poses)charge(p.tex);
  log("Actor surface budget: %d allocated, %u bytes",owned,bytes);
  if(owned!=9||bytes>17u*1024u*1024u)return 130;
  for(int i=0;i<3;++i){
   const auto* p=m.streamPose(i);
   if(!p||&p->image()!=&m.buffers[i]||p->tex.handle||second.streamPose(i))return 131;
  }
 }
 // Suppress drawing while preserving the decode, grade and upload paths.
 m.bottom=second.bottom=0;m.grade=second.grade=0;
 // A transparent span optimisation must never halve a card action.
 // Verify every source crop, seek, relight and alpha byte independently.
 {
  int clipped=0,patched=0,afterRelight=0,narrow=0;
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
    const bool droppingGrade=m.clip==id&&m.previous==f.offset&&m.loadedGrade!=0&&!level;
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
    Tex& t=m.visible?m.visible->image():m.buffers[m.buf];
    // Validate the tag carried by the uploaded generation, including
    // partial uploads. Byte equality alone cannot detect an unused scissor.
    if(hands&&fast&&w==768&&h==432&&!f.x&&!f.y){
     const u8 hasFrame=level?0:filmBorder(tmp);
     if(t.handBorder&&t.handBorder!=hasFrame)return false;
     narrow+=t.handBorder==Tex::narrowBorder;
     if(hasFrame&&m.partial){
      ++patched;
      if(t.handBorder)++clipped;
      else if(droppingGrade)++afterRelight;
      else {
       log("Missing action inset %s cel %u",label,n);
       return false;
      }
     }
    }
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
  log("Action inset: marked %d of %d opaque partial frames",clipped,patched);
  log("Action inset: live %d/%d, restored after relighting %d",clipped,patched-afterRelight,afterRelight);
  log("Action inset: %d verified narrow film frames",narrow);
  if(patched<100||clipped!=patched-afterRelight||narrow<60)return 217;
  if(windows<1000||restores<5||saved<fullBytes/4||saved>=fullBytes)return 106;
 }
 // A close-up can be clipped by the counter on one frame and revealed
 // on the next. Keep every bilinear neighbour on the GPU, including the
 // part below the current crop. A full quad must restore the whole image.
 {
  auto& v=second;
  u64 saved=v.trimSaved,total=0;
  unsigned masks=0,spans=0,restores=0,checks=0;
  vector<gpu::Quad> record;
  for(const char* label:{"T_FAM_CHEERS_A_TYPEB","T_FAM_DRINK_A_TYPEA_01",
                        "T_FAM_DRINK_B_TYPEA_02","T_FAM_DRINK_A_TYPEC_02","T_FAM_RESULT_A_TYPEB_02"}){
   const u32 id=tag(label);
   if(!v.open(paint.movies,id))return 204;
   for(u32 n=0;n<v.head.count;++n){
    const auto f=v.entries[n];
    if(n&&f.offset==v.entries[n-1].offset)continue;
    data.resize(f.jpeg+f.mask);
    if(!direct.read(v.base+f.offset,data.data(),data.size())||!decodePicture(data.data(),f,expect,tmp))return 205;
    v.grade=n%3==0?1:n%3==1?4:6;
    applyActorLUT(expect.data(),int(f.w)*f.h,v.grade);
    const auto at=(n+.1f)*1000/v.head.rate;
    auto sample=[&](float bottom,bool trim){
     v.bottom=bottom;record.clear();gpu::captureLayer=&record;
     v.play(paint.movies,id,at,false,0,0,W,H,white,0,trim);
     gpu::captureLayer=nullptr;
     ++checks;
     return v.clip==id&&v.index==int(n)&&v.previous==f.offset&&v.loadedGrade==v.grade&&
            !(v.uploadSource()!=expect)&&!v.visible&&record.size()==1;
    };
    if(!sample(401.5f,true))return 206;
    auto* span=filmMask(id,f);
    bool partial=v.partial;
    total+=u64(f.w)*f.h*4;
    Tex& image=v.buffers[v.buf];
    const auto upload=image.generation;
    if(partial){
     if(!span||record.front().film!=span)return 207;
     ++masks;
     for(int j=0;j<span->n;++j){
      const FilmPiece& a=filmPieces[span->begin+j];
      if(!gpu::matchesFilm(image,expect,f.w,f.h,max(0,4*a.left-2),max(0,4*a.top-2),
             min(int(f.w),4*a.right+2),min(int(f.h),4*a.bottom+2)))return 208;
      ++spans;
     }
    }else if(!gpu::matchesFilm(image,expect,f.w,f.h))return 209;
    if(!sample(H,true)||v.buffers[v.buf].generation!=upload||partial!=v.partial)return 210;
    if(!sample(H,false)||v.partial||!gpu::matchesFilm(v.buffers[v.buf],expect,f.w,f.h))return 211;
    if(partial)++restores;
   }
  }
  v.bottom=0;v.grade=0;saved=v.trimSaved-saved;
  log("Toast uploads: %u checks, %u masked, %u windows, %u restored, %llu -> %llu bytes",
      checks,masks,spans,restores,(unsigned long long)total,(unsigned long long)(total-saved));
  if(!checks||masks<20||spans<80||masks!=restores||saved<total/10||saved>total)return 212;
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
  if(stream.gpuOnly){
   if(!stream.visible||stream.rawPixels().p||stream.uploadSource().p)return false;
  }else if(stream.rawPixels()!=expect){log("Source was modified %08x frame %u grade %d",id,n,grade);return false;}
  if(grade)applyActorLUT(expect.data(),int(f.w)*f.h,grade);
  if(stream.visible?!gpu::matchesFilm(stream.visible->image(),expect,f.w,f.h):stream.uploadSource()!=expect){log("Movie pixel mismatch %08x frame %u grade %d",id,n,grade);return false;}
  return true;
 };
 // Re-enter a six-cel loop under the same and different lighting.
 // Compare with fresh decodes, including held frames and backward seeks.
 // Only the cold pass should update the six image surfaces.
 {
  constexpr u32 idle=tag("T_FAM_STANDBY_A_TYPEA_01");
  constexpr u32 other=tag("T_FAM_STANDBY_A_TYPEA_02");
  const u32 initial=Tex::uploads;
  const int loaded=m.hits+m.syncs+m.prepared;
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
  const int reads=m.hits+m.syncs+m.prepared-loaded;
  log("Repeated portrait: CPU frame acquisitions %d, cold frames 6",reads);
  if(reads!=6||!m.gpuOnly)return 124;
  // Exercise an uncached light while holding a texture without raw pixels.
  if(!compare(m,idle,7,true,2)||m.gpuOnly||
     m.hits+m.syncs+m.prepared-loaded!=7)return 125;
  if(!compare(m,idle,7,true,1)||m.hits+m.syncs+m.prepared-loaded!=7)return 126;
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
 // Exercise both directions of the shared surface hand-off. The
 // video test suppresses submissions, so emulate an outstanding
 // captured draw by keeping one pose referenced until the next cut.
 {
  constexpr u32 idle=tag("T_FAM_STANDBY_A_TYPEB");
  constexpr u32 blink=tag("T_FAM_STANDBY_A_TYPEA_MABATAKI");
  if(!m.open(paint.movies,idle))return 132;
  auto visit=[&](){
   for(u32 n=0;n<m.head.count;++n)if(!compare(m,idle,n,true,2))return false;
   return true;
  };
  if(!visit())return 133;
  const u32 warm=Tex::uploads;
  if(!visit()||Tex::uploads!=warm)return 134;
  auto* held=m.streamPose(0);
  auto* free=m.streamPose(1);
  if(!held->position||!free->position)return 135;
  const u32 pos=held->position;
  held->frame=gpu::frameSerial();held->submitted=true;
  m.buf=2;
  if(!m.open(paint.movies,blink)||!compare(m,blink,0,false)||m.buf!=1||
     held->position!=pos||free->position)return 136;
  if(!m.open(paint.movies,idle))return 137;
  int hit=0;
  for(u32 n=0;n<m.head.count;n++)if(pos==m.base+m.entries[n].offset){
   if(!compare(m,idle,n,true,2)||m.visible!=held||!m.gpuOnly)return 138;
   ++hit;
  }
  if(!hit)return 139;
  held->submitted=false;
  if(!visit()||Tex::uploads!=warm+2)return 140;
  log("Shared actor surfaces: eight poses, protected draw and one overwritten frame restored");
  m.grade=0;
 }
 // The idle take periodically cuts to the final six cels of the
 // authored blink, then back. Compare every cel against a fresh decode
 // and ensure neither version of the idle head kicks the other out.
 {
  constexpr u32 idle=tag("T_FAM_STANDBY_A_TYPEA_01");
  constexpr u32 blink=tag("T_FAM_STANDBY_A_TYPEA_MABATAKI");
  for(auto& p:m.poses)p.position=0;
  auto reads=[&](){return m.hits+m.syncs+m.prepared;};
  auto cycle=[&](int light){
   if(!m.open(paint.movies,idle))return false;
   for(u32 n=0;n<m.head.count;n+=8)if(!compare(m,idle,n,true,light))return false;
   if(!m.open(paint.movies,blink)||m.head.count!=Movie::blinkFirst+6)return false;
   for(u32 n=Movie::blinkFirst;n<m.head.count;++n){
    if(!compare(m,blink,n,false,light))return false;
    if(!m.visible||!m.visible->stream||m.visible->image().w!=Movie::streamWidth)return false;
   }
   return true;
  };
  for(int light:{6,5,0,6}){
   const u32 before=Tex::uploads;
   if(!cycle(light))return 217;
   const u32 warm=Tex::uploads;
   const int acquisitions=reads();
   if(!cycle(light)||!cycle(light))return 218;
   log("Idle and blink light=%d: %u initial, %u repeat uploads, %d extra CPU acquisitions",
       light,warm-before,Tex::uploads-warm,reads()-acquisitions);
   if(warm-before!=9||Tex::uploads!=warm||reads()!=acquisitions||!m.gpuOnly)return 219;
  }
  auto* last=m.streamPose(2);
  if(!last||m.visible!=last||!last->position)return 220;
  const u32 key=last->position;
  last->submitted=true;last->frame=gpu::frameSerial();
  m.buf=1;
  if(!m.open(paint.movies,blink)||!compare(m,blink,0,false)||m.buf!=0||last->position!=key)return 221;
  if(!compare(m,blink,47,false,6)||!m.gpuOnly||m.visible!=last)return 222;
  last->submitted=false;m.buf=1;
  if(!compare(m,blink,0,false)||m.buf!=2||last->position)return 223;
  // Simulate all slots being protected by outstanding draws. A retry
  // must reacquire even if the caller seeks to the old picture.
  for(int i=0;i<3;++i){
   auto* p=m.streamPose(i);p->submitted=true;p->frame=gpu::frameSerial();
  }
  auto uploads=Tex::uploads;
  m.play(paint.movies,blink,24.23f*1000.f/m.head.rate,false,0,0,W,H);
  if(m.index!=-1||Tex::uploads!=uploads)return 224;
  for(auto& p:m.poses)p.submitted=false;
  if(!compare(m,blink,0,false)||Tex::uploads!=uploads+1)return 225;
  if(!compare(m,blink,46,false,6)||m.visible!=last||Tex::uploads!=uploads+2)return 226;
  log("Blink handoff: protected, evicted, busy retry and restore OK");
  m.grade=0;
 }
 // The decoder may get ahead of a blink after every idle pose is
 // resident. Neither a changed light nor a cut may consume stale data.
 {
  constexpr u32 idle=tag("T_FAM_STANDBY_A_TYPEA_01");
  constexpr u32 blink=tag("T_FAM_STANDBY_A_TYPEA_MABATAKI");
  constexpr u32 other=tag("T_FAM_STANDBY_A_TYPEA_02");
  auto* work=static_cast<PictureWorker*>(m.decoder);
  auto prepare=[&](){
   for(auto& p:m.poses)p.position=0;
   if(!m.open(paint.movies,idle))return false;
   for(u32 n=0;n<m.head.count;n+=8)if(!compare(m,idle,n,true,6))return false;
   if(work->count)return false;
   m.anticipateBlink(paint.movies);
   int waiting=work->count;
   m.anticipateBlink(paint.movies);
   return waiting==work->count;
  };
  if(!prepare())return 227;
  const int queued=work->count;
  const int prepared=m.gradedAhead,here=m.gradedHere;
  if(!m.open(paint.movies,blink))return 228;
  for(u32 n=Movie::blinkFirst;n<m.head.count;n++)if(!compare(m,blink,n,false,6))return 229;
  log("Blink lead: %d queued, %d prepared lighting, %d foreground",queued,m.gradedAhead-prepared,m.gradedHere-here);
  if(queued!=3||m.gradedAhead-prepared!=3||m.gradedHere!=here)return 230;
  if(!m.open(paint.movies,idle)||!compare(m,idle,0,true,6))return 231;
  m.anticipateBlink(paint.movies);
  if(work->count)return 232;
  // A cut cancels the forecast. Seeking past the first cel under a
  // new light must still match the direct CPU source byte for byte.
  if(!prepare()||!m.open(paint.movies,other)||work->count||!compare(m,other,8,true,4))return 233;
  if(!prepare()||!m.open(paint.movies,blink)||!compare(m,blink,44,false,2)||
     !compare(m,blink,46,false,2)||!compare(m,blink,0,false,2))return 234;
  log("Blink forecast: no duplicates, cancelled cut, seek and changed lighting OK");
  m.grade=0;
 }
 // Relighting the same held frame should consume a ready worker
 // copy even if the neutral CPU source happens to be present. After
 // a partial eviction a resident frame should prime its missing neighbour.
 // The chooser also uses poses 02 and 03, with their own bank offsets.
 for(auto name:{"T_FAM_STANDBY_A_TYPEA_01","T_FAM_STANDBY_A_TYPEA_02","T_FAM_STANDBY_A_TYPEA_03"}){
  const u32 idle=tag(name);
  auto* work=static_cast<PictureWorker*>(m.decoder);
  for(auto& p:m.poses)p.position=0;
  if(!m.open(paint.movies,idle))return 235;
  for(u32 n=0;n<m.head.count;n+=8)if(!compare(m,idle,n,true,6))return 236;
  if(m.gpuOnly||work->count)return 237;
  m.prepareHeldLight(40.25f/24.f,4);
  if(work->count!=1)return 238;
  // Wait only in the test. The live render never waits to relight a
  // frame with a valid raw copy. Return the ticket for the real consumer.
  if(sceKernelWaitSema(work->ready,1,nullptr)<0||sceKernelSignalSema(work->ready,1)<0)return 239;
  const int was=m.gradedAhead,here=m.gradedHere;
  if(!compare(m,idle,40,true,4))return 240;
  const bool ready=m.gradedAhead==was+1&&m.gradedHere==here;
  if(!m.open(paint.movies,idle))return 241;
  auto& next=m.entries[8];const u32 pos=m.base+next.offset;
  const auto missing=m.findPose(pos,next,6);
  if(missing<0)return 242;
  m.poses[missing].position=0;
  if(!compare(m,idle,0,true,6)||!m.gpuOnly)return 243;
  bool pending=work->count==1&&work->queue[work->head].position==pos;
  const int advance=m.gradedAhead;
  if(!compare(m,idle,8,true,6))return 244;
  log("Held light: prepared=%d neighbour queued=%d recovered=%d clip=%s",ready,pending,m.gradedAhead-advance,name);
  if(!ready||!pending||m.gradedAhead!=advance+1)return 245;
  m.grade=0;
 }
 // The soul purchase film is longer than the small-clip cache. It
 // starts either as a preview on the choice screen or on a quick press.
 // No more than the first queue's worth should need a direct file read.
 for(bool preview:{true,false}){
  constexpr u32 pray=tag("T_PLAYER_PRAY_SOUL_A");
  if(!second.open(paint.movies,pray)||!second.decoder)return 192;
  auto* work=static_cast<PictureWorker*>(second.decoder);
  const int cold=work->testCold.load(),hits=work->testHits.load(),ahead=work->testAhead.load();
  const int before=second.syncs;
  if(preview&&!second.prime(paint.movies,pray))return 193;
  for(u32 n=0;n<second.head.count;n++)if(!compare(second,pray,n,false))return 194;
  int reads=work->testCold.load()-cold,used=work->testHits.load()-hits;
  log("Soul purchase preview=%d frames=%u reads=%d buffered=%d transfers=%d foreground=%d",
      int(preview),second.head.count,reads,used,work->testAhead.load()-ahead,second.syncs-before);
  if(second.syncs-before>1||reads>PictureWorker::capacity||used<45)return 195;
  // A new card selection may repurpose the same window and decoder.
  constexpr u32 other=tag("T_PLAYER_TWOHAND_A");
  if(!second.open(paint.movies,other)||!compare(second,other,0,false))return 196;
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
  const int priorReady=work->testPrepared+second.prepared;
  const int hits=work->testHits.load(),inlineFrames=second.syncs,miss=work->testCold.load();
  for(u32 n=0;n<second.head.count;n++){
   if(!compare(second,id,n,false,int((n/8)%6)))return 101;
   if(!n||second.entries[n-1].offset!=second.entries[n].offset){
    ++unique;
   }
   ++rapidChecks;
  }
  prepared+=work->testPrepared+second.prepared-priorReady;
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
 const bool packed=starts&&starts->hasBuffer;
 // Eleven pictures per action remove a further seven background
 // transfers on this bank. The smaller fallback has no shared prefix.
 if((packed?(rapidReads!=0||rapidAhead!=232):rapidAhead!=264)||
    (starts&&starts->limit>=43u*1024u*1024u&&rapidReads!=0)||
    rapidChecks!=1103||unique!=674||prepared<9||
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
 // Withhold one completed ticket to simulate an in-flight decoder.
 // Polling for a new focus must leave the entire old queue available.
 // A ready queue can switch, play and wrap without losing a ticket.
 {
  constexpr u32 a=tag("T_PLAYER_LIGHTER_A"),b=tag("T_PLAYER_DOPING_A");
  if(!second.open(paint.movies,a)||!second.prime(paint.movies,a,0,-1,true)||!second.decoder)return 213;
  auto* work=static_cast<PictureWorker*>(second.decoder);
  for(int n=0;n<12;++n){
   const u32 before=n%2?b:a,after=n%2?a:b;
   const int count=work->count,head=work->head;
   if(!count||sceKernelWaitSema(work->ready,count,nullptr)<0)return 214;
   if(count>1)sceKernelSignalSema(work->ready,count-1);
   bool held=!second.hintAction(paint.movies,after)&&work->count==count&&
             work->head==head&&second.clip==before;
   sceKernelSignalSema(work->ready,1);
   if(!held)return 215;
   if(!second.hintAction(paint.movies,after)||second.clip!=after||!work->count)return 216;
   if(!compare(second,after,0,false))return 217;
  }
  log("Focus polling: 12 busy queues kept intact, 12 switches and first pictures matched");
 }
 // A preloaded reaction must survive transfer to the actor even if
 // either decoder was still busy. The two workers remain independent
 // while the player highlights a card and during an unpredicted relight.
 {
  constexpr u32 hand=tag("T_PLAYER_LIGHTER_A"),idle=tag("T_FAM_STANDBY_A_TYPEA_03");
  int visits=0;
  for(u32 id:{tag("T_FAM_RESULT_A_TYPEA_02"),tag("T_FAM_RESULT_A_TYPEB_02"),tag("T_FAM_RESULT_A_TYPEC")}){
   for(auto& p:m.poses)p.position=0; // Cold, no submitted draws in this test.
   const u32 first=id==tag("T_FAM_RESULT_A_TYPEA_02")?1u:0u;
   if(!m.prime(paint.movies,idle,0,1)||!second.prime(paint.movies,id,first,6))return 155;
   auto prior=m.decoder;auto queued=second.decoder;
   if(!prior||prior==queued||m.takePrimedLoop(paint.movies,second,hand)||
      m.takePrimedLoop(paint.movies,m,idle)||!m.takePrimedLoop(paint.movies,second,id))return 156;
   if(second.clip||m.decoder!=queued||second.decoder!=prior||!second.prime(paint.movies,hand,0,-1,true))return 157;
   const int direct=m.syncs;
   const auto reads=[&](){return m.hits+m.syncs+m.prepared;};
   const int before=reads();
   for(u32 n=0;n<m.head.count*3;n++){
    if(!compare(m,id,first+n,true,6))return 158;
    if(n<9&&!compare(second,hand,n,false))return 159;
    ++visits;
   }
   if(direct!=m.syncs||reads()-before!=(id==tag("T_FAM_RESULT_A_TYPEC")?8:6))return 160;
   auto* work=static_cast<PictureWorker*>(m.decoder);
   int hot=m.hits;
   m.prepareHeldLight(0.f,4);
   m.prepareHeldLight(0.f,4);
   if(work->count!=1||!compare(m,id,0,true,4)||m.hits!=hot+1||work->count)return 163;
   // An incorrect forecast must not recolour the frame or keep a
   // reference alive after switching to another take.
   if(!compare(m,id,5,true,6))return 164;
   m.prepareHeldLight(5.1f/24.f,2);
   if(work->count!=1||!compare(m,id,5,true,1)||m.loadedGrade!=1)return 165;
   for(int light:{2,4,0,6})for(u32 n:{0u,5u,2u,m.head.count-1}){
    if(!compare(m,id,n,true,light))return 161;
    ++visits;
   }
   if(!second.open(paint.movies,id)||!compare(second,id,first,true,6)||
      m.takePrimedLoop(paint.movies,second,id)||!compare(second,id,first+2,true,6))return 162;
  }
  log("Score handoff: three loops, %d RGBA checks, relights and simultaneous actions",visits);
 }
 m.bottom=second.bottom=H;
 log("VIDEO clips=%d frames=%d distinct=%d seeks=%d matched RGBA with direct decode",clips,frames,distinct,seeks);
 return clips==85&&frames==8500&&m.hits>3500?0:30;
}
