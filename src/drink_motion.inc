// Generated from BP_Drink by tools/drink_motion.py.
#pragma once
namespace pg {namespace drinkMotion {
struct Key { float time,value,slope; };
constexpr Key popup[]={
 {0.00000000f,0.00000000f,0.00000000f},
 {0.10000000f,5.00000000f,0.00000000f},
 {0.20000000f,0.00000000f,0.00000000f},
 {0.30000001f,5.00000000f,0.00000000f},
 {0.40000001f,0.00000000f,0.00000000f},
};
constexpr Key location[]={
 {0.00000000f,0.00081420f,0.00000000f},
 {0.46010399f,1.22573543f,0.07438785f},
 {1.01615620f,0.07372618f,-1.85671985f},
 {1.54393530f,-0.78663564f,-0.08595899f},
 {2.00000000f,0.00000000f,0.00000000f},
};
constexpr Key pitch[]={
 {0.00000000f,0.00000000f,0.00000000f},
 {0.50000000f,1.00000000f,0.00000000f},
 {1.00000000f,0.00000000f,-2.00000000f},
 {1.50000000f,-1.00000000f,0.00000000f},
 {2.00000000f,0.00000000f,0.00000000f},
};
constexpr float movement=0.50000000f;
constexpr float angle=8.00000000f;
constexpr float focus=1.30000000f;
constexpr float start=2.00000000f;
constexpr float slow=0.30000000f;
constexpr float fast=0.80000000f;
constexpr float period=1.95000005f;
constexpr float refractory=0.50000000f;
}}
