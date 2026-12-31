#pragma once
#include "Canvas.h"
#include "CustomGif.h"
namespace lcd {
inline void disc(Canvas c,unsigned ms){
  // A vinyl record with concentric grooves and two rotating wedge reflections.
  static const int dx[]={32,30,23,12,0,-12,-23,-30,-32,-30,-23,-12,0,12,23,30};
  int phase=(ms/250)%16, u=dx[phase],v=dx[(phase+12)%16];
  for(int y=-14;y<=14;y++)for(int x=-14;x<=14;x++){
    int r=x*x+y*y, along=x*u+y*v, across=x*v-y*u;
    if(r>203)continue;
    bool glint=(across<0?-across:across)*3<(along<0?-along:along);
    bool groove=(r>=142&&r<155)||(r>=77&&r<89)||(r>=40&&r<49);
    bool on=r>=172 || (r<=25 && r>2) || (r>=37 && (groove!=glint));
    if(r>=120 && r<165 && along>310 && across>95 && across<175) on=true;
    if(on)c.box(16+x,28+y,1,1);
  }
}
inline void speaker(Canvas c,unsigned ms){
  int phase=(ms/250)%6;
  c.box(1,23,6,11);
  for(int i=0;i<9;i++)c.box(6+i,23-i,1,11+2*i);
  c.box(16,16,1,25);
  for(int k=0;k<3;k++){
    if(k>= (phase<3?phase+1:6-phase))continue;
    int r=5+4*k;
    for(int y=-r+1;y<r;y++)
      for(int x=1;x<=r+1;x++){
        int d=x*x+y*y;
        if(d>=r*r && d<(r+2)*(r+2) && x*2>r)c.box(17+x,28+y,1,1);
      }
  }
}
inline void bitmap(Canvas c,const unsigned char* data){
  for(int i=0;i<1024;i++)if(data[i/8]&(128>>(i%8)))c.box(1+i%32,12+i/32,1,1);
}
inline void custom(Canvas c,unsigned ms){
  if(gifCount)bitmap(c,gifFrames[(ms/250)%(gifCount?gifCount:1)]);
  else disc(c,ms);
}
}
