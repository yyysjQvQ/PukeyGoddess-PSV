// Generated from nine CS_Battle scripts by tools/battle_lines.py.
#pragma once
namespace pg {namespace battleLines {
constexpr float cardDelay=0.5000f;
struct Pool { const char* const* names; int count; };
template<size_t N> constexpr Pool pool(const char*const(&names)[N]){return {names,int(N)};}
constexpr const char* challenge3Keys[]={
 "BATTLE_BOTTLE_PHASE000_200",
 "BATTLE_BOTTLE_PHASE000_210",
 "BATTLE_BOTTLE_PHASE000_220",
 "BATTLE_BOTTLE_PHASE000_230",
 "BATTLE_BOTTLE_PHASE000_240",
 "BATTLE_BOTTLE_PHASE000_400",
 "BATTLE_BOTTLE_PHASE000_410",
 "BATTLE_BOTTLE_PHASE000_420",
 "BATTLE_BOTTLE_PHASE000_430",
 "BATTLE_BOTTLE_PHASE000_440",
 "BATTLE_BOTTLE_PHASE000_450",
 "BATTLE_BOTTLE_PHASE000_460",
 "BATTLE_BOTTLE_PHASE000_470",
 "BATTLE_BOTTLE_PHASE000_480",
 "BATTLE_BOTTLE_PHASE000_490",
};
constexpr auto challenge3=pool(challenge3Keys);
constexpr const char* challenge2Keys[]={
 "BATTLE_BOTTLE_PHASE000_100",
 "BATTLE_BOTTLE_PHASE000_110",
 "BATTLE_BOTTLE_PHASE000_120",
 "BATTLE_BOTTLE_PHASE000_130",
 "BATTLE_BOTTLE_PHASE000_140",
 "BATTLE_BOTTLE_PHASE000_400",
 "BATTLE_BOTTLE_PHASE000_410",
 "BATTLE_BOTTLE_PHASE000_420",
 "BATTLE_BOTTLE_PHASE000_430",
 "BATTLE_BOTTLE_PHASE000_440",
 "BATTLE_BOTTLE_PHASE000_450",
 "BATTLE_BOTTLE_PHASE000_460",
 "BATTLE_BOTTLE_PHASE000_470",
 "BATTLE_BOTTLE_PHASE000_480",
 "BATTLE_BOTTLE_PHASE000_490",
};
constexpr auto challenge2=pool(challenge2Keys);
constexpr const char* challenge1Keys[]={
 "BATTLE_BOTTLE_PHASE000_000",
 "BATTLE_BOTTLE_PHASE000_010",
 "BATTLE_BOTTLE_PHASE000_020",
 "BATTLE_BOTTLE_PHASE000_030",
 "BATTLE_BOTTLE_PHASE000_040",
 "BATTLE_BOTTLE_PHASE000_400",
 "BATTLE_BOTTLE_PHASE000_410",
 "BATTLE_BOTTLE_PHASE000_420",
 "BATTLE_BOTTLE_PHASE000_430",
 "BATTLE_BOTTLE_PHASE000_440",
 "BATTLE_BOTTLE_PHASE000_450",
 "BATTLE_BOTTLE_PHASE000_460",
 "BATTLE_BOTTLE_PHASE000_470",
 "BATTLE_BOTTLE_PHASE000_480",
 "BATTLE_BOTTLE_PHASE000_490",
};
constexpr auto challenge1=pool(challenge1Keys);
constexpr const char* level3Keys[]={
 "BATTLE_BOTTLE_PHASE000_200",
 "BATTLE_BOTTLE_PHASE000_210",
 "BATTLE_BOTTLE_PHASE000_220",
 "BATTLE_BOTTLE_PHASE000_230",
 "BATTLE_BOTTLE_PHASE000_240",
};
constexpr auto level3=pool(level3Keys);
constexpr const char* level2Keys[]={
 "BATTLE_BOTTLE_PHASE000_100",
 "BATTLE_BOTTLE_PHASE000_110",
 "BATTLE_BOTTLE_PHASE000_120",
 "BATTLE_BOTTLE_PHASE000_130",
 "BATTLE_BOTTLE_PHASE000_140",
};
constexpr auto level2=pool(level2Keys);
constexpr const char* level1Keys[]={
 "BATTLE_BOTTLE_PHASE000_000",
 "BATTLE_BOTTLE_PHASE000_010",
 "BATTLE_BOTTLE_PHASE000_020",
 "BATTLE_BOTTLE_PHASE000_030",
 "BATTLE_BOTTLE_PHASE000_040",
};
constexpr auto level1=pool(level1Keys);
constexpr const char* bottle1Keys[]={
 "BATTLE_BOTTLE_PHASE010_000",
 "BATTLE_BOTTLE_PHASE010_010",
 "BATTLE_BOTTLE_PHASE010_020",
};
constexpr auto bottle1=pool(bottle1Keys);
constexpr const char* bottle2Keys[]={
 "BATTLE_BOTTLE_PHASE020_000",
 "BATTLE_BOTTLE_PHASE020_010",
 "BATTLE_BOTTLE_PHASE020_020",
 "BATTLE_BOTTLE_PHASE020_030",
};
constexpr auto bottle2=pool(bottle2Keys);
constexpr const char* bottle3Keys[]={
 "BATTLE_BOTTLE_PHASE030_000",
 "BATTLE_BOTTLE_PHASE030_010",
 "BATTLE_BOTTLE_PHASE030_020",
 "BATTLE_BOTTLE_PHASE030_030",
};
constexpr auto bottle3=pool(bottle3Keys);
constexpr const char* bottle4HighKeys[]={
 "BATTLE_BOTTLE_PHASE040_100",
 "BATTLE_BOTTLE_PHASE040_110",
 "BATTLE_BOTTLE_PHASE040_120",
 "BATTLE_BOTTLE_PHASE040_130",
 "BATTLE_BOTTLE_PHASE040_140",
};
constexpr auto bottle4High=pool(bottle4HighKeys);
constexpr const char* bottle4Keys[]={
 "BATTLE_BOTTLE_PHASE040_000",
 "BATTLE_BOTTLE_PHASE040_010",
 "BATTLE_BOTTLE_PHASE040_020",
 "BATTLE_BOTTLE_PHASE040_030",
 "BATTLE_BOTTLE_PHASE040_040",
};
constexpr auto bottle4=pool(bottle4Keys);
constexpr const char* firstKeys[]={
 "BATTLE_B-CHOICE_PHASE000_000",
};
constexpr auto first=pool(firstKeys);
constexpr const char* laterKeys[]={
 "BATTLE_B-CHOICE_PHASE000_010",
 "BATTLE_B-CHOICE_PHASE000_020",
 "BATTLE_B-CHOICE_PHASE000_030",
 "BATTLE_B-CHOICE_PHASE000_040",
 "BATTLE_B-CHOICE_PHASE000_050",
};
constexpr auto later=pool(laterKeys);
constexpr const char* cancel0Keys[]={
 "BATTLE_B-CANCEL_PHASE000_000",
 "BATTLE_B-CANCEL_PHASE000_010",
 "BATTLE_B-CANCEL_PHASE000_020",
 "BATTLE_B-CANCEL_PHASE000_030",
};
constexpr auto cancel0=pool(cancel0Keys);
constexpr const char* cancel2Keys[]={
 "BATTLE_B-CANCEL_PHASE020_000",
 "BATTLE_B-CANCEL_PHASE020_010",
 "BATTLE_B-CANCEL_PHASE020_020",
 "BATTLE_B-CANCEL_PHASE020_030",
};
constexpr auto cancel2=pool(cancel2Keys);
constexpr const char* cancel4Keys[]={
 "BATTLE_B-CANCEL_PHASE040_000",
 "BATTLE_B-CANCEL_PHASE040_010",
 "BATTLE_B-CANCEL_PHASE040_020",
 "BATTLE_B-CANCEL_PHASE040_030",
 "BATTLE_B-CANCEL_PHASE040_040",
 "BATTLE_B-CANCEL_PHASE040_050",
};
constexpr auto cancel4=pool(cancel4Keys);
constexpr const char* confirm0Keys[]={
 "BATTLE_B-CONFIRM_PHASE000_000",
 "BATTLE_B-CONFIRM_PHASE000_010",
 "BATTLE_B-CONFIRM_PHASE000_020",
 "BATTLE_B-CONFIRM_PHASE000_030",
};
constexpr auto confirm0=pool(confirm0Keys);
constexpr const char* confirm2Keys[]={
 "BATTLE_B-CONFIRM_PHASE020_000",
 "BATTLE_B-CONFIRM_PHASE020_010",
 "BATTLE_B-CONFIRM_PHASE020_020",
 "BATTLE_B-CONFIRM_PHASE020_030",
};
constexpr auto confirm2=pool(confirm2Keys);
constexpr const char* confirm4Keys[]={
 "BATTLE_B-CONFIRM_PHASE040_000",
 "BATTLE_B-CONFIRM_PHASE040_010",
 "BATTLE_B-CONFIRM_PHASE040_020",
 "BATTLE_B-CONFIRM_PHASE040_030",
 "BATTLE_B-CONFIRM_PHASE040_040",
 "BATTLE_B-CONFIRM_PHASE040_050",
};
constexpr auto confirm4=pool(confirm4Keys);
constexpr const char* hand0Keys[]={
 "BATTLE_D-TRICK_PHASE000_000",
 "BATTLE_D-TRICK_PHASE000_010",
 "BATTLE_D-TRICK_PHASE000_020",
 "BATTLE_D-TRICK_PHASE000_030",
};
constexpr auto hand0=pool(hand0Keys);
constexpr const char* hand2Keys[]={
 "BATTLE_D-TRICK_PHASE020_000",
 "BATTLE_D-TRICK_PHASE020_010",
 "BATTLE_D-TRICK_PHASE020_020",
 "BATTLE_D-TRICK_PHASE020_030",
};
constexpr auto hand2=pool(hand2Keys);
constexpr const char* hand4Keys[]={
 "BATTLE_D-TRICK_PHASE040_000",
 "BATTLE_D-TRICK_PHASE040_010",
 "BATTLE_D-TRICK_PHASE040_020",
 "BATTLE_D-TRICK_PHASE040_030",
};
constexpr auto hand4=pool(hand4Keys);
constexpr const char* lastKeys[]={
 "BATTLE_CHEERS_PHASE999_000",
};
constexpr auto last=pool(lastKeys);
constexpr const char* cheers0Keys[]={
 "BATTLE_CHEERS_PHASE000_000",
 "BATTLE_CHEERS_PHASE000_010",
 "BATTLE_CHEERS_PHASE000_020",
 "BATTLE_CHEERS_PHASE000_030",
 "BATTLE_CHEERS_PHASE000_040",
};
constexpr auto cheers0=pool(cheers0Keys);
constexpr const char* cheers2Keys[]={
 "BATTLE_CHEERS_PHASE020_000",
 "BATTLE_CHEERS_PHASE020_010",
 "BATTLE_CHEERS_PHASE020_020",
 "BATTLE_CHEERS_PHASE020_030",
 "BATTLE_CHEERS_PHASE020_040",
 "BATTLE_CHEERS_PHASE020_050",
};
constexpr auto cheers2=pool(cheers2Keys);
constexpr const char* cheers4Keys[]={
 "BATTLE_CHEERS_PHASE040_000",
 "BATTLE_CHEERS_PHASE040_010",
 "BATTLE_CHEERS_PHASE040_020",
 "BATTLE_CHEERS_PHASE040_030",
 "BATTLE_CHEERS_PHASE040_040",
 "BATTLE_CHEERS_PHASE040_050",
};
constexpr auto cheers4=pool(cheers4Keys);
constexpr const char* low0Keys[]={
 "BATTLE_D-LOW_PHASE000_000",
 "BATTLE_D-LOW_PHASE000_010",
 "BATTLE_D-LOW_PHASE000_020",
 "BATTLE_D-LOW_PHASE000_030",
};
constexpr auto low0=pool(low0Keys);
constexpr const char* low4Keys[]={
 "BATTLE_D-LOW_PHASE040_000",
 "BATTLE_D-LOW_PHASE040_010",
 "BATTLE_D-LOW_PHASE040_020",
 "BATTLE_D-LOW_PHASE040_030",
};
constexpr auto low4=pool(low4Keys);
constexpr const char* high0Keys[]={
 "BATTLE_D-HIGH_PHASE000_000",
 "BATTLE_D-HIGH_PHASE000_010",
 "BATTLE_D-HIGH_PHASE000_020",
 "BATTLE_D-HIGH_PHASE000_030",
 "BATTLE_D-HIGH_PHASE000_040",
};
constexpr auto high0=pool(high0Keys);
constexpr const char* high4Keys[]={
 "BATTLE_D-HIGH_PHASE040_000",
 "BATTLE_D-HIGH_PHASE040_010",
 "BATTLE_D-HIGH_PHASE040_020",
 "BATTLE_D-HIGH_PHASE040_030",
 "BATTLE_D-HIGH_PHASE040_040",
 "BATTLE_D-HIGH_PHASE040_050",
};
constexpr auto high4=pool(high4Keys);
constexpr const char* overKeys[]={
 "BATTLE_WIN_PHASE010_010",
 "BATTLE_WIN_PHASE010_030",
};
constexpr auto over=pool(overKeys);
constexpr const char* highTableKeys[]={
 "BATTLE_WIN_PHASE000_010",
 "BATTLE_WIN_PHASE000_020",
};
constexpr auto highTable=pool(highTableKeys);
constexpr const char* win0Keys[]={
 "BATTLE_WIN_PHASE000_000",
 "BATTLE_WIN_PHASE000_010",
 "BATTLE_WIN_PHASE000_020",
};
constexpr auto win0=pool(win0Keys);
constexpr const char* win1Keys[]={
 "BATTLE_WIN_PHASE010_000",
 "BATTLE_WIN_PHASE010_020",
 "BATTLE_WIN_PHASE010_040",
};
constexpr auto win1=pool(win1Keys);
constexpr const char* win4Keys[]={
 "BATTLE_WIN_PHASE040_000",
 "BATTLE_WIN_PHASE040_010",
};
constexpr auto win4=pool(win4Keys);
}}
