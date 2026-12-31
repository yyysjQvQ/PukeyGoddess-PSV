// Synthetic figures only for the layout test. No sample values in the ARM app.
#include "game.hpp"
#include "meter.hpp"
#include "choice_meter.hpp"
#include <filesystem>
using namespace pg;
int main(){
 if(!gpu::init(false))return 1;
 Paint p;if(!p.init())return 2;
 DeviceReport report;
 std::filesystem::create_directories("build/qa/meter-preview");
 report.intro(p);gpu::capture("build/screens/fps-intro.ppm");gpu::present();
 report.intro(p);gpu::capture("build/screens/fps-direct.ppm");gpu::present();
 if(report.report().find("画质 性能960    场景 960 x 544")==string::npos)return 4;
 if(report.store("build/qa/meter-preview/")||report.written||report.perPreset)return 9;
 int n[]={150,210,300,810,480,150,780,462,210};
 for(int i=0;i<9;i++)report.add(2*n[i],i*i,2*n[i]/(59.94f-.83f*i),1.25f+4.8f*i,12.3f+82.5f*i);
 report.loading=3.79f;report.written=true;report.minFree=117;report.gaps=4;
 if(!report.store("build/qa/meter-preview/")||!report.written||!report.perPreset)return 5;
 if(report.store("build/qa/meter-preview/summary.txt/")||report.written||report.perPreset)return 6;
 auto same=[](const char* name,const string& expected){
  FILE* in=fopen(name,"rb");
  if(!in)return false;
  string buf(expected.size(),0);
  bool ok=fread(&buf[0],1,buf.size(),in)==buf.size()&&fgetc(in)==EOF&&buf==expected;
  fclose(in);return ok;
 };
 const string body="\xEF\xBB\xBF"+report.report();
 if(!same("build/qa/meter-preview/summary.txt",body)||!same("build/qa/meter-preview/summary-960.txt",body))return 7;
 report.results(p);gpu::capture("build/screens/fps-results-960.ppm");gpu::present();
 report.cancelled=true;
 if(report.store("build/qa/meter-preview/")||!same("build/qa/meter-preview/summary.txt",body))return 10;
 report.cancelled=false;
 if(!report.store("build/qa/meter-preview/"))return 11;
 printf("Verified 960x544 report, latest summary, incomplete, unwritable and cancelled runs.\n");
 report.results(p);gpu::capture("build/screens/fps-results.ppm");gpu::present();
 report.intro(p,true);gpu::capture("build/screens/choices-intro.ppm");gpu::present();
 ChoiceReport route;
 const string path="build/qa/meter-preview/choices.txt";
 if(route.finish(path,444,222,0,0))return 20;
 for(int view=0;view<3;++view)for(int hand=0;hand<=1;++hand){
  vector<u32> entry(60,20000),active(hand?610:800,16683);
  for(unsigned j=0;j<39;++j)active[j]=33367;
  route.append(hand,true,view,entry,60*20000,0,0,0);
  route.append(hand,false,view,active,(active.size()-39)*16683+39*33367,39,110,view==2?44:0);
 }
 if(!route.finish(path,444,222,0,0)||route.row[0].frames!=2400||route.row[1].late!=117||
    route.row[2].compact!=44||route.row[0].sync!=330||route.row[3].percentile()!=33367||
    route.row[0].percentile()!=16683||route.row[5].frames!=180)return 21;
 route.results(p);gpu::capture("build/screens/choices-results.ppm");gpu::present();
 route.cancelled=true;
 if(route.finish(path,444,222,0,0))return 22;
 route.cancelled=false;
 if(route.finish(path+"/bad",444,222,0,0))return 23;
 printf("Verified automatic selection counts, entry separation, p95 and saved report.\n");
 report.intro(p,true,true);gpu::capture("build/screens/actions-intro.ppm");gpu::present();
 ChoiceReport cards;
 cards.actions=true;
 const string actionPath="build/qa/meter-preview/actions.txt";
 if(cards.finish(actionPath,444,222,0,0))return 24;
 cards.reserveActions();
 // The two coin phases share one line. Setup/tail frames never enter the total.
 for(int i=0;i<3;i++){
  for(int j=0;j<5;j++){
   const Phase stage[]={Phase::Skill,Phase::Target,Phase::FlipCoin,Phase::SkillEffect,Phase::CoinResult};
   const int count[]={2115,232,50,450,116};
   for(int a=0;a<count[j];++a)
    cards.timeAction(stage[j],i,a%23?16683u:34812u,true,i==2&&a<12);
  }
  cards.timeAction(Phase::Hand,i,900000,false,false);
  cards.timeAction(Phase::Glass,i,900000,false,false);
 }
 if(!cards.finish(actionPath,444,222,0,0)||cards.row[0].frames!=8889||cards.row[0].compact!=60||
    cards.row[3].frames!=498||cards.row[4].frames!=1350||cards.row[5].frames!=2963||
    cards.row[0].late!=396||cards.row[0].percentile()!=16683||cards.row[0].worst()!=34812)return 25;
 cards.results(p);gpu::capture("build/screens/actions-results.ppm");gpu::present();
 FILE* stamp=fopen(actionPath.c_str(),"rb");if(!stamp)return 26;
 char sample[4096];auto got=fread(sample,1,sizeof(sample),stamp);fclose(stamp);
 string previous(sample,got);
 if(previous.find("frames=8889 errors=0 audio_gaps=0")==string::npos)return 27;
 cards.cancelled=true;
 if(cards.finish(actionPath,444,222,0,0)||!same(actionPath.c_str(),previous))return 28;
 cards.cancelled=false;
 if(cards.finish(actionPath+"/bad",444,222,0,0)||cards.saved)return 29;
 cards.timeAction(Phase::Skill,0,88888,true,false);
 if(cards.finish(actionPath,444,222,0,0)||!same(actionPath.c_str(),previous))return 30;
 printf("Verified action timing, denominator, high dose, exclusion and cancellation.\n");
 bool passed=report.frames==7104&&p.body.missing+p.title.missing+p.score.missing+p.price.missing==0;
 p.close();gpu::shutdown();
 return passed?0:3;
}
