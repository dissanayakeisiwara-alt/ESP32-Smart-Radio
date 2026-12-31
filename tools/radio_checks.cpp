// Host-only mocks. No Bluetooth, NVS or system clock operations.
#include <stdio.h>
#include <time.h>
#include <assert.h>
#include "../src/apps/BtSession.h"
#include "../src/core/AudioLevels.h"
#include "../src/apps/BtCuePlayer.h"
#include "../src/ui/BluetoothPlayer.h"
#define RTC_DATA_ATTR
#define IRAM_ATTR
#define DRAM_ATTR
#define constrain(x,a,b) ((x)<(a)?(a):(x)>(b)?(b):(x))
enum {U8G2_R0,LCD_CS,LCD_RST,u8g2_font_profont10_mf,ENC_CLK,ENC_DT,ENC_SW,
      BTN_MENU,BTN_NEXT,BTN_PREV,INPUT,INPUT_PULLUP,LOW,WIFI_STA,
      STEPS_PER_DETENT=4,LONG_PRESS_MS=700,TZ_OFFSET_SEC=19800};
struct U8G2_ST7920_128X64_F_HW_SPI {
  U8G2_ST7920_128X64_F_HW_SPI(int,int,int){}
  void setFont(int){}
  unsigned char* getBufferPtr(){return nullptr;}
  void setDrawColor(int){}
  void drawStr(int,int,const char*){}
};
struct Preferences {
  int writes=0;
  bool fail=false;
  bool putChar(const char*,int){writes++;return !fail;}
  bool putBool(const char*,bool){writes++;return !fail;}
  bool putUChar(const char*,int){writes++;return !fail;}
  bool getBool(const char*,bool b){return b;}
  int getChar(const char*,int b){return b;}
  bool isKey(const char*){return false;}
  bool remove(const char*){return true;}
};
struct {const char* name;} stations[]={{"Test"}};
struct {void mode(int){} void disconnect(bool,bool){}} WiFi;
struct {void println(const char*){}} Serial;
void rebootSpecial(bool,bool){}
bool fmMode=false,pressed=false;
unsigned now=100;
unsigned millis(){return now;}
void pinMode(int,int){}
int digitalRead(int){return pressed?LOW:1;}
void ledcWrite(int,int){}
#include "../src/core/State.h"
#include "../src/core/Dialogs.h"
#include "../src/core/Controls.h"
int clockWrites=0;
struct MockTime {time_t seconds;int micros;};
#define timeval MockTime
#define settimeofday(a,b) (++clockWrites,0)
#define localtime_r(a,b) (*(b)=*localtime(a))
#define setenv(...)
#define tzset(...)
#define configTzTime(...)
#define sntp_set_time_sync_notification_cb(...)
#include "../src/core/Clock.h"
#include "../src/core/Settings.h"

