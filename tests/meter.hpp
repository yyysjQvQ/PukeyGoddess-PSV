#pragma once
#include "render.hpp"

namespace pg {
// Shared by the dedicated on-device diagnostic and the host layout test.
// All timings are from real rendered frames. The heading and summary are
// outside the timed regions and the comparison scenes have no overlay.
struct DeviceReport {
 struct Entry {
  int count=0,stalls=0;
  float seconds=0,p95=0,worst=0,mainMs=0,gpuWait=0,displayWait=0;
  unsigned missed=0;int gpuClock=0;
  float rate() const { return seconds>0?count/seconds:0; }
 };
 unsigned reused=0;
 const char* level()const{return "性能960";}
 Entry jobs[9]{};
 int n=0,frames=0,stalls=0,missing=0,errors=0,gaps=0,armMHz=0,gpuMHz=0;
 float seconds=0,minFree=-1,loading=0;
 bool cancelled=false,written=false,perPreset=false;
 const char* scene(int i)const{
  static const char* names[]={"标题","片头","吧台","对局","探索","对话","卡牌","厕所","返回酒吧"};
  return names[i];
 }
 float rate()const{return seconds>0?frames/seconds:0;}
 void remember(float value){if(value>=0&&(minFree<0||value<minFree))minFree=value;}
 void add(int count,int longFrames,float duration,float p95,float maxTime,float mainMs=0,float gpuWait=0,float displayWait=0,unsigned missed=0,int gpuClock=0){
  if(n>=9){++errors;return;}
  jobs[n++]={count,longFrames,duration,p95,maxTime,mainMs,gpuWait,displayWait,missed,gpuClock};
  frames+=count;seconds+=duration;stalls+=longFrames;
 }
 string report()const{
  string s=fmt("酒鬼女神  PS Vita  性能检查  %s\r\nPGST90001    960 x 544    60 FPS\r\n",appVersion);
  s+=fmt("画质 %s    场景 %d x %d    背景复用 %u 帧\r\n",level(),W,H,reused);
  s+=fmt("CPU %d MHz    GPU %d MHz    场景加载 %.2f s\r\n",armMHz,gpuMHz,loading);
  s+="场景\t帧数\t平均FPS\t95%耗时(ms)\t最慢(ms)\t超过50ms的帧数\t超过25ms的帧数\t主线程其余(ms)\t渲染等待(ms)\t显示等待(ms)\tGPU频率(MHz)\r\n";
  for(int i=0;i<n;++i){
   const auto& r=jobs[i];
   s+=fmt("%s\t%d\t%.2f\t%.2f\t%.2f\t%d\t%u\t%.2f\t%.2f\t%.2f\t%d\r\n",scene(i),r.count,r.rate(),r.p95,r.worst,r.stalls,r.missed,r.mainMs,r.gpuWait,r.displayWait,r.gpuClock);
  }
  s+=fmt("合计 %d 帧，%.2f s，平均 %.2f FPS，%d 帧超过 50 ms。\r\n",frames,seconds,rate(),stalls);
  if(minFree>=0)s+=fmt("采样时最低可用用户内存 %.1f MiB。\r\n",minFree);
  s+=fmt("校验失败 %d，资源缺失 %d，音频数据断流 %d。\r\n",errors,missing,gaps);
  s+="计时包含垂直同步。渲染和显示两项是主线程等待的平均时间，不能直接当作 GPU 的运行时间。\r\n";
  s+="独立短时场景检查，非完整玩家流程。音频断流统计仅检查音乐数据读取。\r\n";
  return s;
 }
 const char* profileName()const{return "summary-960.txt";}
 bool store(const string& dir){
  written=perPreset=false;
  if(cancelled||frames!=7104||n!=9)return false;
  const string bytes="\xEF\xBB\xBF"+report();
  auto put=[&](const string& path){
   FILE* f=fopen(path.c_str(),"wb");
   if(!f)return false;
   bool ok=fwrite(bytes.data(),1,bytes.size(),f)==bytes.size()&&fflush(f)==0;
   if(fclose(f)!=0)ok=false;
   if(!ok)return false;
   f=fopen(path.c_str(),"rb");if(!f)return false;
   string check(bytes.size(),0);
   ok=fread(&check[0],1,check.size(),f)==check.size()&&fgetc(f)==EOF&&check==bytes;
   fclose(f);return ok;
  };
  // Keep existing reports from earlier versions intact.
  perPreset=put(dir+profileName());
  written=put(dir+"summary.txt");
  return perPreset&&written;
 }
 void intro(Paint& p,bool selection=false,bool actions=false)const{
  p.begin();
  p.rect(0,0,W,H,rgb(17,10,22));p.rect(76,88,808,3,mint);
  p.text(fmt("PS VITA    /    PGST90001    /    %s",appVersion),76,53,18,muted);
  p.text("酒鬼女神   性能检查",76,124,39,paper);
  p.text("60 FPS     /     性能优先     960 x 544",78,188,23,mint,0,800);
  p.text(actions?"用牌    /    9 张    /    10644 帧":selection?"选酒与选牌    /    4590 帧":"全部场景    /    7104 帧",78,246,26,paper);
  p.text("L   全部场景       R   选酒与选牌       △   用牌",78,295,21,blush);
  p.text("使用独立存档，不会改动游戏存档。",78,340,22,muted);
  p.rect(76,418,808,1,rgb(82,48,74));
  p.text("即将开始",76,449,21,blush);
  p.text("START   退出",884,449,21,paper,2);
  p.finish();
 }
 void results(Paint& p)const{
  p.begin();
  p.rect(0,0,W,H,rgb(17,10,22));
  p.text(fmt("酒鬼女神   /   性能检查   /   %s",level()),41,19,26,paper);
  p.text(fmt("%d   /   %.2f FPS",frames,rate()),917,15,32,mint,2);
  p.rect(42,64,876,2,blush);
  const float x[]={64,296,440,606,766,895};
  const char* heads[]={"场景","帧数","平均 FPS","95% (ms)","最慢 (ms)",">50 ms"};
  for(int k=0;k<6;k++)p.text(heads[k],x[k],77,18,muted,k?2:0);
  for(int i=0;i<n;i++){
   auto&r=jobs[i];float y=107+32.f*i;
   if(!(i&1))p.rect(42,y-4,876,31,rgb(42,26,43));
   p.text(scene(i),x[0],y,19,paper);
   p.text(fmt("%d",r.count),x[1],y,19,paper,2);
   p.text(fmt("%.2f",r.rate()),x[2],y,19,r.rate()>=58.f?mint:gold,2);
   p.text(fmt("%.2f",r.p95),x[3],y,19,paper,2);
   p.text(fmt("%.2f",r.worst),x[4],y,19,r.worst>50?gold:paper,2);
   p.text(fmt("%d",r.stalls),x[5],y,19,r.stalls>0?gold:muted,2);
  }
  p.rect(42,400,876,1,rgb(82,48,74));
  string remaining=minFree>=0?fmt("%.1f MiB",minFree):"--";
  p.text(fmt("加载 %.2f s     最低可用内存 %s     >50 ms  %d     音乐断流 %d",loading,remaining.c_str(),stalls,gaps),44,412,18,muted,0,870);
  const bool saved=written&&perPreset;
  p.text(saved?"报告已保存":"报告写入失败",44,451,20,saved?mint:blush);
  string path="ux0:/data/PGST90001/";
  if(written)path+="summary.txt";
  if(saved)path+="  +  ";
  if(perPreset)path+=profileName();
  p.text(path,202,452,18,paper,0,706);
  p.text(fmt("检查失败  %d",errors+missing),44,495,18,errors+missing?blush:muted);
  p.text("×   /   ○   退出",914,489,22,paper,2);
  p.finish();
 }
};
}
