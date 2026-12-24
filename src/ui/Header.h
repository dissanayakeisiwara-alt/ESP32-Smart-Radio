#pragma once
#include "Canvas.h"
namespace lcd {
inline void header(Canvas c,const State& s){
  if(s.mode==FM){
    c.icon(1,1,"0000001100/0000110000/0011000000/1111111111/1000000001/1011101101/1011100001/1000001101/1111111111");
    for(int i=0;i<4;i++){
      int h=i<s.signal?2+i*2:1;
      c.box(14+i*3,10-h,2,h);
    }
  }else{
    if(s.mode==BT)c.icon(2,1,"0001000/0001100/1001010/0101100/0011000/0101100/1001010/0001100/0001000");
    else c.icon(1,1,"00011111000/01100000110/10001110001/00110001100/01000000010/00001110000/00010001000/00000000000/00000100000");
    if(!s.online)c.text("X",16,2);
    else if(s.playing)c.icon(16,2,"1000/1100/1110/1111/1110/1100/1000");
    else {c.box(15,2,2,7);c.box(19,2,2,7);}
  }
  char clock[]="00:00",vol[]="00";
  pairDigits(clock,s.use24?s.hour:((s.hour+11)%12+1));
  pairDigits(clock+3,s.minute);
  c.text(clock,29,2);
  if(!s.use24)c.icon(60,3,s.hour>=12?"110010001/101011011/110010101/100010001/100010001":"010010001/101011011/111010101/101010001/101010001");
  // Outline only. No voltage sensor is connected.
  c.box(73,2,13,7); c.box(74,3,11,5,false); c.box(86,4,1,3);
  c.text("VOL:",91,2);
  pairDigits(vol,s.muted?0:s.volume);
  if(vol[0]=='0')vol[0]=' ';
  c.text(vol,116,2);c.box(0,11,128,1);
}
}
