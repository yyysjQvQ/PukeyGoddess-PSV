// Synthetic figures only for the layout test. No sample values in the ARM app.
#include "meter.hpp"
using namespace pg;
int main(){
 if(!gpu::init(false))return 1;
 Paint p;if(!p.init())return 2;
 DeviceReport report;
 report.intro(p);gpu::capture("build/screens/fps-intro.ppm");gpu::present();
 int n[]={150,210,300,810,480,150,780,462,210};
 for(int i=0;i<9;i++)report.add(2*n[i],i*i,2*n[i]/(59.94f-.83f*i),1.25f+4.8f*i,12.3f+82.5f*i);
 report.loading=3.79f;report.written=true;report.minFree=117;report.gaps=4;
 report.results(p);gpu::capture("build/screens/fps-results.ppm");gpu::present();
 bool passed=report.frames==7104&&p.body.missing+p.title.missing+p.score.missing+p.price.missing==0;
 p.close();gpu::shutdown();
 return passed?0:3;
}
