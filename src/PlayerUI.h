#pragma once
// ESP32 adapter. Keep hardware calls out of src/ui so the browser can run it too.
#include "core/HomeHelpers.h"
#include "ui/Player.h"

void splitStreamTitle(char* artistOut, size_t an, char* titleOut, size_t tn) {
  const char* sep = strstr(streamTitle, " - ");
  if (sep) {
    size_t alen = min((size_t)(sep - streamTitle), an - 1);
    memcpy(artistOut, streamTitle, alen); artistOut[alen] = 0;
    strlcpy(titleOut, sep + 3, tn);
  } else {
    artistOut[0] = 0;
    strlcpy(titleOut, streamTitle, tn);
  }
}
lcd::State readStatus(){
  lcd::State s;
  s.mode=fmMode?lcd::FM:btMode?lcd::BT:lcd::NET;
  s.ms=millis(); s.volume=uiVol; s.muted=muted;
  s.online=fmMode?fmReady:btMode?a2dp_sink.is_connected():wifiOk;
  s.playing=audioActive; s.signal=constrain((fmRSSI+2)/8,0,4);
  struct tm t={}; getNow(t);
  s.hour=t.tm_hour; s.minute=t.tm_min; s.use24=set24h;
  return s;
}

void drawPlayer(){
  lcd::State s=readStatus();
  char title[96]={},artist[96]={};
  if(fmMode){
    s.ready=fmReady; s.frequency=fmFreq; s.stereo=fmStereo;
    s.name=ps; s.radioText=rt[0]?rt:rtB;
    s.ms-=fmChanged;
    // Pair adjacent signal samples to retain the original time span.
    for(int i=0;i<16;i++)
      s.bars[i]=(3*(historyRSSI[2*i]+historyRSSI[2*i+1])+1)/2;
  }else if(btMode){
    strlcpy(title,btTitle,sizeof(title));strlcpy(artist,btArtist,sizeof(artist));
    s.title=title; s.artist=artist; s.seconds=elapsedMs/1000;
    // One continuous column per FFT band, with single-pixel height steps.
    static_assert(BANDS==16,"Update display mapping for changed band count");
    for(int i=0;i<BANDS;i++)
      s.bars[i]=constrain(int(18*vizBars[i]+0.5f),0,18);
  }else{
    s.channelCount=NUM_STATIONS; s.paused=radioPaused; s.name=curStationName();
    s.preset=customActive?0:stationIdx+1;
    splitStreamTitle(artist,sizeof(artist),title,sizeof(title));
    if(strcasecmp(title,s.name)!=0 && strcasecmp(title,"Unknown")!=0){s.title=title;s.artist=artist;}
  }
  lcd::player({u8g2.getBufferPtr()},s);
}
void menuLabel(int,char*,size_t);
void drawMainMenu(int count){
  char labels[12][32]; const char* rows[12];
  for(int i=0;i<count;i++){menuLabel(i,labels[i],sizeof(labels[i]));rows[i]=labels[i];}
  lcd::list({u8g2.getBufferPtr()},readStatus(),rows,count,menuSel);
}
