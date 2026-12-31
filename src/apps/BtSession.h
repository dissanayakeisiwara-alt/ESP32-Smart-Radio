#pragma once
#include <stdint.h>
#include <string.h>

namespace radioBT {
struct Track {
  uint32_t elapsed=0,duration=0,stamp=0;
  bool exact=false;
  char title[64]={},artist[64]={};
  void tick(uint32_t now,bool playing){
    uint32_t limit=duration?duration:UINT32_MAX-1;
    uint32_t dt=now-stamp;
    if(playing)elapsed=dt>=limit-elapsed?limit:elapsed+dt;
    stamp=now;
  }
  void reset(uint32_t now){*this=Track{};stamp=now;}
  void setTitle(const char* clean,uint32_t now){
    if(!*clean)return;
    if(*title && strcmp(title,clean))reset(now);
    strncpy(title,clean,sizeof(title)-1);
    title[sizeof(title)-1]=0;
  }
  void position(uint32_t ms){
    if(ms==UINT32_MAX)return;
    elapsed=duration && ms>duration?duration:ms;
    exact=true;
  }
  void length(uint32_t ms){
    duration=ms==UINT32_MAX?0:ms;
    if(duration && elapsed>duration)elapsed=duration;
  }
};
constexpr uint32_t TRACK_TRANSITION_GRACE_MS=1000;
constexpr uint32_t METADATA_SETTLE_MS=150;
constexpr uint32_t PAUSE_CONFIRM_MS=400;

struct Snapshot {
  uint32_t serial=0,changed=0;
  bool linked=false,streaming=false;
  int playback=-1;
  uint8_t address[6]={};
  char name[64]={};
  Track track;
  bool playing()const{return linked && streaming && (playback<0 || playback==1);}
  bool displayPlaying=false;
  uint32_t revision=0,animationMs=0;
  bool notify(uint32_t now,bool modal)const{return serial && !modal && now-changed<2000;}
};

// The display keeps the last complete track while a confirmed successor
// collects its own metadata and clock. Only actual playback advances time.
struct Session : Snapshot {
  Track draft;
  bool changing=false,dirty=false,hasDuration=false,skipPending=false;
  bool grace=false,heldPause=false,wasPlaying=false;
  uint32_t graceAt=0,fieldAt=0,confirmedAt=0,lastPlay=0,pauseAt=0;
  uint8_t retired[6]={};
  static bool unknown(const uint8_t* peer){
    static const uint8_t empty[6]={},invalid[6]={255,255,255,255,255,255};
    return !memcmp(peer,empty,6) || !memcmp(peer,invalid,6);
  }
  void clearDraft(){
    draft=Track{};dirty=hasDuration=changing=false;
  }
  void startGrace(uint32_t now){
    grace=true;graceAt=now;
  }
  void publish(){
    if(changing){
      track=draft;
      ++revision;
    }else{
      if(*draft.title)strcpy(track.title,draft.title);
      if(*draft.artist)strcpy(track.artist,draft.artist);
      if(hasDuration)track.length(draft.duration);
    }
    clearDraft();
  }
  void tick(uint32_t now){
    if(!linked)return;
    if(heldPause && now-pauseAt>=TRACK_TRANSITION_GRACE_MS){
      heldPause=false;
      (changing?draft:track).stamp=now;
    }
    bool run=playing() && !heldPause;
    Track& clock=changing?draft:track;
    if(run)animationMs+=now-clock.stamp;
    clock.tick(now,run);
    if(grace && now-graceAt>=TRACK_TRANSITION_GRACE_MS){
      grace=false;skipPending=false;
    }
    if(run){lastPlay=now;wasPlaying=true;}
    if(heldPause || (!run && !grace && now-lastPlay>=PAUSE_CONFIRM_MS))wasPlaying=false;
    displayPlaying=run || wasPlaying;

    bool settled=dirty && now-fieldAt>=METADATA_SETTLE_MS;
    if(changing){
      if((settled && *draft.title) || now-confirmedAt>=TRACK_TRANSITION_GRACE_MS)publish();
    }else if(settled && !skipPending){
      // Hold an artist/duration arriving ahead of a title. Fill gaps in
      // recently published metadata without waiting for another title.
      bool replacing=(*draft.artist && *track.artist && strcmp(track.artist,draft.artist)) ||
                     (hasDuration && track.duration && track.duration!=draft.duration);
      if(*draft.title || !replacing || now-fieldAt>=TRACK_TRANSITION_GRACE_MS)publish();
    }
  }
  void endGap(uint32_t now){
    // A phone may stop audio before it announces the next automatic track.
    // Only extend the pause window at the known end of the current track.
    if(playing() && !heldPause && !changing && track.duration &&
       track.duration-track.elapsed<=PAUSE_CONFIRM_MS)startGrace(now);
  }
  void streamState(bool started,uint32_t now){
    tick(now);
    if(!started)endGap(now);
    streaming=linked && started;
    if(!streaming)heldPause=false;
    tick(now);
  }
  void playbackState(int state,uint32_t now){
    tick(now);
    if(state==0 || state==2)endGap(now);
    playback=state;
    if(state==0 || state==2)heldPause=false;
    tick(now);
  }
  void localPause(uint32_t now){
    tick(now);
    heldPause=true;pauseAt=now;displayPlaying=wasPlaying=false;
  }
  void skip(uint32_t now){
    if(!linked)return;
    tick(now);
    clearDraft();track.stamp=now;
    startGrace(now);skipPending=true;
  }
  void confirm(uint32_t now){
    // A new generation cannot inherit a previous artist, duration or seek.
    // Retain fields already staged in this metadata burst.
    if(changing || !dirty || *draft.title || now-fieldAt>TRACK_TRANSITION_GRACE_MS)clearDraft();
    changing=true;confirmedAt=now;skipPending=false;startGrace(now);
    draft.stamp=now;
  }
  void trackEvent(uint32_t now){
    if(!linked)return;
    tick(now);
    if(changing && now-confirmedAt<METADATA_SETTLE_MS)return;
    confirm(now);
  }
  void field(uint32_t now){dirty=true;fieldAt=now;}
  void title(const char* text,uint32_t now){
    if(!linked || !*text)return;
    tick(now);
    if((changing && *draft.title && strcmp(draft.title,text)) ||
       (!changing && (*track.title || skipPending) && strcmp(track.title,text)))confirm(now);
    draft.setTitle(text,now);field(now);
  }
  void artist(const char* text,uint32_t now){
    if(!linked || !*text)return;
    tick(now);
    strncpy(draft.artist,text,sizeof(draft.artist)-1);
    draft.artist[sizeof(draft.artist)-1]=0;field(now);
  }
  void duration(uint32_t ms,uint32_t now){
    if(!linked)return;
    tick(now);draft.length(ms);hasDuration=true;field(now);
  }
  void position(uint32_t ms,uint32_t now){
    if(!linked || ms==UINT32_MAX)return;
    tick(now);
    (changing?draft:track).position(ms);
  }
  bool link(bool up,const uint8_t* peer,uint32_t now){
    bool same=!memcmp(address,peer,6);
    if(up==linked && (!up || same || unknown(peer)))return false;
    // A terminal event from this single-link sink can have a cleared BDA.
    // Ignore late teardown of a replaced peer, but never latch an old link
    // solely because its final address is unavailable.
    if(!up && !same && !unknown(peer) && !memcmp(retired,peer,6))return false;
    if(linked)memcpy(retired,address,6);
    ++serial;changed=now;linked=up;streaming=false;playback=-1;
    clearDraft();skipPending=grace=heldPause=wasPlaying=displayPlaying=false;
    animationMs=0;track.reset(now);++revision;
    if(up){memcpy(address,peer,6);name[0]=0;}
    else memset(address,0,6);
    return true;
  }
  void remote(const uint8_t* peer,const uint8_t* text){
    if(!linked || memcmp(address,peer,6))return;
    int n=0;
    for(int i=0;i<248 && text[i] && n<63;i++)
      if(text[i]>=32 && text[i]<127 && (n || text[i]!=' '))name[n++]=text[i];
    while(n && name[n-1]==' ')--n;
    name[n]=0;
  }
};
inline unsigned cueEvent(unsigned serial,bool up,bool audible){
  return (serial<<2)|(audible?2:0)|(up?1:0);
}
inline int volume(bool enabled,bool muted,int level){return enabled && !muted?level:0;}
}
