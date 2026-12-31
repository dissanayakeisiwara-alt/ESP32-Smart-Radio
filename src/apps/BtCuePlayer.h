#pragma once
#include "BtCues.h"
namespace radioBT {
static_assert(BtCues::ConnectedCount==12800 && BtCues::DisconnectedCount==12800 &&
              BtCues::sampleRate==16000,"Unexpected Bluetooth cue format");
struct Cue {
  const int16_t* samples=nullptr;
  uint32_t count=0,index=0,phase=0;
  int percent=100;
  void start(bool up){
    samples=up?BtCues::Connected:BtCues::Disconnected;
    count=up?BtCues::ConnectedCount:BtCues::DisconnectedCount;
    index=phase=0;
  }
  // Fractional source frame at the current I2S rate. Apply local gain once.
  int16_t next(uint32_t rate,int level){
    if(index>=count)return 0;
    int a=samples[index],b=index+1<count?samples[index+1]:0;
    int x=a+int(int64_t(b-a)*phase/rate);
    unsigned ramp=index<80?index:count-index<80?count-index:80;
    x=int(int64_t(x)*level*ramp*percent/(15*80*100));
    phase+=BtCues::sampleRate;
    index+=phase/rate;phase%=rate;
    return int16_t(x); // Bounded by the embedded peak at 15 and 100%.
  }
  void render(int16_t* pcm,int frames,uint32_t rate,int level,bool mix){
    for(int i=0;i<frames;i++){
      int v=next(rate,level);
      for(int j=0;j<2;j++,pcm++){
        int m=mix?*pcm:0;
        // Reduce cue gain near full scale without changing the music.
        *pcm=m+v*(32768-(m<0?-m:m))/32768;
      }
    }
  }
};

// A single latest-event mailbox supersedes any unfinished cue. The worker
// calls this even when no decoded audio is being delivered.
struct Mixer {
  unsigned seen=0,rendered=0;
  Cue cue;
  // Keep the consumed token so an idle iteration cannot replay the cue.
  void finish(){cue=Cue{};rendered=0;}
  bool pending(unsigned token)const{return seen!=token || cue.index<cue.count;}
  bool fill(unsigned token,int level,unsigned rate,int16_t* pcm,int frames,bool music,int percent=100){
    if(seen!=token){
      seen=token;
      finish();
      if(token&2)cue.start(token&1);
    }
    cue.percent=percent;
    if(!level || !percent)finish();
    if(cue.index>=cue.count)return music; // Cue direction is independent of the real link.
    // Count only real cue frames in an idle tail, even across a rate change.
    unsigned remaining=(cue.count-cue.index)*rate-cue.phase;
    rendered=(remaining+BtCues::sampleRate-1)/BtCues::sampleRate;
    if(rendered>unsigned(frames))rendered=frames;
    cue.render(pcm,music?frames:int(rendered),rate,level,music);
    return true;
  }
};
}
