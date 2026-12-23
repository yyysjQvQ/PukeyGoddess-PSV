// Included from movie.cpp inside pg so the independent path can call the
// very same Vita JPEG/alpha operations without going through the read queue.
int verifyVideo(Paint& paint){
 Bank direct;
 if(!direct.open("movie"))return 23;
 int frames=0,seeks=0,clips=0,distinct=0;
 Bytes data,tmp,expect;
 Movie& m=paint.actor;Movie& second=paint.overlay;
 // Suppress drawing while preserving the decode, grade and upload paths.
 m.bottom=second.bottom=0;m.grade=second.grade=0;
 auto compare=[&](Movie& stream,u32 id,u32 raw,bool loop,int grade=0){
  if(!stream.head.count||stream.clip!=id)return false;
  auto n=loop?raw%stream.head.count:min(raw,stream.head.count-1);
  auto f=stream.entries[n];auto pos=stream.base+f.offset;
  stream.grade=grade;
  stream.play(paint.movies,id,(raw+.23f)*1000.f/stream.head.rate,loop,0,0,W,H);
  if(stream.index!=int(n)||stream.previous!=f.offset||stream.loadedGrade!=grade)return false;
  data.resize(f.jpeg+f.mask);
  if(!direct.read(pos,data.data(),data.size())||!decodePicture(data.data(),f,expect,tmp))return false;
  if(expect!=stream.rgba){log("Source was modified %08x frame %u grade %d",id,n,grade);return false;}
  if(grade)applyActorLUT(expect.data(),int(f.w)*f.h,grade);
  if(expect!=stream.uploadedPixels()){log("Movie pixel mismatch %08x frame %u grade %d",id,n,grade);return false;}
  return true;
 };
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
 // A primed toast, drink or loop must not block the frame thread on a
 // directory seek or full-clip read. The decoder owns its own file cursor.
 int primed=0;
 for(const char* name:{"T_FAM_CHEERS_A_TYPEA","T_FAM_CHEERS_A_TYPEB","T_FAM_CHEERS_A_TYPEC_01",
                       "T_FAM_CHEERS_A_TYPEC_02","T_FAM_DRINK_A_TYPEA_01","T_FAM_DRINK_B_TYPEA_01",
                       "T_FAM_STANDBY_A_TYPEA_01","T_FAM_STANDBY_A_TYPEA_02","T_FAM_STANDBY_A_TYPEA_03"}){
  u32 id=tag(name);
  if(m.clip==id&&!m.prime(paint.movies,tag("T_PRERENDER_OP_SC")))return 32;
  auto* cursor=paint.movies.file;paint.movies.file=nullptr;
  bool ready=m.prime(paint.movies,id)&&m.cache.empty();
  paint.movies.file=cursor;
  if(!ready||!compare(m,id,0,false)||!compare(m,id,m.head.count-1,false)){
   log("Priming required the foreground file: %s",name);return 33;
  }
  ++primed;
 }
 log("Movie metadata: %d primes without foreground file access, first and last RGBA matched",primed);
 m.bottom=second.bottom=H;
 log("VIDEO clips=%d frames=%d distinct=%d seeks=%d matched RGBA with direct decode",clips,frames,distinct,seeks);
 return clips==83&&frames==6554&&m.hits>3500?0:30;
}

