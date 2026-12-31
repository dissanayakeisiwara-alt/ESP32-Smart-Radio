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
  uint32_t stored=0;
  uint32_t getUInt(const char*,uint32_t fallback){return stored?stored:fallback;}
  size_t putUInt(const char*,uint32_t v){writes++;if(fail)return 0;stored=v;return 4;}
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
struct {void println(const char*){} void printf(const char*,...){}} Serial;
void rebootSpecial(bool,bool){}
bool fmMode=false,pressed=false;
unsigned now=100;
unsigned millis(){return now;}
void pinMode(int,int){}
int digitalRead(int){return pressed?LOW:1;}
void ledcWrite(int,int){}
#include "../src/core/State.h"
#define PI 3.14159265359f
#include "../src/apps/BluetoothEQ.h"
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
  prefs.fail=false;restoreEQ();
  previewEQ(3);assert(audibleEQ!=eqGain);cancelEQ();assert(audibleEQ==eqGain && activeEQ()==0);
  assert(presetEQ(2) && activeEQ()==2);
  int committed=prefs.writes;
  assert(presetEQ(2) && prefs.writes==committed);
  prefs.fail=true;previewEQ(1);assert(!presetEQ(1) && activeEQ()==2 && audibleEQ==eqGain);
  prefs.fail=false;memset(eqGain,0,3);restoreEQ();assert(eqSelection()==2);
  struct Tone {
    int8_t bands[3];
    void setTone(int8_t a,int8_t b,int8_t c){bands[0]=a;bands[1]=b;bands[2]=c;}
  } player;
  RadioTone tone;
  btSampleRate(48000);
  unsigned tick=0;
  for(int p=0;p<EQ_COUNT;p++){
    previewEQ(p);assert(presetEQ(p) && eqSelection()==p && !eqApplied());
    int16_t pcm[2048]={};pcm[0]=pcm[1600]=4096;
    btEQProcess((const uint8_t*)pcm,sizeof(pcm));
    assert(eqApplied() && !pcm[1601]);
    if(!p)assert(pcm[0]==4096 && pcm[1600]==4096);
    else assert(pcm[1600]!=4096 || pcm[1602]!=0);
    for(int step=0;step<15;step++)if(tone.update(player,eqGain,p!=0,tick+=8))break;
    assert(!memcmp(player.bands,EQ_VALUES[p],3));
  }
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
void checkTransitions(){
  using namespace radioBT;
  Session s;
  uint8_t a[6]={1},b[6]={2},none[6]={};
  assert(s.link(true,a,0));
  s.streamState(true,10);s.playbackState(1,20);
  s.title("First",30);s.artist("Artist A",40);s.duration(210000,50);
  s.tick(200);s.position(8000,300);
  assert(s.displayPlaying && s.track.duration==210000);

  // Next from a button or the encoder, followed by separately delivered fields.
  s.skip(400);s.streamState(false,410);s.playbackState(2,420);
  s.trackEvent(460);s.artist("Artist B",470);s.duration(180000,490);
  uint32_t angle=s.animationMs;
  s.tick(900);
  assert(!s.playing() && s.displayPlaying && s.track.elapsed==8110 && s.animationMs==angle);
  assert(!strcmp(s.track.title,"First") && !strcmp(s.track.artist,"Artist A"));
  s.title("Second",950);s.tick(1099);assert(!strcmp(s.track.title,"First"));
  s.tick(1100);
  assert(!strcmp(s.track.title,"Second") && !strcmp(s.track.artist,"Artist B"));
  assert(s.track.duration==180000 && !s.track.elapsed && s.displayPlaying);
  s.streamState(true,1120);s.playbackState(1,1140);s.tick(1340);
  assert(s.track.elapsed==200);

  // Previous and rapid skips discard an incomplete generation.
  s.skip(1400);s.trackEvent(1420);s.artist("Discard",1450);s.duration(9999,1460);
  s.skip(1500);s.trackEvent(1540);s.title("Third",1570);s.position(70,1600);
  s.tick(1720);
  assert(!strcmp(s.track.title,"Third") && !*s.track.artist && !s.track.duration);
  assert(s.track.elapsed==190 && s.track.exact);
  s.artist("Artist C",1800);s.duration(190000,1850);s.tick(2000);
  assert(!strcmp(s.track.artist,"Artist C") && s.track.duration==190000);
  uint32_t rev=s.revision;
  s.title("Third",2100);s.tick(2400);assert(s.revision==rev && s.track.exact);

  // Phone-initiated change without a track event, artist first.
  s.artist("Artist D",3000);s.tick(3300);
  assert(!strcmp(s.track.artist,"Artist C"));
  s.title("Fourth",3400);s.tick(3550);
  assert(!strcmp(s.track.artist,"Artist D") && !s.track.duration && !s.track.exact);
  assert(s.track.elapsed==150);

  // A local pause bypasses grace and a real pause freezes the clock.
  s.localPause(3600);assert(!s.displayPlaying);
  s.playbackState(2,3620);s.streamState(false,3650);s.tick(6000);
  assert(!s.displayPlaying && s.track.elapsed==200);
  s.playbackState(1,6200);s.streamState(true,6300);s.tick(6400);
  assert(s.displayPlaying && s.track.elapsed==300);

  // Temporary gaps and call-like interruptions never create link edges.
  s.streamState(false,6500);s.tick(6800);assert(s.displayPlaying && s.track.elapsed==400);
  s.streamState(true,6850);s.playbackState(2,6950);s.tick(7349);assert(s.displayPlaying);
  s.tick(7350);assert(!s.displayPlaying);
  s.streamState(false,7400);s.tick(16000);
  assert(s.track.elapsed==500 && s.serial==1 && !strcmp(s.track.title,"Fourth"));
  s.streamState(true,16200);s.playbackState(1,16300);

  // End of song, no metadata, then delayed data and real link loss.
  s.track.length(10000);s.position(9900,16350);s.streamState(false,16450);
  s.tick(16990);assert(s.displayPlaying && s.track.elapsed==10000);
  s.trackEvent(17000);s.streamState(true,17000);
  s.tick(17999);assert(!strcmp(s.track.title,"Fourth"));
  s.tick(18000);assert(!*s.track.title && !*s.track.artist && s.track.elapsed==1000);
  s.title("Late",18200);s.tick(18400);assert(!strcmp(s.track.title,"Late"));
  s.skip(18500);assert(s.link(false,none,18520));
  assert(!s.linked && !s.displayPlaying && !*s.track.title && !s.changing);
  assert(s.link(true,b,18600) && !s.link(false,a,18620));
  assert(s.linked && s.serial==3);
  s.streamState(true,UINT32_MAX-300);s.skip(UINT32_MAX-220);
  s.streamState(false,UINT32_MAX-210);s.trackEvent(UINT32_MAX-200);
  s.title("Wrap",UINT32_MAX-90);s.tick(70);
  assert(s.displayPlaying && !strcmp(s.track.title,"Wrap") && !s.track.elapsed);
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
int main(){checkSettings();checkSession();checkTransitions();checkCues();puts("Radio checks passed");}
