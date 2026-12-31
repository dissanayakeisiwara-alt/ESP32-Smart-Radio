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
inline void wifiPlayer(Canvas c,const State& s){
  bool live=s.online && s.playing && !s.paused;
  unsigned tick=live?s.ms:0;
  netRadio(c,tick);
  playerLine(c,s.name,24,s.nameMs,font::station,scroll::StationMsPerPixel);
  if(live && *s.title){
    playerLine(c,s.title,34,s.titleMs);
    if(*s.artist)playerLine(c,s.artist,44,s.artistMs,font::metadata,scroll::ArtistMsPerPixel);
  }else if(!live)playerLine(c,s.starting?"CONNECTING":!s.online?"NO WI-FI":s.paused?"PAUSED":"BUFFERING",34,s.ms);
  c.box(0,47,128,1);
  if(s.preset && s.channelCount){
    char label[16]="CHANNEL ";
    char* p=channelNumber(label+8,s.preset);*p++='/';
    *channelNumber(p,s.channelCount)=0;
    c.text(label,1,59,font::channel);
  }else c.text("CUSTOM STREAM",1,59,font::channel);
  if(live && tick%1000<500){c.box(95,54,3,5);c.box(94,55,5,3);}
  c.right(s.starting?"WI-FI":!s.online?"OFF":s.paused?"PAUSE":live?"LIVE":"WAIT",59,font::channel);
}
}
