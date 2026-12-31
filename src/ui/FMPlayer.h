#pragma once
#include "Canvas.h"
namespace lcd {
inline void fmPlayer(Canvas c,const State& s){
  if(!s.ready){c.text("CHECK FM WIRING",4,34);return;}
  char frequency[6];
  char* p=channelNumber(frequency,s.frequency/10);
  *p++='.';*p++='0'+s.frequency%10;*p=0;
  c.text(frequency,0,30,font::frequency);
  int unitX=font::width(font::frequency,frequency)+2;
  if(s.stereo)c.text("ST",unitX,20,font::unit);
  c.text("MHz",unitX,31,font::unit);
  if(s.channelCount){
    char label[8];p=label;
    if(s.preset)p=channelNumber(p,s.preset);
    else {*p++='-';*p++='-';}
    *p++='/';*channelNumber(p,s.channelCount)=0;
    c.right(label,20,font::channel);
  }
  if(*s.name)c.right(s.name,31,font::rds);
  const char* info=s.muted?"MUTED":*s.radioText?s.radioText:"FM RADIO";
  c.marquee(info,1,43,128,font::radioText,s.nameMs,scroll::RdsMsPerPixel);
  c.spectrum(s);
}
}
