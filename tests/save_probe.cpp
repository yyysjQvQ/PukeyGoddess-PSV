// Standalone Vita storage check. Never include the game's application ID,
// access its saves, change device settings or request power transitions.
#ifndef PGST_SAVE_PROBE
#error Build only with tools/save_probe.py
#endif
#include "store.hpp"
#include <vitasdk.h>
#include "probe_text.inc"
extern "C"{ unsigned int _newlib_heap_size_user=6*1024*1024; }
namespace pg {
u64 micros(){return sceKernelGetProcessTimeWide();}
}
namespace {
using namespace pg;
constexpr int count=12,unset=1,wrong=2;
constexpr u32 bg=rgb(11,21,35),card=rgb(22,39,58),border=rgb(52,75,92);
constexpr u32 light=rgb(240,247,252),mid=rgb(177,199,217),aqua=rgb(86,229,193);
constexpr u32 amber=rgb(255,201,110),red=rgb(255,151,154),blue=rgb(122,198,255);
struct Report{
 int pass=0,steps=0,old=unset,fresh=unset,code=0,reportCode=0,armed=unset;
 unsigned seq=0,slow=0,tries=0;
 bool busy=true;
 string stage="init",slot="-";
 bool ok()const{return stage=="done";}
 bool warning()const{return old<0||old==wrong||fresh!=0||armed!=0||reportCode!=0;}
};
static string codeText(int rc){
 if(rc==unset)return "首轮基准";
 if(rc==wrong)return "数据不符";
 return rc?fmt("0x%08X",u32(rc)):"正常";
}
// Draw directly to alternating, aligned Vita display buffers. No firmware
// fonts, external shaders or game data are required by the diagnostic.
class Display {
 static constexpr int stride=2*1024*1024;
 SceUID memory=-1;u8* base=nullptr;u32* pixels=nullptr;
 int page=0;
 void box(int x,int y,int w,int h,u32 c,int radius=0){
  for(int j=0;j<h;++j){
   int edge=min(j,h-1-j),in=0;
   if(edge<radius){
    float d=radius-edge-.5f;
    in=int(radius-sqrtf(radius*radius-d*d)+.5f);
   }
   if(y+j<0||y+j>=H)continue;
   int l=max(0,x+in),r=min(W,x+w-in);
   if(l<r)std::fill(pixels+(y+j)*W+l,pixels+(y+j)*W+r,c);
  }
 }
 static u32 next(const u8*& p){
  u32 c=*p++;
  if(c<128)return c;
  int n=c>=240?3:c>=224?2:1;
  c&=127u>>(n+1);
  while(n--&&*p)c=(c<<6)|(*p++&63);
  return c;
 }
 static const Letter& find(u32 ch,int size){
  u32 key=(u32(size)<<21)|ch;
  auto it=std::lower_bound(letters,letters+sizeof(letters)/sizeof(*letters),key,
     [](const Letter& a,u32 b){return a.key<b;});
  if(it==letters+sizeof(letters)/sizeof(*letters)||it->key!=key)return letters[0];
  return *it;
 }
 static int width(const string& s,int size){
  int result=0;
  for(auto p=reinterpret_cast<const u8*>(s.c_str());*p;)result+=find(next(p),size).advance;
  return result;
 }
 void label(int x,int baseline,int size,u32 c,const string& s,bool right=false){
  if(right)x-=width(s,size);
  for(auto p=reinterpret_cast<const u8*>(s.c_str());*p;){
   const auto& g=find(next(p),size);
   auto mask=glyphMask+g.off;
   for(int j=0;j<g.height;j++){
    int v=baseline+g.top+j;
    if(v<0||v>=H)continue;
    for(int i=0;i<g.width;i++){
     unsigned a=mask[j*g.width+i];int u=x+g.left+i;
     if(!a||u<0||u>=W)continue;
     auto& b=pixels[v*W+u];
     if(a==255){b=c;continue;}
     auto k=[=](int n){return (((b>>n)&255)*(255-a)+((c>>n)&255)*a+127)/255;};
     b=rgb(k(0),k(8),k(16));
    }
   }
   x+=g.advance;
  }
 }
 void key(int x,int y,bool circle){
  if(circle){
   box(x-11,y-11,23,23,red,11);box(x-8,y-8,17,17,bg,8);
  }else for(int i=-8;i<=8;i++){
   box(x+i-1,y+i-1,4,4,blue);box(x+i-1,y-i-1,4,4,blue);
  }
 }
 public:
 bool init(){
  memory=sceKernelAllocMemBlock("save-check",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,2*stride,nullptr);
  void* ptr=nullptr;
  if(memory<0||sceKernelGetMemBlockBase(memory,&ptr)<0||!ptr)return false;
  base=static_cast<u8*>(ptr);return true;
 }
 bool draw(const Report& r){
  pixels=reinterpret_cast<u32*>(base+page*stride);
  const u32 status=r.busy?blue:!r.ok()?red:r.warning()?amber:aqua;
  box(0,0,W,H,bg);
  // A local, geometric memory card mark.
  box(35,23,42,45,aqua,7);box(43,45,26,15,bg,3);
  for(int i=0;i<4;i++)box(43+i*7,28,4,11,bg,1);
  label(94,57,30,light,"自动存档检测");
  label(925,41,18,mid,fmt("PS VITA    /    %s",appVersion),true);
  label(925,66,18,mid,"只使用独立测试目录，不读取游戏存档",true);
  box(32,90,896,158,card,18);
  box(55,114,11,11,status,5);
  label(78,128,22,light,fmt("第 %02d 轮",r.pass));
  label(902,127,18,mid,fmt("自动保存    %02d / %02d",r.steps,count),true);
  string headline=r.busy?"正在写入并核对进度":!r.ok()?"检测未完成":r.warning()?"存档通过，另有异常":"存档及回读通过";
  label(55,173,30,status,headline);
  if(!r.busy&&!r.ok())
   label(902,171,22,red,fmt("%s   %s   ",r.slot.c_str(),r.stage.c_str())+(r.code?codeText(r.code):"校验失败"),true);
  else if(!r.busy)label(902,171,22,light,fmt("最新序号  %u    最慢一组  %u ms",r.seq,r.slow),true);
  for(int i=0;i<count;i++)box(56+i*71,193,65,8,i<r.steps?status:border,4);
  label(56,231,18,mid,r.busy?"测试普通和挑战进度，请先不要待机或退出。":
    !r.ok()?"请拍下本页。游戏的存档目录没有改动。":"已核对两个模式的进度、最近两次存档和恢复副本。");
  for(int j=0;j<2;j++){
   const int x=32+j*456;
   box(x,263,440,92,card,15);
   label(x+22,296,18,mid,j?"本轮重新打开同一文件":"上轮保留的文件句柄");
   int val=j?r.fresh:r.old;
   string state=r.busy?"等待核对":val==unset?(r.pass==1&&!j?"首轮基准":"未检测"):codeText(val);
   label(x+22,334,22,r.busy||val==unset?light:val==0?aqua:amber,state);
  }
  string note;
  if(r.busy)note="写入完成后可测试待机唤醒。";
  else if(r.reportCode)note="报告写入失败    "+codeText(r.reportCode)+"    请拍照留存。";
  else if(r.armed!=0&&r.armed!=unset)note="无法为下一轮保留句柄    "+codeText(r.armed);
  else note="报告已追加至  ux0:/data/PGST90002/summary.txt";
  label(36,390,18,r.reportCode?red:mid,note);
  box(32,409,896,1,border);
  if(!r.busy){
   label(36,449,22,light,r.ok()?"可在此页短按电源键待机，唤醒后按圆圈复测。也可直接复测。":
          "请先保留错误信息，退出后再检查存储设备。");
   if(r.ok()){key(48,493,true);label(73,501,22,light,"再测一轮");}
   key(845,493,false);label(870,501,22,light,"退出");
  }
  SceDisplayFrameBuf fb{};fb.size=sizeof(fb);fb.base=pixels;fb.pitch=W;
  fb.pixelformat=SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;fb.width=W;fb.height=H;
  if(sceDisplaySetFrameBuf(&fb,SCE_DISPLAY_SETBUF_NEXTFRAME)<0)return false;
  sceDisplayWaitVblankStart();page^=1;return true;
 }
#ifdef PGST_PROBE_QA
 bool capture(const string& name){
  FILE* f=fopen((string(userdir)+name+".ppm").c_str(),"wb");
  if(!f)return false;
  fprintf(f,"P6\n960 544\n255\n");
  u8 row[W*3];bool ok=true;
  for(int y=0;y<H;y++){
   for(int x=0;x<W;x++)memcpy(row+x*3,pixels+y*W+x,3);
   if(fwrite(row,1,sizeof(row),f)!=sizeof(row)){ok=false;break;}
  }
  return fclose(f)==0&&ok;
 }
#endif
};
static int reportLine(const string& s){
 const string name=string(userdir)+"summary.txt";
 int fd=sceIoOpen(name.c_str(),SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
 if(fd<0)return fd;
 auto n=sceIoWrite(fd,s.data(),u32(s.size()));
 int end=sceIoClose(fd);
 if(n<0)return n;
 return n==int(s.size())?end:wrong;
}
static string reading(int rc){
 return rc==unset?"not-tested":rc==wrong?"mismatch":rc==0?"ok":fmt("0x%08X",u32(rc));
}
static int folder(const char* name){
 SceIoStat info{};
 if(sceIoGetstat(name,&info)>=0)return SCE_S_ISDIR(info.st_mode)?0:int(0x80010014u);
 return sceIoMkdir(name,0777);
}
class Test{
 Display& screen;
 Storage db;
 Save state,previous;
 string marker,session;
 u32 token=0;
 int handle=-1,pass=0;
 // Compare an existing read-only descriptor with a fresh open to the
 // same marker. Do not retain any descriptor to a progress file.
 int readToken(int fd){
  if(fd<0)return fd;
  u32 value=0;
  auto n=sceIoPread(fd,&value,sizeof(value),0);
  return n<0?n:n==int(sizeof(value))&&value==token?0:wrong;
 }
 void closeMarker(){
  if(handle>=0){sceIoClose(handle);handle=-1;}
 }
 void compare(Report& r){
  if(handle>=0)r.old=readToken(handle);
  closeMarker();
  handle=sceIoOpen(marker.c_str(),SCE_O_RDONLY,0);
  r.fresh=readToken(handle);
  r.armed=r.fresh;
  if(r.fresh!=0)closeMarker();
 }
 static void fail(Report& r,const string& stage,int code){
  r.stage=stage;r.code=code;
 }
 bool init(Report& r){
  int rc=folder("ux0:data");
  if(rc>=0)rc=folder("ux0:data/PGST90002");
  if(rc<0){fail(r,"mkdir",rc);return false;}
  // Use only a newly created scratch directory for the life of this run.
  // Never reuse an earlier test, even when its files look valid.
  for(int n=0;n<12;n++){
   token=u32(sceKernelGetSystemTimeWide())+u32(n);
   session=fmt("test-%08X",token);
   auto dir=string(userdir)+session;
   rc=sceIoMkdir(dir.c_str(),0777);
   if(rc>=0){db.directory=dir+"/";break;}
   if(u32(rc)!=0x80010011u)break;
  }
  if(rc<0){fail(r,"mkdir",rc);return false;}
  marker=db.directory+"marker.bin";
  FileFault fault;
  if(!saveio::writeJournal(marker,&token,sizeof(token),fault)){
   fail(r,"marker",fault.code);return false;
  }
  state.current.checkpoint=InBar;state.other.checkpoint=BeforeDuel;
  state.other.run.challenge=1;state.current.profile.award(3);state.shareUnlocks();
  log("PGST90002 save check %s %s",appVersion,session.c_str());
  return true;
 }
 bool trouble(Report& r){
  const auto& f=db.failure;
  r.slot=f.slot?f.slot:"-";r.tries=f.attempts;
  fail(r,f.stage?f.stage:"worker",f.code);
  return false;
 }
 bool group(int n,Report& r){
  const u64 start=micros();
  bool accepted=true;
  for(int i=0;i<n;++i){
   previous=state;
   const auto seq=state.writes+1;
   state.selectRun((seq%4)>=2);
   state.current.profile.coins=int(seq%100000)+100;
   state.current.run.round=int(seq%99)+1;
   state.current.checkpoint=seq%3==0?PostDuel:seq%3==1?BeforeDuel:InBar;
   state.last.result=Victory;state.last.fcap=12;state.last.round=state.current.run.round;
   if(!db.request(state)){accepted=false;break;}
  }
  while(db.pending())sceKernelDelayThread(500);
  if(!db.poll(state)||!accepted||!db.confirmed())return trouble(r);
  r.slow=max(r.slow,u32((micros()-start+999)/1000));
  r.steps+=n;r.seq=state.writes;
  Storage fresh;fresh.directory=db.directory;Save check;
  if(!fresh.read(check)||fresh.blocked()||memcmp(&state,&check,sizeof(Save))){
   fail(r,"reload",0);return false;
  }
  if(previous.writes&&(!fresh.readOne(check,1-db.lastGood)||memcmp(&previous,&check,sizeof(Save)))){
   fail(r,"previous",0);return false;
  }
  FileReader file;int rc=0;u8 data[16+sizeof(Save)];
  if(!file.open(db.recoveryPath(),nullptr,&rc)||file.size(&rc)!=sizeof(data)||
     !file.read(0,data,sizeof(data),&rc)||get32(data)!=0x53554750u||get32(data+4)!=5||
     get32(data+8)!=sizeof(Save)||get32(data+12)!=checksum(data+16,sizeof(Save))||
     memcmp(&state,data+16,sizeof(Save))){
   fail(r,"mirror",rc);return false;
  }
  return true;
 }
 void record(Report& r){
  uint64_t total=0,freeBytes=0;
  int rc=sceAppMgrGetDevInfo("ux0:",&total,&freeBytes);
  char space[110];saveio::describeSpace(space,rc,total,freeBytes);
  auto line=fmt("PGST90002 v%s session=%s pass=%d trigger=%s result=%s steps=%d seq=%u slowest_batch_ms=%u "
    "slot=%s stage=%s code=0x%08X attempts=%u held=%s reopened=%s %s\n",
    appVersion,session.c_str(),r.pass,r.pass==1?"boot":"button",r.ok()?"PASS":"FAIL",
    r.steps,r.seq,r.slow,r.slot.c_str(),r.stage.c_str(),u32(r.code),r.tries,
    reading(r.old).c_str(),reading(r.fresh).c_str(),space);
  r.reportCode=reportLine(line);
  log("Probe pass=%d result=%s summary=%s held=%s reopened=%s",r.pass,r.ok()?"PASS":"FAIL",
      reading(r.reportCode).c_str(),reading(r.old).c_str(),reading(r.fresh).c_str());
 }
 public:
 explicit Test(Display& panel):screen(panel){}
 ~Test(){closeMarker();db.close();}
 Report run(){
  Report r;r.pass=++pass;screen.draw(r);
  if(pass!=1||init(r)){
   // The first operation after the button is a normal worker save. Do
   // not hide a post-resume error with a preliminary test write or log.
   for(int g=0;g<8;g++){
    bool okay=group(1+(g&1),r);
    if(!g)compare(r);
    if(!okay)break;
    if(g!=7)screen.draw(r);
   }
   if(r.steps==count&&r.stage=="init")r.stage="done";
  }
  r.busy=false;record(r);screen.draw(r);
  return r;
 }
#ifdef PGST_PROBE_QA
 void stale(){
  // Inject only in a QA build, using a guaranteed invalid read-only ID.
  closeMarker();handle=0x3ffffffe;
 }
#endif
};
int run(){
 Display panel;
 if(!panel.init())return 2;
 Test test(panel);
 auto result=test.run();
#ifdef PGST_PROBE_QA
 if(!result.ok()||result.warning()||!panel.capture("first"))return 3;
 result=test.run();
 if(!result.ok()||result.warning()||result.old!=0||!panel.capture("repeat"))return 4;
 test.stale();result=test.run();
 if(!result.ok()||result.old>=0||result.fresh!=0||!panel.capture("stale"))return 5;
 Report failure{};failure.pass=4;failure.busy=false;failure.steps=5;
 failure.stage="recheck";failure.slot="b";failure.code=int(0x8001000du);
 failure.reportCode=int(0x8001001cu);
 if(!panel.draw(failure)||!panel.capture("error"))return 6;
 log("QA preview complete");return 0;
#else
 u32 held=~0u;
 for(;;){
  sceDisplayWaitVblankStart();
  SceCtrlData pad{};
  if(sceCtrlPeekBufferPositive(0,&pad,1)<=0)continue;
  const u32 pressed=pad.buttons&~held;held=pad.buttons;
  if(pressed&SCE_CTRL_CROSS)break;
  if((pressed&SCE_CTRL_CIRCLE)&&result.ok()){
   result=test.run();held=~0u;
  }
 }
 return result.ok()?0:1;
#endif
}
}
int main(){
 int rc=run();
 sceKernelExitProcess(rc);
 return rc;
}
