#pragma once
#include "PlayerText.h"
namespace lcd {
// The radio body is static. Only three short Wi-Fi arcs change at 4 fps.
inline void netRadio(Canvas c,unsigned ms){
  int phase=(ms/250)%4;
  if(phase>=2)c.icon(11,13,"000011111110000/001111111111100/011100000001110/110000000000011");
  if(phase>=1)c.icon(13,17,"00011111000/01111111110/11000000011");
  c.icon(15,20,"0011100/0110110/1000001");
  c.box(18,23,2,2);
  for(int i=0;i<9;i++)c.box(2+i,16+i,2,2);
  c.box(1,26,30,16);c.box(2,25,28,18);c.box(3,27,26,14,false);
  c.box(4,43,4,1);c.box(24,43,4,1);
  for(int i=0;i<5;i++)c.box(5,29+2*i,11,1);
  c.box(18,29,9,2);c.box(23,28,1,4);
  c.icon(20,33,"01110/11011/10001/11011/01110");
}
inline char* channelNumber(char* p,unsigned n){
  if(n>999)n=999;
  if(n>=100)*p++='0'+n/100;
  if(n>=10)*p++='0'+n/10%10;
  *p++='0'+n%10;return p;
}
inline void wifiPlayer(Canvas c,const State& s){
  bool live=s.online && s.playing && !s.paused;
  unsigned tick=live?s.ms:0;
  netRadio(c,tick);
  playerLine(c,s.name,14,s.ms,true);
  if(live && *s.title){
    playerLine(c,s.title,28,s.ms);
    if(*s.artist)playerLine(c,s.artist,37,s.ms);
  }else if(!live)playerLine(c,!s.online?"NO WI-FI":s.paused?"PAUSED":"BUFFERING",28,s.ms);
  c.box(0,47,128,1);
  if(s.preset && s.channelCount){
    char label[16]="CHANNEL ";
    char* p=channelNumber(label+8,s.preset);*p++='/';
    *channelNumber(p,s.channelCount)=0;
    c.text(label,1,53);
  }else c.text("CUSTOM STREAM",1,53);
  if(live && tick%1000<500){c.box(95,54,3,5);c.box(94,55,5,3);}
  c.right(!s.online?"OFF":s.paused?"PAUSE":live?"LIVE":"WAIT",53);
}
}
