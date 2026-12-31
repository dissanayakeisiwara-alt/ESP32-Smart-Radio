#pragma once
#include "Font.h"
#include "UiConfig.h"

namespace lcd {
enum Mode { FM, NET, BT };
struct State {
  Mode mode = FM;
#ifndef ARDUINO
  int batteryPercent=0;
#endif
  int channelCount=0;
  unsigned nameMs=0, titleMs=0, artistMs=0;
  unsigned ms = 0, seconds = 0, duration = 0;
  bool estimated=false;
  int hour = 22, minute = 28, volume = 9, signal = 4, frequency = 1000, preset = 1;
  bool starting = false, use24 = false, stereo = true, online = true, playing = true;
  bool paused = false, muted = false, ready = true;
  const char *name = "", *title = "", *artist = "", *radioText = "";
  unsigned char bars[16] = {}; // heights in pixels, 0..18
};

inline char* channelNumber(char* p,unsigned n){
  if(n>999)n=999;
  if(n>=100)*p++='0'+n/100;
  if(n>=10)*p++='0'+n/10%10;
  *p++='0'+n%10;return p;
}
inline void pairDigits(char *out,int v){
  out[0]='0'+(v/10)%10; out[1]='0'+v%10;
}

// ST7920 in U8g2 full-buffer R0 mode has 16 horizontal bytes per row.
struct Canvas {
  unsigned char* data;
  void box(int x,int y,int w,int h,bool on=true){
    for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++){
      if((unsigned)i>=128 || (unsigned)j>=64) continue;
      auto &b=data[j*16+(i>>3)];
      unsigned mask=128u>>(i&7);
      if(on) b|=mask; else b&=~mask;
    }
  }
  void icon(int x,int y,const char* rows){
    int i=0;
    while(*rows){
      char v=*rows++;
      if(v=='/'){y++;i=0;continue;}
      if(v=='1') box(x+i,y,1,1);
      ++i;
    }
  }
  void text(const char* s,int x,int baseline,font::Face face=font::menu,
            int left=0,int right=128,bool on=true){
    const int step=face.advance();
#ifdef ARDUINO
    u8g2.setFont(face.data);
    u8g2.setFontMode(1);
    u8g2.setDrawColor(on?1:0);
    u8g2.setClipWindow(left,0,right,64);
#endif
    for(;*s && x<right;x+=step,++s){
      if(x+step<=left)continue;
      unsigned char ch=*s;
      if(ch<32 || ch>126)ch='?';
#ifdef ARDUINO
      u8g2.drawGlyph(x,baseline,ch);
#else
      for(int j=0;j<face.height;j++){
        unsigned bits=face.row(ch,j);
        for(int i=0;i<step;i++)if((bits&(1u<<i)) && x+i>=left && x+i<right)
          box(x+i,baseline-face.ascent+j,1,1,on);
      }
#endif
    }
#ifdef ARDUINO
    u8g2.setMaxClipWindow();
    u8g2.setDrawColor(1);
    u8g2.setFontMode(0);
#endif
  }
  void right(const char* s,int baseline,font::Face face=font::menu){
    text(s,128-font::width(face,s),baseline,face);
  }
  void marquee(const char* s,int x,int baseline,int end,font::Face face,
               unsigned ms,unsigned speed){
    int width=font::width(face,s);
    if(width<=end-x){text(s,x,baseline,face,x,end);return;}
    int period=width+scroll::GapPixels;
    int offset=scroll::offset(ms,period,speed);
    text(s,x-offset,baseline,face,x,end);
    text(s,x-offset+period,baseline,face,x,end);
  }
  void spectrum(const State& s,int height=18){
    // 1px margin + 16 solid 6px bars + 15 gaps of 2px + 1px margin.
    for(int i=0;i<16;i++){
      int h=s.bars[i]>18?18:s.bars[i];
      h=(h*height+9)/18;
      if(h)box(1+8*i,64-h,6,h);
    }
  }
};
}
