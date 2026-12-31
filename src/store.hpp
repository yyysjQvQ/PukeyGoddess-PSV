#pragma once
#include "rules.hpp"
#include "save_io.hpp"
#include "device.hpp"
#include "search_props.inc"
#include <unordered_map>
namespace pg {
struct Options{
 int master=90,music=70,speech=100,fx=88;
 int speed=2,sensitivity=5,invert=0,effects=2,fov=int(entry::fov),pace=5;
 // Keep the 32-bit cap in the original journal slot.
 int swap=1,autoText=0,animation=1,fpsLimit=60,showFps=0;
};
enum Checkpoint:int {Empty,BeforeDuel,InBar,FinalQuestion,LastChoice,OpenStory,PostDuel};
struct Record{
 Profile profile;
 Run run;
 Random rng;
 int checkpoint=Empty;
};
struct Settlement{
 int result=0,round=1,life=0,turn=1;
 int player=0,femme=0,cap=0,fcap=0;
 int xp=0,coins=0,over=0,startLv=1,deltaF=0;
};
struct Save{
 Options settings;
 Record current;
 u32 writes=0;
 Settlement last;
 // Keep the 440-byte v4 prefix unchanged. Only the selected campaign is
 // live. The second slot includes its own settlement for safe resumption.
 Record other;
 Settlement otherLast;
 const char* invalidGroup()const;
 bool valid()const;
 bool hasRun(bool challenge)const;
 const Record& slot(bool challenge)const;
 void selectRun(bool challenge);
 void shareUnlocks();
};
enum class JournalStatus{Normal,Recovered,Damaged,Protected};
// Published on the main thread only. Slot and stage point to fixed labels.
// Keep a readable fault code even when ux0: cannot accept a log entry.
struct SaveTrace {
 const char* slot=nullptr;
 const char* stage=nullptr;
 int code=0;
 unsigned attempts=0;
};
struct SaveWriter;
struct Storage{
 Storage()=default;
 Storage(const Storage&)=delete;
 Storage& operator=(const Storage&)=delete;
 ~Storage();
 SaveWriter*writer=nullptr;
 // Main-thread state only. The worker publishes its own result when drained.
 SaveIssue issue=SaveIssue::None;
 SaveTrace failure;
 const char* errorKey()const;
 bool confirmed()const;
 bool finish(Save&);
 bool request(Save&);bool poll(Save&);bool pending()const;bool close();
 string directory=userdir;
 bool enabled=true;
 string devicePath(int slot)const{return directory+(slot?"device-b.cfg":"device-a.cfg");}
 bool readDevice(DevicePrefs&)const;
 bool saveDevice(DevicePrefs&)const;
 bool readHints()const;
 bool saveHints(bool enabled)const;
 // Set once on load, before any worker is started. Only the worker
 // updates the physical slot while the queue is active.
 JournalStatus status=JournalStatus::Normal;
 int lastGood=-1;
 // Identity of the record we loaded or last verified. A recovered
 // profile may come from slot 2 while lastGood names the other primary.
 // This is runtime state only, never appended to a save.
 struct Origin{int slot=-1;u32 seq=0,hash=0;} origin;
 bool blocked()const{return status==JournalStatus::Protected||status==JournalStatus::Damaged;}
 string recoveryPath()const{return directory+"progress-rescue.dat";}
 bool read(Save&);
 bool write(Save&);
 bool eraseProgress(Save&);
 bool readOne(Save&,int slot);
 string filename(int slot)const{return directory+(slot?"progress-b.dat":"progress-a.dat");}
};
struct Texts{
 std::unordered_map<string,string> data;
 vector<string> keys;
 int misses=0;
 bool load(Language locale=Language::Hans);
 const string& get(const string& key);
 string randomLine(const string& prefix,Random &r)const;
 vector<string> matching(const string& prefix)const;
};
}
