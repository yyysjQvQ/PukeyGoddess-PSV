// Exact clamped windows verified by tools/drink_roi.py.
struct EdgeCell {u32 id;u16 x,y,w,h;};
static constexpr EdgeCell drinkCells[]={
 {0xf7f57a2bu,288,318,344,132}, // Player_Drink0
 {0xf6f57898u,280,316,344,134}, // Player_Drink1
 {0xf9f57d51u,272,324,352,126}, // Player_Drink2
 {0xf8f57bbeu,264,342,344,108}, // Player_Drink3
 {0xfbf58077u,264,346,344,104}, // Player_Drink4
 {0xfaf57ee4u,272,312,360,138}, // Player_Drink5
 {0xfdf5839du,280,296,352,154}, // Player_Drink6
 {0xfcf5820au,288,298,344,152}, // Player_Drink7
 {0xeff56d93u,288,330,328,120}, // Player_Drink8
 {0xeef56c00u,288,376,248,74}, // Player_Drink9
 {0x6c6cf078u,296,424,192,26}, // Player_Drink10
 {0x6d6cf20bu,0,0,8,8}, // Player_Drink11
};
