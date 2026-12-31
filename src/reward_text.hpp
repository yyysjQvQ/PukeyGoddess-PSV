#pragma once
#include "render.hpp"
namespace pg {
// Only exploration reward panels use these metrics. Battle labels,
// subtitles and the text on the original key popups have their own bounds.
struct RewardBody {
 enum Panel { Card, Soul, Owned };
 static constexpr float wide=620.f,narrow=452.f;
 const string& text;
 const float width;
 const Font::Block lines;
 const float step;
 RewardBody(const Font& f,const string& s,Panel panel):
  text(s),width(panel==Soul?narrow:wide),
  lines(f.layout(s,19.f,width,panel==Card?3:panel==Soul?5:4)),
  step(lines.size*(lines.count>2?1.16f:1.24f)){}
 float height()const{return lines.size+max(0,lines.count-1)*step;}
 void draw(Font& f,float top,float bottom,u32 ink)const{
  f.drawBlock(text,lines,480-width*.5f,(top+bottom-height())*.5f,
              width,ink,0,step,0,text.size());
 }
};
}
