#pragma once
namespace pg{
static int portraits(Game&g){
 using namespace gpu;
 if(!g.p.world.load())return 40;
 auto& actor=g.p.actor;
 int errors=0,poses=0;
 // Check every movie, including fast 768-wide actions. A 960 canvas
 // never means a full 960-wide decode or a reduced card animation.
 int originals=0,closeups=0;
 for(const auto& item:g.p.movies.list){
  if(!actor.open(g.p.movies,item.id)){++errors;continue;}
  const auto& h=actor.head;
  if(h.w==768&&h.h==432)++originals;
  else if(h.w==960&&h.h==540&&h.keyed)++closeups;
  else ++errors;
  for(const auto& f:actor.entries){
   if(!Movie::fitsFrame(f.w,f.h)||actor.reduced(f)||(h.w==960&&f.w>Movie::poseWidth))++errors;
  }
 }
 if(originals!=49||closeups!=36)++errors;
 if(Movie::streamHeight>544||Movie::poseWidth>608)++errors;
 log("Animation profile: 768x432=%d 960x540=%d; surface %dx%d pose %dx%d",originals,closeups,
     Movie::streamWidth,Movie::streamHeight,Movie::poseWidth,Movie::streamHeight);
 // Opening and resuming the same clip must not turn it into the title's
 // half-size path. Each held frame should cover the same canvas fraction.
 auto check=[&](const string&clip,int zoom,int frame){
  bool ok=actor.open(g.p.movies,tag(clip));
  if(!ok||frame>=int(actor.entries.size())){++errors;return;}
  auto&f=actor.entries[frame];
  bool detailed=actor.head.keyed&&f.w<=Movie::poseWidth&&f.h<=540&&int(f.h)*zoom>=int(actor.head.h)*480;
  // The actual source must have enough samples in the portrait, even
  // if the renderer is able to scale a smaller texture to fill the panel.
  if(!detailed||actor.head.w!=960||actor.head.h!=540||actor.reduced(f)||f.h<476)++errors;
  ++poses;
 };
 for(int i=1;i<=15;i++)for(int n:{0,8,16,24,32,40})check(fmt("T_FAM_STANDBY_A_TYPEA_%02d",i),775,n);
 for(auto* clip:{"T_FAM_RESULT_A_TYPEA_02","T_FAM_RESULT_A_TYPEB_02","T_FAM_STANDBY_A_TYPEB_02"})check(clip,790,0);
 auto sample=[&](const string& clip,float sec,const char* label){
  gpu::begin();gpu::rect(0,0,W,H,rgb(42,27,51));
  g.femme(clip,sec,60.5f,-5.f,1463.f,1463.f*.5625f,true,rgb(254,216,222));
  gpu::finish();gpu::capture(fmt("build/screens/detail-%s.ppm",label).c_str());gpu::present();
  if(actor.index<0||actor.loadedGrade!=actor.grade)++errors;
 };
 g.setScreen(Screen::Bar,0);g.p.actor.grade=0;g.speakTime=0;
 sample("T_FAM_STANDBY_A_TYPEA_01",.01f,"smile");
 sample("T_FAM_STANDBY_A_TYPEA_04",.35f,"talk");
 sample("T_FAM_STANDBY_A_TYPEA_07",1.01f,"eyes");
 sample("T_FAM_RESULT_A_TYPEA_02",.01f,"result");
 // Compare the on-screen filtered result, including fractional crops
 // at the table edge. A completely opaque background exposes halos.
 Bytes complete,sparse;
 double full=0,painted=0,maxMean=0;int samples=0,reduced=0,maxDelta=0;
 auto compare=[&](const string& clip,int step){
  if(!actor.open(g.p.movies,tag(clip))){++errors;return;}
  for(u32 j=0;j<actor.head.count;j+=step){
   if(j&&actor.entries[j].offset==actor.entries[j-1].offset)continue;
   for(int view:{0,1,2}){
    auto shot=[&](Bytes& out,Quality quality){
     g.p.world.quality=quality;gpu::begin();gpu::rect(0,0,W,H,rgb(78,187,115));
     actor.grade=view==1?4:view==2?6:0;
     actor.bottom=view==1?246.75f:H;
     float w=view==0?1463.f:view==1?946.3f:1399.7f;
     g.femme(clip,(j+.23f)*1000.f/actor.head.rate,view==0?60.5f:view==1?5.4f:-449.45f,
              view==0?-5.f:view==1?13.85f:-37.2f,w,w*.5625f,true,rgb(254,216,222));
     gpu::finish();gpu::framePixels(out);gpu::present();return gpu::work();
    };
    auto a=shot(complete,Quality::Native),b=shot(sparse,Quality::Fast);
    if(complete.empty()||complete.size()!=sparse.size()||b.draws>a.draws||actor.index!=int(j)){++errors;continue;}
    double diff=0;int peak=0;
    for(size_t k=0;k<complete.size();++k){
     int e=abs(int(complete[k])-int(sparse[k]));peak=max(e,peak);diff+=e;
    }
    diff/=complete.size();maxMean=max(diff,maxMean);maxDelta=max(peak,maxDelta);
    if(diff>.01||peak>5){
     if(errors++<10)log("Portrait edge %s frame %u view %d peak=%d mean=%.5f",clip.c_str(),j,view,peak,diff);
    }
    ++samples;full+=a.pixels-W*H;painted+=b.pixels-W*H;
    if(b.pixels<a.pixels*.99)++reduced;
   }
  }
 };
 for(int i=1;i<=15;++i)compare(fmt("T_FAM_STANDBY_A_TYPEA_%02d",i),1);
 for(auto clip:{"T_FAM_STANDBY_A_TYPEB_02","T_FAM_RESULT_A_TYPEA_02","T_FAM_RESULT_A_TYPEC",
                "T_FAM_YES_A_TYPEA","T_FAM_BOW_A","T_FAM_CHEERS_A_TYPEA","T_FAM_DRINK_A_TYPEA_01"})compare(clip,1);
 actor.bottom=H;actor.grade=0;
 log("Portrait coverage %d comparisons, %d trimmed, estimated fragments %.2f%%, max RGB delta %d mean %.6f",
     samples,reduced,painted*100/full,maxDelta,maxMean);
 if(samples<400||reduced<250||painted>=full*.85)++errors;
 const auto bytes=gpu::streams.saved;
 // The same mesh must survive a tint change, but a different crop
 // or viewport position needs its own vertices.
 for(int i=0;i<18;++i){
  gpu::begin();gpu::rect(0,0,W,H,rgb(78,187,115));
  actor.bottom=i<6?H:277.5f;
  g.femme("T_FAM_STANDBY_A_TYPEA_01",.01f,i>=12?41.f:60.5f,-5.f,1463.f,
          1463.f*.5625f,true,i%2?white:rgb(254,216,222));
  gpu::finish();gpu::present();
 }
 actor.bottom=H;
 auto reused=gpu::streams.saved-bytes;
 log("Held portrait mesh: %u bytes reused in 18 draws",reused);
 if(reused<9000)++errors;
 log("Portrait fidelity %d sampled poses, %d failures",poses,errors);
 return errors?41:0;
}
}
