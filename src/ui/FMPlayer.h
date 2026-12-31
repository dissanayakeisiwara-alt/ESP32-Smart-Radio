#pragma once
#include "Canvas.h"
#include "Presets.h"
namespace lcd {
inline void fmPlayer(Canvas c,const State& s){
  if(!s.ready){c.text("CHECK FM WIRING",4,26);return;}
  int x=0;
  for(int div=1000;div;div/=10){
    if(div==1000 && s.frequency<1000)continue;
    if(div==1){c.box(x,27,3,3);x+=5;}
    auto rows=digits[s.frequency/div%10];
    for(int j=0;j<7;++j)for(int i=0;i<6;++i)
      if(rows[j]&(32>>i))c.box(x+i*2,16+j*2,2,2);
    x+=14;
  }
  if(s.stereo)c.text("ST",x+3,14);
  if(s.channelCount){
    char label[8];
    char* p=label;
    if(s.preset)p=channelNumber(p,s.preset);
    else {*p++='-';*p++='-';}
    *p++='/';
    *channelNumber(p,s.channelCount)=0;
    c.right(label,14);
  }
  c.text("MH~",x,23); // ~ selects the small z glyph
  c.right(*s.name?s.name:(s.stereo?"STEREO":"MONO"),23);
  const char* info=*s.radioText?s.radioText:(*s.name?"FM RADIO":fmLabel(s.frequency));
  c.marquee(s.muted?"MUTED":info,1,35,128,1,s.nameMs);
  c.spectrum(s); // Signal history, not a measurement of audio frequencies.
}
}
