#pragma once
#include "Canvas.h"
namespace lcd {
constexpr int PlayerLeft=33,PlayerWidth=128-PlayerLeft;
inline void playerLine(Canvas c,const char* text,int baseline,unsigned ms,
                       font::Face face=font::metadata,unsigned speed=scroll::TitleMsPerPixel){
  c.marquee(text,PlayerLeft,baseline,128,face,ms,speed);
}
}
