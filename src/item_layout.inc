// Regenerate with tools/item_layout.py. Coordinates include both border rows.
#pragma once
namespace pg {namespace itemLayout {
struct Pose {float x,y,height,rotation;};
constexpr Pose palm[]={
 {504.950907f,291.243298f,354.943356f,0.78539816f}, // hand T_KEY_I_00_SilverKey
 {512.529430f,284.110570f,377.009106f,0.78539816f}, // hand T_KEY_I_01_GoldKey
};
constexpr Pose counter[]={
 {600.710996f,380.162925f,152.792571f,0.31415927f}, // counter T_KEY_I_00_SilverKey
 {435.215744f,375.171766f,162.291221f,0.31415927f}, // counter T_KEY_I_01_GoldKey
 {477.129079f,377.305886f,158.491761f,-0.31415927f}, // counter T_KEY_I_02_GoddessKey
};
constexpr float dropDistance=482.471115f;
constexpr float touchDown=0.250000f;
constexpr float intro=0.600000f;
constexpr float hold=1.000000f;
constexpr float after=0.500000f;
constexpr float between=0.500000f;
constexpr float sound=0.250000f;
constexpr float duck=1.120000f;
constexpr float dust=1.660000f;
constexpr float firstGreeting=0.200000f;
constexpr float firstDust=0.540000f;
constexpr float firstWait=0.500000f;
constexpr float firstLinger=1.000000f;
constexpr float firstW=977.600000f;
constexpr float firstTop=-37.050000f;
struct Display {float x,y,z,w,h,angle,pivotX;};
constexpr Display display[]={
 {-93.166770f,-128.591000f,151.492436f,9.355500f,26.601750f,0.31415927f,-96.683000f}, // SilverKey
 {-75.920327f,-155.000000f,166.768088f,13.182750f,28.255500f,0.31415927f,-80.023223f}, // GoldKey
 {94.548753f,-136.427097f,153.696256f,12.710250f,27.594000f,0.31415927f,91.483161f}, // GoddessKey
};
constexpr float barX=0.000000f;
constexpr float barY=0.000000f;
constexpr float barYaw=-89.999999f;
constexpr float bonusW=215.000000f;
constexpr float bonusH=17.000000f;
constexpr float bonusSize=13.333333f;
constexpr float messageW=960.000000f;
constexpr float messageH=121.500000f;
constexpr float messageY=272.250000f;
constexpr float messageSize=24.000000f;
constexpr float messageFade=0.250000f;
constexpr float messageSpan=2.250000f;
constexpr float messageDelay=1.000000f;
constexpr float fallWait=0.960000f;
constexpr float lastWait=4.750000f;
constexpr float overWait=3.350000f;
constexpr float overDustX=480.000000f;
constexpr float overDustY=453.458806f;
constexpr float fallDustX=260.636466f;
constexpr float fallDustY=450.232871f;
constexpr Pose popup[]={
 {450.301515f,201.433320f,211.125000f,0.78539816f}, // get T_KEY_I_00_SilverKey
 {454.809321f,197.190679f,224.250000f,0.78539816f}, // get T_KEY_I_01_GoldKey
 {452.953166f,199.046834f,219.000000f,0.78539816f}, // get T_KEY_I_02_GoddessKey
};
constexpr float confirmY=464.000000f;
constexpr float confirmW=190.000000f;
constexpr float confirmH=28.000000f;
constexpr float shade=0.500000f;
constexpr float top=307.000000f;
constexpr float width=492.500000f;
constexpr float height=117.000000f;
constexpr float ribbonW=285.000000f;
constexpr float ribbonH=19.000000f;
constexpr float lineW=453.000000f;
constexpr float lineH=2.000000f;
constexpr float heading=15.000000f;
constexpr float label=12.000000f;
constexpr float textWidth=405.000000f;
}}
