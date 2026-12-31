#pragma once
#include "game.hpp"
namespace pg {
// A self-contained device test. Only measured intervals contribute to
// the summaries. The three entrance segments per choice stay separate.
struct ChoiceReport{
 struct Row{
  unsigned frames=0,late=0,sync=0,compact=0;
  u64 elapsed=0;
  vector<u32> samples;
  float fps()const{return elapsed?float(1000000.*frames/elapsed):0.f;}
  void append(const vector<u32>& src,u64 us,unsigned over,unsigned paced,unsigned light){
   samples.insert(samples.end(),src.begin(),src.end());
   frames+=src.size();elapsed+=us;late+=over;sync+=paced;compact+=light;
  }
  u32 percentile()const{return frames?samples[(frames*95+99)/100-1]:0;}
  u32 worst()const{return frames?samples.back():0;}
 } row[6];
 bool cancelled=false,saved=false,actions=false;
 // The four action phases partition the total. High dose is a subset.
 static constexpr unsigned actionFrames[6]={8889,6345,696,498,1350,2963};
 void reserveActions(){
  for(int j=0;j<6;++j)row[j].samples.reserve(actionFrames[j]);
 }
 void timeAction(Phase phase,int look,u32 us,bool sync,bool compact){
  unsigned bucket;
  switch(phase){
  case Phase::Skill:bucket=1;break;
  case Phase::Target:bucket=2;break;
  case Phase::FlipCoin:case Phase::CoinResult:bucket=3;break;
  case Phase::SkillEffect:bucket=4;break;
  default:return;
  }
  auto add=[&](Row& r){
   r.samples.push_back(us);++r.frames;r.elapsed+=us;
   r.late+=us>25000;r.sync+=sync;r.compact+=compact;
  };
  add(row[0]);add(row[bucket]);
  if(look==2)add(row[5]);
 }
 int errors=0,gaps=0;
 void append(bool hand,bool entry,int look,const vector<u32>& times,u64 us,unsigned late,unsigned sync,unsigned light){
  if(entry){row[4+hand].append(times,us,late,sync,light);return;}
  row[hand].append(times,us,late,sync,light);
  if(look==2)row[2+hand].append(times,us,late,sync,light);
 }
 bool finish(const string& path,int arm,int gpu,int failures,int audio){
  saved=false;
  if(cancelled)return false;
  errors=failures;gaps=audio;
  const unsigned expect[]={2400,1830,800,610,180,180};
  for(unsigned i=0;i<6;++i){
   auto& r=row[i];
   std::sort(r.samples.begin(),r.samples.end());
   if(r.frames!=(actions?actionFrames[i]:expect[i])||r.samples.size()!=r.frames||!r.elapsed||
      r.late>r.frames||r.sync>r.frames||r.compact>r.sync)++errors;
  }
  if(actions){
   u64 us=0;unsigned late=0,sync=0,compact=0;
   for(int i=1;i<=4;++i){
    us+=row[i].elapsed;late+=row[i].late;sync+=row[i].sync;compact+=row[i].compact;
   }
   if(us!=row[0].elapsed||late!=row[0].late||sync!=row[0].sync||compact!=row[0].compact||
      row[5].compact!=row[0].compact)++errors;
  }
  if(errors)return false;
  string report=fmt("PGST90001 %s 960x544 60 FPS CPU=%d GPU=%d\n",appVersion,arm,gpu);
  report+=actions?"Action totals exclude setup. The red row is a subset of the total.\n":
                  "Selection totals exclude entry. The red rows are a subset of the totals.\n";
  const char* labels[]={"bottle","hand","red_bottle","red_hand","enter_bottle","enter_hand"};
  const char* steps[]={"action","film","target","coin","effect","red_action"};
  for(int j=0;j<6;++j){
   auto& r=row[j];
   report+=fmt("%s frames=%u time_us=%llu fps=%.3f p95_ms=%.3f max_ms=%.3f over25=%u sync=%u compact=%u\n",
     actions?steps[j]:labels[j],r.frames,(unsigned long long)r.elapsed,r.fps(),r.percentile()*.001,r.worst()*.001,r.late,r.sync,r.compact);
  }
  report+=fmt("frames=%u errors=%d audio_gaps=%d\n",actions?row[0].frames:4590u,errors,gaps);
  FILE* f=fopen(path.c_str(),"wb");if(!f)return false;
  bool ok=fwrite(report.data(),1,report.size(),f)==report.size()&&fflush(f)==0;
  if(fclose(f)!=0||!ok)return false;
  f=fopen(path.c_str(),"rb");if(!f)return false;
  string check(report.size(),0);
  ok=fread(&check[0],1,check.size(),f)==check.size()&&fgetc(f)==EOF&&check==report;
  saved=fclose(f)==0&&ok;return saved;
 }
 void results(Paint& p)const{
  p.begin();
  p.rect(0,0,W,H,rgb(17,10,22));p.rect(42,72,876,2,mint);
  p.text(fmt(actions?"用牌     /     %s     /     960 x 544":"选酒与选牌     /     %s     /     960 x 544",appVersion),44,23,29,paper);
  const char* heading[]={"","FPS","P95 ms","MAX ms",">25 ms","SYNC"};
  const int x[]={44,396,536,668,794,910};
  for(int j=1;j<6;++j)p.text(heading[j],x[j],89,18,muted,2);
  const char* labels[]={"选酒","选牌","选酒    /    高醉意","选牌    /    高醉意","选酒    /    入场","选牌    /    入场"};
  const char* steps[]={"用牌","出牌动画","选择目标","硬币","效果","用牌    /    高醉意"};
  for(int i=0;i<6;++i){
   const auto& r=row[i];float y=122+i*43.f;
   if(!(i&1))p.rect(42,y-6,876,39,rgb(42,26,43));
   p.text(actions?steps[i]:labels[i],x[0]+8,y,21,paper);
   p.text(fmt("%.2f",r.fps()),x[1],y,21,r.fps()>=59.5f?mint:gold,2);
   p.text(fmt("%.2f",r.percentile()*.001),x[2],y,21,paper,2);
   p.text(fmt("%.1f",r.worst()*.001),x[3],y,21,paper,2);
   p.text(fmt("%u",r.late),x[4],y,21,r.late?gold:muted,2);
   p.text(fmt("%u",r.sync),x[5],y,21,paper,2);
  }
  p.rect(42,390,876,1,rgb(82,48,74));
  p.text(fmt("检查失败  %d     音乐断流  %d",errors,gaps),44,407,20,(errors||gaps)?blush:muted);
  p.text(saved?"报告已保存":"报告写入失败",44,448,20,saved?mint:blush);
  p.text(actions?"ux0:/data/PGST90001/actions.txt":"ux0:/data/PGST90001/choices.txt",228,448,19,paper);
  p.text("×   /   ○   退出",914,489,22,paper,2);
  p.finish();
 }
};
}
