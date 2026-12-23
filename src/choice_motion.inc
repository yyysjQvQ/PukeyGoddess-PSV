// Regenerate with tools/choice_motion.py. Durations in seconds, offsets in Vita pixels.
#pragma once
namespace pg {namespace choice {
constexpr float flipWidth=129.280000f,flipHeight=130.816000f;
constexpr float flipDim=0.500000f;
struct CoinKey {float t,y,slope;};
constexpr CoinKey resultMotion[]={
 {0.000000f,-150.000000f,0.000000f},
 {0.250000f,0.000000f,449.999990f},
 {0.300000f,15.000000f,0.000000f},
 {0.350000f,0.000000f,0.000000f},
};
constexpr int coinMaxTicks=25;
constexpr float saveIn=0.150000f;
constexpr float saveOut=0.250000f;
constexpr float saveFade=0.300000f;
constexpr float saveFrom=-150.000000f;
constexpr float saveTo=-200.000000f;
constexpr float growthFade=0.200000f;
constexpr float growthOut=0.500000f;
constexpr float shear=0.150000f;
constexpr float turn=0.250000f;
constexpr float travel=0.250000f;
constexpr float focus=0.250000f;
constexpr float lift=30.000000f;
constexpr float leave=0.150000f;
constexpr float drop=250.000000f;
constexpr float enter=0.500000f;
constexpr float arrive=200.000000f;
constexpr float plateIn=0.200000f;
constexpr float plateOut=0.300000f;
constexpr float plateLift=25.000000f;
constexpr float turnEnter=0.100000f;
constexpr float turnLeave=0.200000f;
constexpr float turnX=100.000000f;
constexpr float turnOutX=125.000000f;
constexpr float turnFade=0.250000f;
constexpr float slotIn=0.100000f;
constexpr float slotY=50.000000f;
constexpr float digitDelay=0.100000f;
constexpr float digitFade=0.100000f;
constexpr float guideIn=0.150000f;
constexpr float guideOut=0.150000f;
constexpr float coinDelay=0.250000f;
constexpr float coinDuration=0.300000f;
constexpr float coinX=-250.000000f;
constexpr float coinFade=0.100000f;
constexpr float coinTick=0.020000f;
constexpr float coinAmountX=37.500000f;
constexpr float coinAmountY=-25.000000f;
constexpr float coinSize=27.000000f;
constexpr float coinW=228.000000f;
constexpr float coinH=53.750000f;
constexpr float coinOffset=15.000000f;
constexpr float coinRaise=0.250000f;
constexpr float coinHold=0.850000f;
constexpr float coinEnd=1.000000f;
constexpr float coinKick=-2.500000f;
constexpr float coinReturn=0.050000f;
constexpr float coinScale=1.200000f;
constexpr float coinSettle=0.150000f;
constexpr float cardFocus=0.250000f;
constexpr float cardLift=25.000000f;
constexpr float otherFade=0.150000f;
constexpr float errorDepth=5.000000f;
constexpr float errorPeak=0.050000f;
constexpr float errorDuration=0.150000f;
constexpr float frameScale=1.060000f;
constexpr float frameDuration=0.500000f;
struct Slide { float start,span,x,y; };
constexpr Slide left={0.200000f,0.250000f,-270.00f,-25.00f};
constexpr Slide right={0.200000f,0.350000f,330.00f,-25.00f};
constexpr Slide duel={0.200000f,0.350000f,400.00f,-50.00f};
}}
