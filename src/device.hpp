#pragma once
#include "base.hpp"
namespace pg {
// Stable on disk, also used to index the language directory in strings.bin.
enum class Language:u8 {Hans,Hant,Japanese,English,Korean,French,German,Spanish,SpanishLA,Italian,Polish,Russian,Portuguese,Turkish,Thai,Count};
enum class Quality:u8 {Fast,Balanced,Native};
// These are the three image tracks present in the PC release. Their
// decoded audio streams are identical and share one stereo bank item.
inline const char* introMovie(Language lang){
 return lang==Language::Japanese?"T_PRERENDER_OP_JP":lang<=Language::Hant?"T_PRERENDER_OP_SC":"T_PRERENDER_OP_EN";
}
inline const char* titleArt(Language lang){
 return lang==Language::Japanese?"logoen":lang<=Language::Hant?"logo":"logoEnglish";
}
Language systemLanguage(int id);
Language initialLanguage();
const char* languageName(Language);
const char* languageCode(Language);

// Logical action -> physical bit index. Cross and Circle retain their raw
// indices 4 and 5. Sticks and touch stay independent of this permutation.
struct PadMap {
 u8 slot[12]={0,1,2,3,5,4,6,7,8,9,10,11};
 bool valid()const{
  u32 used=0;
  for(u8 bit:slot){if(bit>=12)return false;used|=1u<<bit;}
  return used==4095u;
 }
 static bool single(u32 key){return key&&key<4096u&&!(key&(key-1));}
 u32 physical(u32 action)const{
  for(int i=0;i<12;i++)if(action==(1u<<i))return 1u<<slot[i];
  return 0;
 }
 u32 decode(u32 raw)const{
  if(!raw)return 0;
  u32 logical=0;
  for(int i=0;i<12;i++)logical|=((raw>>slot[i])&1u)<<i;
  return logical;
 }
 bool assign(u32 action,u32 key){
  if(!single(action)||!single(key)||!valid())return false;
  int i=0,j=0;
  while(action!=(1u<<i))i++;
  while(key!=(1u<<slot[j]))j++;
  std::swap(slot[i],slot[j]);
  return true;
 }
};
struct DevicePrefs {
 u32 revision=0;
 PadMap pad;
 Language language=Language::Hans;
 Quality quality=Quality::Fast;
 // Keep the two graphics bytes in the 20-byte v1 record. Older builds
 // use mesh 0 and flag 1 for the panel-resolution performance path.
 u8 direct=1,spare=0;
 static constexpr int directPreset=3;
 void usePanel(){quality=Quality::Fast;direct=1;}
 bool directScene()const{return quality==Quality::Fast&&direct==1;}
 int preset()const{return directPreset;}
 bool valid()const{return pad.valid()&&language<Language::Count&&quality<=Quality::Native&&direct<=1;}
};
}
