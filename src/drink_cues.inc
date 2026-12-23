// Generated from CS_FamAnim_Drink_* by tools/drink_cues.py.
#pragma once
namespace pg {namespace drinkCues {
constexpr float finalAt=4.1000f;
constexpr const char* finalLine="BATTLE_D-HIGH_PHASE000_000";
inline float reaction(const char* film){
 switch(tag(film)){
 case 0x1454e9fdu:return 1.8000f; // T_FAM_DRINK_A_TYPEA_01
 case 0x475816e6u:return 2.6000f; // T_FAM_DRINK_B_TYPEA_01
 case 0x602a58ffu:return 3.2000f; // T_FAM_DRINK_A_TYPEC_01
 case 0x1154e544u:return 2.2000f; // T_FAM_DRINK_A_TYPEA_02
 case 0x46581553u:return 2.6000f; // T_FAM_DRINK_B_TYPEA_02
 case 0x612a5a92u:return 3.4000f; // T_FAM_DRINK_A_TYPEC_02
 default:return 1.8000f;
 }
}
}}
