// Build this file once against each previous source tree, then against the
// current reader. All journals are generated under a fresh scratch directory.
#include "store.hpp"
#include <cassert>
#include <cstddef>
using namespace pg;

template<class T> void otherCampaign(T&s,int serial){
 if constexpr(sizeof(T)>440){
  s.other=s.current;s.other.profile.coins=710+serial;s.other.checkpoint=PostDuel;
  s.other.run.challenge=1;s.other.run.round=44;s.other.run.candles=1;
  s.other.rng.value+=73;
  s.otherLast={Victory,44,1,7,10,19,14,18,8,90,0,9,4};
 }
}
static Save sample(int cp,int serial,int format){
 bool legacy=format==3;
 Save s;
 s.settings.fov=78;s.settings.speed=serial+1;s.settings.sensitivity=8;
 s.settings.fx=70+serial;s.settings.invert=1;s.settings.swap=1;
 s.settings.effects=serial%2;s.settings.fpsLimit=30;s.settings.autoText=1;
 s.writes=serial;
 Record &c=s.current; Profile &p=c.profile; Run &r=c.run;
 c.checkpoint=cp;c.rng.value=0xb881f57au+serial+cp;
 p.coins=250+serial;p.endings=0x218;p.xp=11;p.level=7;p.totalWins=56;p.memos=0x501;
 p.talks[3]=3;p.award(1);p.award(35);p.hasIntro=1;
 r.hard=1;r.candles=2;r.round=8;r.tier=3;r.keys=3;
 r.paintings=2;r.visits=1;r.ice=1;r.soul[Silver]=1;r.soul[Drunkard]=2;
 r.visit.offers[3]=Envy;r.visit.room=cp%3;r.visit.rabbit=3;
 r.visit.x=61.125f;r.visit.y=79.5f;r.visit.yaw=-147;r.visit.pitch=23;
 if(!legacy&&cp==PostDuel)s.last={Victory,8,2,4,10,17,14,17,7,26,0,7,3};
 if(format==5)otherCampaign(s,serial);
 assert(s.valid());return s;
}
static void legacyFixture(Storage &db,Save s){
 const u32 n=offsetof(Save,last);
 const u32 head[]={0x53554750u,3u,n,checksum(&s,n)};
 FILE *out=fopen(db.filename(s.writes&1).c_str(),"wb");
 assert(out&&fwrite(head,sizeof(head),1,out)==1&&fwrite(&s,n,1,out)==1);
 assert(fclose(out)==0);
}
static void equal(const Save& a,const Save& b){
 static_assert(sizeof(Save)>=440,"The v4 prefix is required");
 assert(a.valid()&&b.valid()&&std::memcmp(&a,&b,sizeof(Save))==0);
}
int main(int argc,char **argv){
 assert(argc==2);const bool make=string(argv[1])=="--make";
 assert(make||string(argv[1])=="--check");
 int modern=0,v3=0,version=sizeof(Save)>440?5:4;
 if(!make){
  FILE* probe=fopen("fixture-5-0-progress-b.dat","rb");version=probe?5:4;
  if(probe)fclose(probe);
 }
 for(int format:{3,version})for(int cp=Empty;cp<=PostDuel;++cp){
  bool old=format==3;
  if(old&&cp==PostDuel)continue;
  Storage db;
  db.directory=fmt("fixture-%d-%d-",format,cp);
  for(int n:{1,2}){
   Save s=sample(cp,n,format);
   if(make){
    if(old)legacyFixture(db,s);
    else{--s.writes;assert(db.write(s));}
   }
   Save copy;
   assert(db.readOne(copy,n&1));
   equal(s,copy);
   if(old)++v3;else ++modern;
  }
  Save got,latest=sample(cp,2,format);
  assert(db.read(got));equal(latest,got);
  if(make)continue;
  got.current.profile.coins+=23;
  assert(db.write(got)&&got.writes==3);
  Save after;assert(db.read(after));equal(got,after);
  FILE *bad=fopen(db.filename(1).c_str(),"r+b");
  assert(bad&&fseek(bad,28,SEEK_SET)==0);int byte=fgetc(bad);
  assert(byte>=0&&fseek(bad,28,SEEK_SET)==0&&fputc(byte^127,bad)!=EOF&&fclose(bad)==0);
  // A verified mirror with the damaged header preserves the new data.
  assert(!db.readOne(after,1)&&db.read(after));equal(got,after);
  // Remove just this test fixture from consideration, as on old installs
  // with no sidecar. The intact prior generation must still be readable.
  const string mirror=db.directory+"progress-rescue.dat";
  assert(std::rename(mirror.c_str(),(mirror+".fixture").c_str())==0);
  assert(db.read(after));equal(latest,after);
 }
 printf("%s. v%d snapshots %d, synthetic v3 prefix snapshots %d, checkpoint pairs %d.\n",
  make?"Wrote and reloaded":"Read, migrated, saved, verified exact mirror then recovered the prior slot without a mirror",version,modern,v3,(modern+v3)/2);
}

