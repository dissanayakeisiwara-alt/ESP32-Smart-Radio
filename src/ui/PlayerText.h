#pragma once
#include "Canvas.h"
namespace lcd {
// Shared 95px text area next to the record or Wi-Fi radio.
// Keep the 5x7 font for all other screens. Bold 6x10 and compact 5x6
// share its glyphs so neither requires another font table.
inline void playerLine(Canvas c,const char* text,int y,unsigned ms,bool bold=false,
                       unsigned msPerPixel=scroll::TitleMsPerPixel){
  const int left=33, advance=bold?7:6;
  int width=length(text)*advance;
  bool moving=width-1>128-left;
  int period=width-1+scroll::GapPixels;
  int start=left-(moving?scroll::offset(ms,period,msPerPixel):0);
  static const unsigned char tall[]={0,0,1,2,3,3,4,5,6,6};
  static const unsigned char small[]={0,1,3,4,5,6};
  for(int pass=0;pass<=(moving?1:0);pass++){
    int x=start+pass*period;
    for(const char* p=text;*p && x<128;p++,x+=advance){
      if(x+advance<=left)continue;
      unsigned char ch=*p;
      if(ch>='a' && ch<='z')ch-=32;
      const auto g=glyphs[(ch>=32 && ch<=95?ch:'?')-32];
      for(int i=0;i<5;i++){
        int px=x+i;
        if(px+(bold?1:0)<left || px>=128)continue;
        for(int j=0;j<(bold?10:6);j++){
          if(!(g[i]&(1<<(bold?tall[j]:small[j]))))continue;
          if(px>=left)c.box(px,y+j,bold?2:1,1);
          else c.box(left,y+j,1,1);
        }
      }
    }
  }
}
}