void checkSettings(){
  using namespace settings;
  screen=SCR_SETTINGS;
  setBacklight(7);
  begin(Dim);dialogs::turn(-20);assert(!actualLight && setDim==1);
  dialogs::turn(30);assert(actualLight==10);
  dialogs::handle(EV_MENU);assert(actualLight==7 && !prefs.writes && screen==SCR_SETTINGS);
  begin(Bright);dialogs::turn(-20);assert(actualLight==1);dialogs::turn(20);
  Btn b={};initBtn(b,ENC_SW,EV_ENC_SHORT,EV_ENC_LONG);
  pressed=true;pollBtn(b);now+=800;pollBtn(b);dialogs::handle(popEv());
  pressed=false;pollBtn(b);assert(popEv()==EV_NONE && screen==SCR_PLAYER && actualLight==7);
  begin(Bright);dialogs::turn(1);pushEv(EV_ENC_SHORT);pushEv(EV_ENC_SHORT);
  dialogs::handle(popEv());assert(popEv()==EV_NONE && setBright==9 && actualLight==9);
  begin(Bright);assert(value==9);accept();assert(prefs.writes==1);
  prefs.fail=true;begin(Dim);preview(2);accept();
  assert(dialogs::state.type==lcd::DialogType::Error && setDim==1 && actualLight==9);
  prefs.fail=false;begin(Preset);preview(20);assert(value==EQ_COUNT-1 && audibleEQ!=eqGain);
  dialogs::handle(EV_MENU);assert(audibleEQ==eqGain && activeEQ()==0);
  eqSel=2;begin(Preset);accept();assert(activeEQ()==2);
  int committed=prefs.writes;
  begin(Preset);accept();assert(prefs.writes==committed);
  begin(Format);preview(-1);accept();assert(!set24h);
  begin(Format);preview(1);accept();assert(set24h);
  dialogs::showConfirm("Reset WiFi?","","",nullptr);
  assert(!dialogs::state.yes);dialogs::handle(EV_MENU);
  begin(Timeout);preview(-20);assert(!value);preview(30);assert(value==4);accept();
  begin(Sounds);preview(-1);accept();assert(!btSounds);
  set24h=false;begin(Date);editMonth=2;editDay=29;editYear=2024;editHour=0;preview(0);
  assert(editDay==29 && strstr(dialogs::state.message,"12:"));
  preview(1);assert(editDay==28);editHour=12;preview(0);assert(strstr(dialogs::state.message,"PM"));
  dialogs::handle(EV_MENU);assert(!clockWrites);
  set24h=true;begin(Date);editYear=2026;
  for(int i=0;i<5;i++)accept();
  assert(!clockWrites && !strcmp(dialogs::state.title,"Save"));accept();assert(clockWrites==1);
}
void checkSession(){
  using namespace radioBT;
  Session s;
  uint8_t a[6]={1},b[6]={2};
  int up=0,down=0;
  auto event=[&](bool connected,bool on=true,bool mute=false,int v=9){
    if(s.link(connected,a,now) && (cueEvent(s.serial,connected,volume(on,mute,v))&2))
      ++(connected?up:down);
  };
  event(false);event(true);event(true);assert(!*s.name);
  now+=500;s.remote(a,(const uint8_t*)"A");now-=500;assert(!strcmp(s.name,"A"));
  assert(s.notify(now+1999,false) && !s.notify(now+2000,false) && !s.notify(now,true));
  s.streaming=true;s.tick(now+500);s.streaming=false;s.tick(now+900);
  assert(s.track.elapsed==500);s.streaming=true;s.tick(now+1000);
  s.playback=2;s.tick(now+1200);assert(s.track.elapsed==600);
  s.playback=1;s.tick(now+1300);assert(s.track.elapsed==700);
  event(false);event(false);assert(up==1 && down==1 && !strcmp(s.name,"A"));
  event(true,false);event(false,true,true);event(true,true,false,0);
  assert(up==1 && down==1);
  s.link(true,b,now);s.remote(a,(const uint8_t*)"Late A");assert(!*s.name);
  s.remote(b,(const uint8_t*)"  B\n extended phone name beyond screen width");
  lcd::Dialog d;d.copy(d.message,s.name);assert(strlen(d.message)==21 && strstr(d.message,"..."));
  auto& t=s.track;t.reset(UINT32_MAX-10);t.tick(9,true);assert(t.elapsed==20);
  t.setTitle("Long",10);t.length(7200000);t.position(600000);t.position(9000);
  t.setTitle("Long",11);t.position(UINT32_MAX);assert(t.exact && t.elapsed==9000);
  t.position(9000000);assert(t.elapsed==7200000);
  t.setTitle("Next",12);assert(!t.duration && !t.exact && !t.elapsed);
  t.length(UINT32_MAX);assert(!t.duration);t.length(0);t.tick(112,true);assert(t.elapsed==100 && !t.duration);
  char tm[12];lcd::trackTime(tm,3661);assert(!strcmp(tm,"1:01:01"));
}
void checkCues(){
  using namespace radioBT;
  for(int v=0;v<=15;v++){
    assert(levels::bluetooth(v)==(v*127+7)/15);
    assert(levels::internet(v)==(v*21+7)/15);
  }
  int16_t full[]={32767,-32768};
  levels::btInput.observe(full,2);
  assert(levels::btInput.take()==32768 && !levels::btInput.take());
  int16_t pcm[256]={};
  Mixer m;
  assert(!m.fill(0,9,44100,pcm,128,false));
  for(unsigned serial=1;serial<=2;serial++){
    unsigned token=cueEvent(serial,serial==1,true);
    unsigned written=0;
    while(m.pending(token)){
      assert(m.fill(token,9,44100,pcm,128,false));
      written+=m.rendered;
    }
    assert(written==35280 && !m.fill(token,9,44100,pcm,128,false));
  }
  m.fill(cueEvent(3,false,true),10,44100,pcm,128,false);
  m.fill(cueEvent(4,true,true),10,44100,pcm,128,false);
  assert(m.cue.samples==BtCues::Connected);
  assert(!m.fill(0,10,44100,pcm,128,false)); // intentional exit
  assert(!m.fill(cueEvent(5,true,false),10,44100,pcm,128,false));
  // A manual disconnect test during real music must not gate packets.
  int16_t song[]={12345,-23456};
  assert(m.fill(cueEvent(6,false,false),15,44100,song,1,true));
  assert(song[0]==12345 && song[1]==-23456);
  unsigned rates[]={16000,32000,44100,48000};
  for(auto hz:rates)for(int up=0;up<2;up++){
    Cue cue;cue.start(up);
    unsigned frames=0;int peak=0;
    while(cue.index<cue.count){
      int16_t pair[2];cue.render(pair,1,hz,15,false);
      assert(pair[0]==pair[1]);
      int mag=pair[0]<0?-int(pair[0]):pair[0];
      if(mag>peak)peak=mag;
      ++frames;
    }
    int limit=up?10500:9000;
    assert(peak<=limit && peak>limit*9/10 && frames==(cue.count*hz+15999)/16000);
    if(hz==16000)assert(peak==limit);
    printf("%s %u Hz frames=%u peak=%d\n",up?"connect":"disconnect",hz,frames,peak);
    cue.start(up);cue.percent=50;
    while(cue.index<cue.count){
      int sample=cue.next(hz,15);
      assert(sample>=-limit/2 && sample<=limit/2);
    }
    cue.percent=100;
    cue.start(up);
    while(cue.index<cue.count){
      int16_t pair[]={32767,-32768};cue.render(pair,1,hz,15,true);
      assert(pair[0]==32767 && pair[1]==-32768);
    }
  }
  printf("PCM bytes %u\n",unsigned(sizeof(BtCues::Connected)+sizeof(BtCues::Disconnected)));
}
int main(){checkSettings();checkSession();checkCues();puts("Radio checks passed");}
