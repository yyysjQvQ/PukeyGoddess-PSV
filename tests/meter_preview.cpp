// Synthetic figures only for the layout test. No sample values in the ARM app.
#include "meter.hpp"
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
 bool passed=report.frames==7104&&p.body.missing+p.title.missing+p.score.missing+p.price.missing==0;
 p.close();gpu::shutdown();
 return passed?0:3;
}
