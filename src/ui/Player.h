#pragma once
#include "Header.h"
#include "FMPlayer.h"
#include "WiFiPlayer.h"
#include "BluetoothPlayer.h"
namespace lcd {
inline void player(Canvas c,const State& s){
  header(c,s);
  switch(s.mode){
    case FM: fmPlayer(c,s);break;
    case NET: wifiPlayer(c,s);break;
    case BT: bluetoothPlayer(c,s);break;
  }
}
inline void list(Canvas c,const State& s,const char* const* names,int count,int selected){
  header(c,s,bar::Menu);
  int first=selected>3?selected-3:0;
  for(int i=first;i<count && i<first+4;i++){
    int y=14+(i-first)*12;
    if(i==selected)c.box(0,y,128,11);
    c.text(names[i],2,y+9,font::menu,0,125,i!=selected);
  }
}
}
