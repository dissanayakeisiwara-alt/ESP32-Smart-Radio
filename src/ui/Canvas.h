#pragma once
#include "Font.h"
#include "UiConfig.h"

namespace lcd {
enum Mode { FM, NET, BT };
struct State {
  Mode mode = FM;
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

inline int length(const char* s){ int n=0; while(s[n]) ++n; return n; }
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
  void text(const char* s,int x,int y,int scale=1,int left=0,int right=128,bool on=true){
    static const unsigned char smallZ[5]={0x44,0x64,0x54,0x4c,0x44};
    while(*s && x<right){
      unsigned char ch=*s++;
      if(ch>='a' && ch<='z')ch-=32;
      auto g=ch=='~'?smallZ:glyphs[(ch>=32 && ch<=95?ch:'?')-32];
      if(x+5*scale>left)
        for(int i=0;i<5;i++) for(int j=0;j<7;j++){
          int px=x+i*scale;
          if((g[i]&(1<<j)) && px>=left && px+scale<=right)
            box(px,y+j*scale,scale,scale,on);
        }
      x+=6*scale;
    }
  }
  void right(const char* s,int y){text(s,129-6*length(s),y);}
  void marquee(const char* s,int x,int y,int end,int scale,unsigned ms){
    int width=length(s)*6*scale;
    if(width-scale<=end-x){text(s,x,y,scale,x,end);return;}
    int period=width-scale+scroll::GapPixels;
    int offset=scroll::offset(ms,period,scroll::RdsMsPerPixel);
    text(s,x-offset,y,scale,x,end);
    text(s,x-offset+period,y,scale,x,end);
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
