// Separate from the fixed-layout story/challenge journal. A failed
// preferences write cannot invalidate either campaign.
static_assert(sizeof(DevicePrefs)==20&&std::is_trivially_copyable<DevicePrefs>::value,"preferences layout");
constexpr u32 deviceMagic=0x31504750u;
Language systemLanguage(int id){
 using G=Language;
 // SCE_SYSTEM_PARAM_LANG_*, in SDK order including both English and Portuguese variants.
 constexpr G map[]={G::Japanese,G::English,G::French,G::Spanish,G::German,G::Italian,
  G::English,G::Portuguese,G::Russian,G::Korean,G::Hant,G::Hans,
  G::English,G::English,G::English,G::English,G::Polish,G::Portuguese,G::English,G::Turkish};
 return id>=0&&id<int(sizeof(map)/sizeof(map[0]))?map[id]:G::English;
}
static constexpr const char* localeCodes[]={"zh-hans","zh-hant","ja","en","ko","fr","de","es","es-419","it","pl","ru","pt-br","tr","th"};
static constexpr const char* localeNames[]={"简体中文","繁體中文","日本語","English","한국어","Français","Deutsch","Español (España)","Español (Latinoamérica)","Italiano","Polski","Русский","Português (Brasil)","Türkçe","ไทย"};
static_assert(sizeof(localeCodes)/sizeof(localeCodes[0])==int(Language::Count)&&sizeof(localeNames)==sizeof(localeCodes),"language index");
const char* languageCode(Language l){return localeCodes[int(l<Language::Count?l:Language::English)];}
const char* languageName(Language l){return localeNames[int(l<Language::Count?l:Language::English)];}
Language initialLanguage(){
#ifdef __vita__
 int id=-1;
 SceAppUtilInitParam init{};SceAppUtilBootParam boot{};
 const bool started=sceAppUtilInit(&init,&boot)>=0;
 if(sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG,&id)<0)id=-1;
 if(started)sceAppUtilShutdown();
 log("First launch language: system %d -> %s",id,languageCode(systemLanguage(id)));
 return systemLanguage(id);
#else
 return Language::Hans;
#endif
}
static bool readPrefs(const string& path,DevicePrefs& out){
 FileReader file;if(!file.open(path))return false;
 Header head{};DevicePrefs tmp;
 bool ok=file.read(0,&head,sizeof(head))&&head.magic==deviceMagic&&head.version==1&&head.size==sizeof(tmp)&&
   file.read(sizeof(head),&tmp,sizeof(tmp))&&checksum(&tmp,sizeof(tmp))==head.hash&&tmp.valid();
 if(ok)out=tmp;
 return ok;
}
bool Storage::readDevice(DevicePrefs& prefs)const{
 if(!enabled)return false;
 DevicePrefs a,b;
 bool first=readPrefs(devicePath(0),a),second=readPrefs(devicePath(1),b);
 if(!first&&!second)return false;
 prefs=first&&(!second||int32_t(a.revision-b.revision)>0)?a:b;
 // Check the original checksum and choose the newer copy before
 // migrating. Loading must never overwrite either file.
 prefs.usePanel();return true;
}
bool Storage::saveDevice(DevicePrefs& prefs)const{
 if(!prefs.valid())return false;
 if(!enabled)return true;
 DevicePrefs next=prefs;next.usePanel();next.revision++;
 string path=devicePath(next.revision&1);
 Header head{deviceMagic,1,sizeof(next),checksum(&next,sizeof(next))};
 bool ok=writeRecord(path,head,next);
 DevicePrefs verify;
 if(!ok||!readPrefs(path,verify)||memcmp(&next,&verify,sizeof(next)))return false;
 prefs=next;return true;
}
