namespace deviceTest {
static void run(){
 using G=Language;
 const G known[]={G::Japanese,G::English,G::French,G::Spanish,G::German,G::Italian,
  G::English,G::Portuguese,G::Russian,G::Korean,G::Hant,G::Hans,
  G::English,G::English,G::English,G::English,G::Polish,G::Portuguese,G::English,G::Turkish};
 for(int i=0;i<20;i++)assert(systemLanguage(i)==known[i]);
 for(int id:{-1,20,255,65536})assert(systemLanguage(id)==G::English);
 assert(int(G::Count)==15);
 DevicePrefs cfg;
 assert(cfg.valid()&&cfg.directScene()&&cfg.preset()==3&&Options{}.swap==1);
 assert(cfg.pad.physical(Ok)==Back&&cfg.pad.physical(Back)==Ok);
 assert(cfg.pad.decode(Back|Tri|Start)==(Ok|Tri|Start));
 assert(!cfg.pad.assign(Ok,Back|R)&&!cfg.pad.assign(0,Back)&&!cfg.pad.assign(4096,Back));
 for(int i=0;i<12;i++)for(int j=0;j<12;j++){
  const u32 action=1u<<i,key=1u<<j,occupant=cfg.pad.decode(key),old=cfg.pad.physical(action);
  assert(cfg.pad.assign(action,key)&&cfg.pad.physical(action)==key&&cfg.pad.physical(occupant)==old);
  assert(cfg.valid());
  for(u32 bits=0;bits<4096;bits++){
   u32 state=cfg.pad.decode(bits);
   for(int a=0;a<12;a++)assert(bool(bits&cfg.pad.physical(1u<<a))==bool(state&(1u<<a)));
  }
 }
 std::filesystem::create_directories("build/testsave");
 Storage db;db.directory="build/testsave/prefs-";
 for(int i=0;i<2;++i)std::filesystem::remove(db.devicePath(i));
 assert(!db.readDevice(cfg));
 cfg.pad=PadMap{};cfg.language=G::French;assert(db.saveDevice(cfg));
 cfg.quality=Quality::Native;cfg.language=G::Thai;cfg.pad.assign(Ok,L);assert(db.saveDevice(cfg));
 DevicePrefs check;assert(db.readDevice(check));
 assert(check.language==G::Thai&&check.directScene()&&check.pad.physical(Ok)==L);
 assert(check.revision==2);
 auto invalid=check;invalid.pad.slot[0]=invalid.pad.slot[1];assert(!db.saveDevice(invalid));
 invalid=check;invalid.language=G::Count;assert(!db.saveDevice(invalid));
 invalid=check;invalid.quality=Quality(125);assert(!db.saveDevice(invalid));
 std::filesystem::resize_file(db.devicePath(0),11);
 assert(db.readDevice(check)&&check.language==G::French&&check.revision==1);
 assert(check.pad.physical(Ok)==Back);
 assert(db.saveDevice(check)&&check.revision==2);
 // Write authentic v1 payloads for every older graphics combination.
 // Normalise only after validation, preserving byte offsets and revision.
 assert(sizeof(DevicePrefs)==20&&check.directScene());
 for(int mode:{0,1,2,3,0,3,2,1,0}){
  DevicePrefs prior=check;
  ++prior.revision;prior.quality=mode==3?Quality::Fast:Quality(mode);
  prior.direct=mode==3;
  u32 header[]={0x31504750u,1,sizeof(prior),checksum(&prior,sizeof(prior))};
  const auto path=db.devicePath(prior.revision&1);
  FILE* file=fopen(path.c_str(),"wb");assert(file);
  assert(fwrite(header,1,sizeof(header),file)==sizeof(header));
  assert(fwrite(&prior,1,sizeof(prior),file)==sizeof(prior));assert(!fclose(file));
  assert(db.readDevice(check)&&check.valid()&&check.directScene()&&check.preset()==3);
  assert(check.language==G::French&&check.pad.physical(Ok)==Back&&check.revision==prior.revision);
  file=fopen(path.c_str(),"rb");DevicePrefs unchanged;
  assert(file&&!fseek(file,sizeof(header),SEEK_SET));
  assert(fread(&unchanged,1,sizeof(prior),file)==sizeof(prior)&&!fclose(file));
  assert(!memcmp(&prior,&unchanged,sizeof(prior)));
  assert(db.saveDevice(check));
  DevicePrefs restored;assert(db.readDevice(restored));
  assert(!memcmp(&restored,&check,sizeof(check)));
 }
 invalid=check;invalid.direct=2;assert(!invalid.valid()&&!db.saveDevice(invalid));
 assert(db.saveDevice(check));
 std::filesystem::resize_file(db.devicePath(check.revision&1),11);
 assert(db.readDevice(check)&&check.directScene()&&check.pad.physical(Ok)==Back);
 printf("Single 960x544, v1 preferences migration, invalid flag and fallback OK\n");
 printf("15 languages, 20 system codes, all 144 assignments x 4096 chords, preferences recovery OK\n");
}
}
