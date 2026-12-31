#pragma once
#include "Canvas.h"
#include "SetupCode.h"
namespace lcd {
inline void setupScreen(Canvas c,bool big){
  // Dark modules on a light background. Standard size preserves the quiet zone.
  c.box(0,0,128,64,false);
  int k=big?2:1, start=big?3:9;
  c.box(0,0,big?64:47,big?64:47);
  for(int y=0;y<29;y++) for(int x=0;x<29;x++)
    if(qrRows[y]&(1u<<(28-x)))c.box(start+x*k,start+y*k,k,k,false);
  if(big){
    c.text("SCAN QR",75,14);c.text("WI-FI",81,26);
    c.text("TURN:SIZE",68,46);c.text("OK:EXIT",74,59);
  }else{
    c.text("WI-FI SETUP",54,9);
    c.box(51,12,76,1);
    c.text(RADIO_AP_NAME,54,24);
    c.text("KEY",54,35);c.text(RADIO_AP_KEY,54,45);
    c.text("192.168.4.1",54,62);
    c.text("TURN TO",2,54);c.text("ZOOM",2,63);
  }
}
}
