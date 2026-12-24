#pragma once
#include "PlayerText.h"
namespace lcd {
// 29px record. Hold the last angle on pause. Independent of Wi-Fi artwork.
inline void btVinyl(Canvas c,const State& s){
  static const int axis[]={32,30,23,12,0,-12,-23,-30,-32,-30,-23,-12,0,12,23,30};
  static unsigned phase=0;
  if(s.playing && !s.paused)phase=(s.ms/125)%16;
  int u=axis[phase],v=axis[(phase+12)%16];
  for(int y=-14;y<=14;y++)for(int x=-14;x<=14;x++){
    int r=x*x+y*y;
    if(r>203)continue;
    int a=x*u+y*v,b=x*v-y*u;
    bool shine=(b<0?-b:b)*3<(a<0?-a:a);
    bool groove=(r>=142&&r<155)||(r>=77&&r<89)||(r>=40&&r<49);
    if(r>=172 || (r<=25 && r>2) || (r>=37 && (groove!=shine)) ||
       (r>=120 && r<165 && a>310 && b>95 && b<175))
      c.box(15+x,28+y,1,1);
  }
}
inline void bluetoothPlayer(Canvas c,const State& s){
  if(!s.online){c.text("BLUETOOTH",0,16,2);c.text("WAITING FOR PHONE",1,35);return;}
  char timer[]="00:00";
  pairDigits(timer,(s.seconds/60)%100);pairDigits(timer+3,s.seconds%60);
  btVinyl(c,s);
  playerLine(c,*s.title?s.title:"BLUETOOTH",14,s.ms,true);
  playerLine(c,*s.artist?s.artist:"BLUETOOTH AUDIO",27,s.ms);
  c.icon(33,36,"0111110/1001001/1001001/1001111/1000001/1000001/0111110");
  c.text(timer+(timer[0]=='0'),44,36);
  if(!s.playing || s.paused)c.right("PAUSED",36);
  else c.spectrum(s);
}
}
