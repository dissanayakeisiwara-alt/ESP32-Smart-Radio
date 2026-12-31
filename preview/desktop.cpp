// Tiny adapter compiled only for the browser. No Arduino headers or credentials.
#include "../src/ui/Player.h"
#include "../src/ui/Dialog.h"
#include "../src/ui/SetupScreen.h"
#include "build/station_font.h"
static unsigned char frame[1024], levels[16];
static char fields[8][128];

// Firmware uses U8g2 directly. Reproduce its baseline and cell dimensions here.
static void stationText(lcd::Canvas c,const char* text,int x,int baseline,bool on=true){
#if HAS_PROFONT
  for(;*text; ++text,x+=5){
    int ch=*text;
    if(ch<32 || ch>126)ch='?';
    for(int y=0;y<10;y++)for(int i=0;i<5;i++)
      if(fontRows[(ch-32)*10+y] & (1<<i))c.box(x+i,baseline-8+y,1,1,on);
  }
#else
  c.text(text,x,baseline-7,1,0,112,on);
#endif
}

static void centered(lcd::Canvas c,const char* text,int y){
  stationText(c,text,(128-5*lcd::length(text))/2,y);
}

static void stationList(lcd::Canvas c,int mode,int total,int selected,int playing,int menu){
  stationText(c,menu==6?"Delete Station":mode==0?"FM STATIONS":"Stations",2,9);
  const char* right=menu==6?"MENU Back":fields[4];
  stationText(c,right,126-5*lcd::length(right),9);
  c.box(0,11,128,1);
  if(!total){centered(c,"No saved stations",32);centered(c,"MENU Back",47);return;}
  int top=selected>0?selected-1:0;
  if(top+4>total)top=total>4?total-4:0;
  for(int r=0;r<4 && top+r<total;r++){
    int y=14+r*12;
    if(mode==0 && menu==5 && top+r==3){
      centered(c,"Saved Stations",y+9);
      c.box(2,y+5,24,1);c.box(102,y+5,24,1);
      continue;
    }
    bool highlight=selected==top+r;
    if(highlight)c.box(0,y,124,11);
    stationText(c,fields[r],3,y+9,!highlight);
    if(playing==top+r)for(int i=0;i<7;i++)
      c.box(114,y+2+i,7-2*(i>3?i-3:3-i),1,!highlight);
  }
  if(total>4){
    int h=192/total;
    if(h<4)h=4;
    c.box(126,14,1,48);
    c.box(125,14+(48-h)*selected/(total-1),3,h);
  }
}

extern "C" {
unsigned char* dataPtr(){return levels;}
char* fieldPtr(int n){return fields[n];}
unsigned char* paint(int mode,unsigned ms,int volume,int signal,int freq,int preset,
                     int flags,unsigned seconds,int menu,int selection,int hour,int minute,int total,int kind,int yes,int progress,unsigned duration,unsigned rowAge){
  for(int i=0;i<1024;i++)frame[i]=0;
  lcd::State s;
  s.channelCount=total;
  s.mode=(lcd::Mode)mode; s.nameMs=s.ms=ms;s.titleMs=s.artistMs=rowAge; s.volume=volume;s.signal=signal;
  s.frequency=freq;s.preset=preset;s.seconds=seconds;s.duration=duration;s.estimated=flags&64;s.hour=hour;s.minute=minute;
  s.stereo=flags&1;s.online=flags&2;s.playing=flags&4;s.paused=flags&8;
  s.muted=flags&16;s.use24=flags&32;
  s.name=fields[0];s.title=fields[1];s.artist=fields[2];s.radioText=fields[3];
  for(int i=0;i<16;i++)s.bars[i]=levels[i];
  lcd::Canvas c{frame};
  if(menu>=5)stationList(c,mode,total,selection,preset-1,menu);
  else if(menu==3 || menu==4){lcd::setupScreen(c,menu==4);}
  else if(menu==1){
    const char* rows[]={"NOW PLAYING",mode==0?"FM RADIO *":"FM RADIO",
      mode==1?"INTERNET RADIO *":"INTERNET RADIO",mode==2?"BLUETOOTH *":"BLUETOOTH",
      "CLOCK","BACK"};
    lcd::list(c,s,rows,6,selection);
  }else if(menu==2){
    char time[]="00:00";lcd::pairDigits(time,(hour+11)%12+1);lcd::pairDigits(time+3,minute);
    c.text(time,24,24,2);c.text(hour>=12?"PM":"AM",90,31);
  }else lcd::player(c,s);
  if(kind){
    lcd::Dialog dialog;
    dialog.open((lcd::DialogType)kind,ms,fields[5],fields[6],fields[7]);
    dialog.yes=yes; dialog.percent=progress;
    lcd::drawDialog(c,dialog,stationText);
  }
  return frame;
}
}
