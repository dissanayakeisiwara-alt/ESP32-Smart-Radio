// Tiny adapter compiled only for the browser. No Arduino headers or credentials.
#include "../src/ui/Player.h"
#include "../src/ui/SetupScreen.h"
static unsigned char frame[1024], levels[16];
static char fields[5][128];

extern "C" {
unsigned char* dataPtr(){return levels;}
char* fieldPtr(int n){return fields[n];}
unsigned char* paint(int mode,unsigned ms,int volume,int signal,int freq,int preset,
                     int flags,unsigned seconds,int menu,int selection,int hour,int minute,int total){
  for(int i=0;i<1024;i++)frame[i]=0;
  lcd::State s;
  s.channelCount=total;
  s.mode=(lcd::Mode)mode; s.ms=ms; s.volume=volume;s.signal=signal;
  s.frequency=freq;s.preset=preset;s.seconds=seconds;s.hour=hour;s.minute=minute;
  s.stereo=flags&1;s.online=flags&2;s.playing=flags&4;s.paused=flags&8;
  s.muted=flags&16;s.use24=flags&32;
  s.name=fields[0];s.title=fields[1];s.artist=fields[2];s.radioText=fields[3];
  for(int i=0;i<16;i++)s.bars[i]=levels[i];
  lcd::Canvas c{frame};
  if(menu==3 || menu==4){lcd::setupScreen(c,menu==4);}
  else if(menu==1){
    const char* rows[]={"NOW PLAYING",mode==0?"FM RADIO *":"FM RADIO",
      mode==1?"INTERNET RADIO *":"INTERNET RADIO",mode==2?"BLUETOOTH *":"BLUETOOTH",
      "CLOCK","BACK"};
    lcd::list(c,s,rows,6,selection);
  }else if(menu==2){
    char time[]="00:00";lcd::pairDigits(time,(hour+11)%12+1);lcd::pairDigits(time+3,minute);
    c.text(time,24,24,2);c.text(hour>=12?"PM":"AM",90,31);
  }else lcd::player(c,s);
  return frame;
}
}
