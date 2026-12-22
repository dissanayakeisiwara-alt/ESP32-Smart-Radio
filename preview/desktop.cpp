// Desktop-only sample inputs. No Wi-Fi, radio or Bluetooth hardware needed.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <U8g2lib.h>
using std::max;
using std::min;
#define PROGMEM
#define BANDS 16
U8G2 u8g2;
struct MarqueeSlot { char lastText[96]; uint32_t cycleStart; };
struct Sink { bool is_connected(){return true;} } a2dp_sink;
bool fmMode=false,btMode=false,fmReady=true,fmStereo=true,wifiOk=true,muted=false;
bool audioActive=true,radioPaused=false,customActive=false;
int fmRSSI=30,fmFreq=1000,wifiBars=4,uiVol=9,stationIdx=0,NUM_STATIONS=28;
uint32_t elapsedMs=102000;
const char *ps="SRI FM", *rt="EVENING REQUESTS", *rtB="", *btTitle="YELLOW", *btArtist="COLDPLAY", *streamTitle="";
uint8_t historyRSSI[11]={2,4,3,5,7,6,8,7,5,6,4};
float vizBars[16]={.4,.7,.8,.5,.35,.2,.45,.72,.38,.55,.6,.39,.3,.5,.25,.1},vizPeaks[16];
const char* curStationName(){return "Hiru FM";}
uint32_t millis(){return 0;}
bool getNow(tm&){return true;}
void fmtClock(char*b,size_t n,const tm&){snprintf(b,n,"10:28 PM");}
void copySample(char*d,const char*s,size_t n){snprintf(d,n,"%s",s);}
#define strlcpy copySample
void sanitizeAscii(char*d,size_t n,const char*s){copySample(d,s,n);}
#include "../src/PlayerUI.h"
int main(){
 u8g2_Setup_st7920_128x64_f(u8g2.getU8g2(),U8G2_R0,nullptr,nullptr);
 for(int i=0;i<16;i++) vizPeaks[i]=vizBars[i]+0.1f;
 for(int mode=0;mode<3;++mode){
  fmMode=mode==0; btMode=mode==2;
  for(uiVol=0;uiVol<=15;++uiVol){
   u8g2.clearBuffer();drawPlayer();
   for(int i=0;i<1024;++i)printf("%02x",u8g2.getBufferPtr()[i]);
   puts("");
  }
 }
}
