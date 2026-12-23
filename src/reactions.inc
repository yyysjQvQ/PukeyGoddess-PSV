#pragma once
// From the 94 default rows of CT_MovieSource_Fam_V3. See tools/reactions.py.
namespace pg {
enum class FamMotion : unsigned char {Cheers, DrinkStrong, DrinkWeak, Idle, Puke, ResultStrong, ResultWeak, Suggest, SuggestYes};
struct FamChoice {FamMotion action;int level,tenth,low,high,phase;const char* clip;};
inline constexpr FamChoice famChoices[]={
 {FamMotion::Cheers,1,-1,0,2147483647,-1,"T_FAM_CHEERS_A_TYPEA"}, // Cheer_A_00
 {FamMotion::Cheers,2,-1,0,26,-1,"T_FAM_CHEERS_A_TYPEA"}, // Cheer_A_00
 {FamMotion::Cheers,2,-1,27,2147483647,-1,"T_FAM_CHEERS_A_TYPEB"}, // Cheer_B_00
 {FamMotion::Cheers,3,-1,0,26,-1,"T_FAM_CHEERS_A_TYPEA"}, // Cheer_A_00
 {FamMotion::Cheers,3,-1,27,2147483647,-1,"T_FAM_CHEERS_A_TYPEB"}, // Cheer_B_00
 {FamMotion::Cheers,4,-1,0,2147483647,-1,"T_FAM_CHEERS_A_TYPEC_01"}, // Cheer_C_00
 {FamMotion::Cheers,5,0,0,35,-1,"T_FAM_CHEERS_A_TYPEA"}, // Cheer_A_00
 {FamMotion::Cheers,5,0,36,2147483647,-1,"T_FAM_CHEERS_A_TYPEB"}, // Cheer_B_00
 {FamMotion::Cheers,5,1,0,2147483647,-1,"T_FAM_CHEERS_A_TYPEC_01"}, // Cheer_C_00
 {FamMotion::DrinkStrong,1,-1,0,2147483647,-1,"T_FAM_DRINK_A_TYPEA_02"}, // Drink_Strong_A_00
 {FamMotion::DrinkStrong,2,-1,0,26,-1,"T_FAM_DRINK_A_TYPEA_02"}, // Drink_Strong_A_00
 {FamMotion::DrinkStrong,2,-1,27,2147483647,-1,"T_FAM_DRINK_B_TYPEA_02"}, // Drink_Strong_B_00
 {FamMotion::DrinkStrong,3,-1,0,26,-1,"T_FAM_DRINK_A_TYPEA_02"}, // Drink_Strong_A_00
 {FamMotion::DrinkStrong,3,-1,27,2147483647,-1,"T_FAM_DRINK_B_TYPEA_02"}, // Drink_Strong_B_00
 {FamMotion::DrinkStrong,4,-1,0,2147483647,-1,"T_FAM_DRINK_A_TYPEC_02"}, // Drink_Strong_C_00
 {FamMotion::DrinkStrong,5,0,0,35,-1,"T_FAM_DRINK_A_TYPEA_02"}, // Drink_Strong_A_00
 {FamMotion::DrinkStrong,5,0,36,2147483647,-1,"T_FAM_DRINK_B_TYPEA_02"}, // Drink_Strong_B_00
 {FamMotion::DrinkStrong,5,1,0,2147483647,-1,"T_FAM_DRINK_A_TYPEC_02"}, // Drink_Strong_C_00
 {FamMotion::DrinkWeak,1,-1,0,2147483647,-1,"T_FAM_DRINK_A_TYPEA_01"}, // Drink_Weak_A_00
 {FamMotion::DrinkWeak,2,-1,0,26,-1,"T_FAM_DRINK_A_TYPEA_01"}, // Drink_Weak_A_00
 {FamMotion::DrinkWeak,2,-1,27,2147483647,-1,"T_FAM_DRINK_B_TYPEA_01"}, // Drink_Weak_B_00
 {FamMotion::DrinkWeak,3,-1,0,26,-1,"T_FAM_DRINK_A_TYPEA_01"}, // Drink_Weak_A_00
 {FamMotion::DrinkWeak,3,-1,27,2147483647,-1,"T_FAM_DRINK_B_TYPEA_01"}, // Drink_Weak_B_00
 {FamMotion::DrinkWeak,4,-1,0,2147483647,-1,"T_FAM_DRINK_A_TYPEC_01"}, // Drink_Weak_C_00
 {FamMotion::DrinkWeak,5,0,0,35,-1,"T_FAM_DRINK_A_TYPEA_01"}, // Drink_Weak_A_00
 {FamMotion::DrinkWeak,5,0,36,2147483647,-1,"T_FAM_DRINK_B_TYPEA_01"}, // Drink_Weak_B_00
 {FamMotion::DrinkWeak,5,1,0,2147483647,-1,"T_FAM_DRINK_A_TYPEC_01"}, // Drink_Weak_C_00
 {FamMotion::Idle,1,-1,0,8,0,"T_FAM_STANDBY_A_TYPEA_01"}, // Idle_A_00
 {FamMotion::Idle,1,-1,9,2147483647,1,"T_FAM_STANDBY_A_TYPEA_03"}, // Idle_A_02
 {FamMotion::Idle,2,-1,0,8,0,"T_FAM_STANDBY_A_TYPEA_01"}, // Idle_A_00
 {FamMotion::Idle,2,-1,9,26,1,"T_FAM_STANDBY_A_TYPEA_03"}, // Idle_A_02
 {FamMotion::Idle,2,-1,27,2147483647,2,"T_FAM_STANDBY_A_TYPEB_02"}, // Idle_B_01
 {FamMotion::Idle,3,-1,0,13,0,"T_FAM_STANDBY_A_TYPEA_01"}, // Idle_A_00
 {FamMotion::Idle,3,-1,14,26,1,"T_FAM_STANDBY_A_TYPEA_03"}, // Idle_A_02
 {FamMotion::Idle,3,-1,27,40,2,"T_FAM_STANDBY_A_TYPEB_02"}, // Idle_B_01
 {FamMotion::Idle,3,-1,41,2147483647,3,"T_FAM_STANDBY_A_TYPEB"}, // Idle_B_00
 {FamMotion::Idle,4,-1,0,35,4,"T_FAM_STANDBY_A_TYPEC_03"}, // Idle_C_03
 {FamMotion::Idle,4,-1,36,2147483647,4,"T_FAM_STANDBY_A_TYPEC_01"}, // Idle_C_01
 {FamMotion::Idle,5,0,0,18,0,"T_FAM_STANDBY_A_TYPEA_01"}, // Idle_A_00
 {FamMotion::Idle,5,0,19,35,1,"T_FAM_STANDBY_A_TYPEA_03"}, // Idle_A_02
 {FamMotion::Idle,5,0,36,54,2,"T_FAM_STANDBY_A_TYPEB_02"}, // Idle_B_01
 {FamMotion::Idle,5,0,55,2147483647,3,"T_FAM_STANDBY_A_TYPEB"}, // Idle_B_00
 {FamMotion::Idle,5,1,0,35,4,"T_FAM_STANDBY_A_TYPEC_03"}, // Idle_C_03
 {FamMotion::Idle,5,1,36,2147483647,4,"T_FAM_STANDBY_A_TYPEC_01"}, // Idle_C_01
 {FamMotion::Puke,1,-1,0,2147483647,-1,"pair:fall"}, // Puke_00
 {FamMotion::Puke,2,-1,0,2147483647,-1,"pair:recover"}, // Puke_01
 {FamMotion::Puke,3,-1,0,2147483647,-1,"T_FAM_PUKE_A_03"}, // Puke_02
 {FamMotion::Puke,4,-1,0,2147483647,-1,"T_FAM_PUKE_A_05"}, // Puke_04
 {FamMotion::Puke,5,0,0,2147483647,-1,"T_FAM_PUKE_A_03"}, // Puke_02
 {FamMotion::Puke,5,1,0,2147483647,-1,"T_FAM_STANDBY_A_TYPEC_04"}, // Idle_C_04
 {FamMotion::ResultStrong,1,-1,0,2147483647,-1,"T_FAM_RESULT_A_TYPEA_02"}, // Result_A_00
 {FamMotion::ResultStrong,2,-1,0,26,-1,"T_FAM_RESULT_A_TYPEA_02"}, // Result_A_00
 {FamMotion::ResultStrong,2,-1,27,2147483647,-1,"T_FAM_RESULT_A_TYPEB_02"}, // Result_B_00
 {FamMotion::ResultStrong,3,-1,0,26,-1,"T_FAM_RESULT_A_TYPEA_02"}, // Result_A_00
 {FamMotion::ResultStrong,3,-1,27,40,-1,"T_FAM_RESULT_A_TYPEB_02"}, // Result_B_00
 {FamMotion::ResultStrong,3,-1,41,2147483647,-1,"T_FAM_RESULT_A_TYPEC"}, // Result_C_00
 {FamMotion::ResultStrong,4,-1,0,2147483647,-1,"T_FAM_STANDBY_A_TYPEC_07"}, // Idle_C_07
 {FamMotion::ResultStrong,5,0,0,35,-1,"T_FAM_RESULT_A_TYPEA_02"}, // Result_A_00
 {FamMotion::ResultStrong,5,0,36,54,-1,"T_FAM_RESULT_A_TYPEB_02"}, // Result_B_00
 {FamMotion::ResultStrong,5,0,55,2147483647,-1,"T_FAM_RESULT_A_TYPEC"}, // Result_C_00
 {FamMotion::ResultStrong,5,1,0,2147483647,-1,"T_FAM_STANDBY_A_TYPEC_07"}, // Idle_C_07
 {FamMotion::ResultWeak,1,-1,0,2147483647,-1,"pair:judgeB"}, // Result_B_01
 {FamMotion::ResultWeak,2,-1,0,26,-1,"pair:judgeA"}, // Result_A_01
 {FamMotion::ResultWeak,2,-1,27,2147483647,-1,"pair:judgeB"}, // Result_B_01
 {FamMotion::ResultWeak,3,-1,0,26,-1,"pair:judgeA"}, // Result_A_01
 {FamMotion::ResultWeak,3,-1,27,40,-1,"pair:judgeB"}, // Result_B_01
 {FamMotion::ResultWeak,3,-1,41,2147483647,-1,"pair:judgeC"}, // Result_C_01
 {FamMotion::ResultWeak,4,-1,0,2147483647,-1,"pair:idle"}, // Idle_C_02
 {FamMotion::ResultWeak,5,0,0,35,-1,"pair:judgeA"}, // Result_A_01
 {FamMotion::ResultWeak,5,0,36,54,-1,"pair:judgeB"}, // Result_B_01
 {FamMotion::ResultWeak,5,0,55,2147483647,-1,"pair:judgeC"}, // Result_C_01
 {FamMotion::ResultWeak,5,1,0,2147483647,-1,"pair:idle"}, // Idle_C_02
 {FamMotion::Suggest,1,-1,0,2147483647,-1,"T_FAM_SUGGEST_A_TYPEA"}, // Suggest_A_00
 {FamMotion::Suggest,2,-1,0,26,-1,"T_FAM_SUGGEST_A_TYPEA"}, // Suggest_A_00
 {FamMotion::Suggest,2,-1,27,2147483647,-1,"T_FAM_SUGGEST_A_TYPEB"}, // Suggest_B_00
 {FamMotion::Suggest,3,-1,0,26,-1,"T_FAM_SUGGEST_A_TYPEA"}, // Suggest_A_00
 {FamMotion::Suggest,3,-1,27,40,-1,"T_FAM_SUGGEST_A_TYPEB"}, // Suggest_B_00
 {FamMotion::Suggest,3,-1,41,2147483647,-1,"T_FAM_SUGGEST_A_TYPEC"}, // Suggest_C_00
 {FamMotion::Suggest,4,-1,0,2147483647,-1,"T_FAM_STANDBY_A_TYPEC_05"}, // Idle_C_05
 {FamMotion::Suggest,5,0,0,35,-1,"T_FAM_SUGGEST_A_TYPEA"}, // Suggest_A_00
 {FamMotion::Suggest,5,0,36,54,-1,"T_FAM_SUGGEST_A_TYPEB"}, // Suggest_B_00
 {FamMotion::Suggest,5,0,55,2147483647,-1,"T_FAM_SUGGEST_A_TYPEC"}, // Suggest_C_00
 {FamMotion::Suggest,5,1,0,2147483647,-1,"T_FAM_STANDBY_A_TYPEC_05"}, // Idle_C_05
 {FamMotion::SuggestYes,1,-1,0,2147483647,-1,"T_FAM_YES_A_TYPEA"}, // Suggest_Yes_A_00
 {FamMotion::SuggestYes,2,-1,0,26,-1,"T_FAM_YES_A_TYPEA"}, // Suggest_Yes_A_00
 {FamMotion::SuggestYes,2,-1,27,2147483647,-1,"T_FAM_YES_A_TYPEB"}, // Suggest_Yes_B_00
 {FamMotion::SuggestYes,3,-1,0,26,-1,"T_FAM_YES_A_TYPEA"}, // Suggest_Yes_A_00
 {FamMotion::SuggestYes,3,-1,27,40,-1,"T_FAM_YES_A_TYPEB"}, // Suggest_Yes_B_00
 {FamMotion::SuggestYes,3,-1,41,2147483647,-1,"T_FAM_YES_A_TYPEC"}, // Suggest_Yes_C_00
 {FamMotion::SuggestYes,4,-1,0,2147483647,-1,"T_FAM_STANDBY_A_TYPEC_06"}, // Idle_C_06
 {FamMotion::SuggestYes,5,0,0,35,-1,"T_FAM_YES_A_TYPEA"}, // Suggest_Yes_A_00
 {FamMotion::SuggestYes,5,0,36,54,-1,"T_FAM_YES_A_TYPEB"}, // Suggest_Yes_B_00
 {FamMotion::SuggestYes,5,0,55,2147483647,-1,"T_FAM_YES_A_TYPEC"}, // Suggest_Yes_C_00
 {FamMotion::SuggestYes,5,1,0,2147483647,-1,"T_FAM_STANDBY_A_TYPEC_06"}, // Idle_C_06
};
inline const FamChoice& famPick(FamMotion action,int level,int round,int alcohol){
 for(const auto& r:famChoices)if(r.action==action&&r.level==level&&(r.tenth<0||r.tenth==int(round%10==0))&&
    r.low<=alcohol&&r.high>=alcohol)return r;
 return famChoices[0];
}
}
