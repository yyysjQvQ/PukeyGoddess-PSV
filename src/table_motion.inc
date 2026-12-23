// Original UMG timing. Regenerate with tools/table_motion.py.
#pragma once
namespace pg {namespace tableMotion {
constexpr float openDuration=0.250f;
constexpr float closeDuration=0.300f;
constexpr float fallDuration=0.300f;
constexpr float liftDuration=0.250f;
constexpr float enterDuration=0.200f;
constexpr float edgeDuration=0.500f;
constexpr float softFocus[]={0.1500000f,0.8333333f,2.1500000f,3.0000000f};
constexpr float lensCurve[]={0.3000000f,1.0000000f,2.0000000f,3.0000000f};
constexpr float liftY=100.f,fallY=225.f,enterY=150.f;
constexpr float cardScale[][2]={
 {1.39f,0.40f},
 {1.39f,0.40f},
 {0.91f,1.18f},
 {1.02f,0.98f},
 {1.13f,0.79f},
 {1.13f,0.79f},
 {1.09f,0.87f},
 {1.05f,0.94f},
 {1.00f,1.02f},
 {1.00f,1.00f},
};
}}
