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
inline void trackTime(char* out,unsigned seconds){
  if(seconds>=3600){
    unsigned h=seconds/3600;
    if(h>=1000){*out++='0'+h/1000;*out++='0'+h/100%10;pairDigits(out,h%100);out+=2;}
    else out=channelNumber(out,h);
    *out++=':';
  }
  pairDigits(out,seconds/60%60);out[2]=':';pairDigits(out+3,seconds%60);out[5]=0;
}
inline void bluetoothPlayer(Canvas c,const State& s){
  if(!s.online){
    // The handset stays inside columns 0..30, including its three signal arcs.
    int phase=(s.ms/220)%6;
    int x=2+(phase==1?1:phase==2?-1:0);
    c.box(x+2,15,13,29); c.box(x,17,17,25);
    c.box(x+1,16,15,27,false);
    c.box(x+1,16,1,1); c.box(x+15,16,1,1);
    c.box(x+1,42,1,1); c.box(x+15,42,1,1);
    c.box(x+6,17,5,1); c.box(x+7,40,3,2);
    c.icon(x+4,22,"000010000/000011000/000010100/100010010/010010100/001011000/000110000/001011000/010010100/100010010/000010100/000011000/000010000");
    int waves=phase<3?phase+1:5-phase;
    if(waves>=1)c.icon(21,26,"10/01/01/01/10");
    if(waves>=2)c.icon(23,24,"100/010/001/001/001/001/001/010/100");
    if(waves>=3)c.icon(25,22,"10000/01000/00100/00010/00001/00001/00001/00001/00001/00010/00100/01000/10000");
    playerLine(c,"BLUETOOTH",24,0,font::title);
    playerLine(c,s.name,34,s.nameMs,font::metadata,scroll::StationMsPerPixel);
    playerLine(c,"NOT CONNECTED",44,0);
    c.box(0,47,128,1);
    c.text("CONNECT FROM PHONE",19,59);
    return;
  }
  btVinyl(c,s);
  bool idle=!*s.title && !*s.artist && !s.playing && !s.seconds && !s.duration;
  playerLine(c,*s.title?s.title:"BLUETOOTH",24,s.titleMs,font::title);
  playerLine(c,*s.artist?s.artist:idle && *s.name?s.name:"BLUETOOTH AUDIO",
             34,idle?s.nameMs:s.artistMs,font::metadata,scroll::ArtistMsPerPixel);
  if(idle){c.text("CONNECTED",33,43);return;}
  if(!s.playing || s.paused)c.text("PAUSED",33,43);
  if(s.estimated)c.right("EST",43);
  char elapsed[12],total[12];
  unsigned sec=s.duration && s.seconds>s.duration?s.duration:s.seconds;
  trackTime(elapsed,sec);
  if(!s.duration){
    c.text(elapsed,0,52,font::timer);
    c.spectrum(s,11);
    return;
  }
  trackTime(total,s.duration);
  c.text(elapsed,0,52,font::timer);c.right(total,52,font::timer);
  int left=font::width(font::timer,elapsed)+2,right=125-font::width(font::timer,total);
  int pos=left+sec*(right-left)/s.duration;
  c.box(left,48,right-left+1,2);
  c.box(pos-1,47,3,3);
  c.spectrum(s,11);
}
}
