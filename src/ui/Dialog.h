#pragma once
#include "Canvas.h"

namespace lcd {
enum class DialogType { Closed, Confirm, Success, Info, Error, Progress, Choice, Slider };
struct Dialog {
  DialogType type=DialogType::Closed;
  char title[22]={}, message[22]={}, detail[22]={};
  bool yes=false;
  unsigned percent=0;
  unsigned opened=0;

  static void copy(char (&dst)[22],const char* text){
    int n=0;
    while(n<21 && text[n]){dst[n]=text[n];++n;}
    dst[n]=0;
    if(text[n])dst[18]=dst[19]=dst[20]='.';
  }
  void open(DialogType kind,unsigned now,const char* heading,const char* line="",const char* extra=""){
    type=kind;opened=now;yes=false;percent=0;
    copy(title,heading);copy(message,line);copy(detail,extra);
  }
  bool active()const{return type!=DialogType::Closed;}
  bool expired(unsigned now)const{
    return (type==DialogType::Success || type==DialogType::Info) && now-opened>=1200;
  }
  void rotate(int d){if(type==DialogType::Confirm && d)yes=d>0;}
};

// Both adapters draw ProFont 10 with 5px advances and a baseline 8px down.
// Coordinates are shared; only glyph decoding differs between ESP32 and WASM.
using DialogText=void (*)(Canvas,const char*,int,int,bool);
inline void drawDialog(Canvas c,const Dialog& d,DialogText text){
  if(!d.active())return;
  const bool confirm=d.type==DialogType::Confirm,progress=d.type==DialogType::Progress;
  const bool slider=d.type==DialogType::Slider,edit=slider || d.type==DialogType::Choice;
  const int h=edit?48:confirm?48:progress?44:*d.message?30:24, y=(64-h)/2;
  c.box(7,y-1,114,h+2,false); // 1px clearance
  c.box(8,y,112,h);
  c.box(9,y+1,110,h-2,false);
  auto center=[&](const char* s,int baseline){
    text(c,s,(128-font::width(font::dialog,s))/2,y+baseline,true);
  };
  if(edit){
    center(d.title,10);
    int w=font::width(font::dialog,d.message);
    c.box(62-w/2,y+13,w+4,12);
    text(c,d.message,64-w/2,y+22,false);
    if(slider){
      c.box(13,y+27,102,5);c.box(14,y+28,100,3,false);
      if(d.percent)c.box(14,y+28,d.percent,3);
    }
    center(d.detail,42);
  }else if(confirm){
    center(d.title,10);
    center(d.message,*d.detail?20:25);
    if(*d.detail)center(d.detail,30);
    c.box(d.yes?68:22,y+32,38,13);
    text(c,"No",36,y+42,d.yes);
    text(c,"Yes",80,y+42,!d.yes);
  }else if(progress){
    center(d.title,10);center(d.message,20);
    c.box(13,y+23,102,6);c.box(14,y+24,100,4,false);
    if(d.percent)c.box(14,y+24,d.percent>100?100:d.percent,4);
    center(d.detail,39);
  }else{
    center(d.title,*d.message?12:15);
    if(*d.message)center(d.message,24);
  }
}
}
