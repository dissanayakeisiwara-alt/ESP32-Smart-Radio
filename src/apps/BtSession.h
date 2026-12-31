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
struct Session {
  uint32_t serial=0,changed=0;
  bool linked=false,streaming=false;
  int playback=-1;
  uint8_t address[6]={};
  char name[64]={};
  Track track;
  bool playing()const{return linked && streaming && (playback<0 || playback==1);}
  void tick(uint32_t now){track.tick(now,playing());}
  bool link(bool up,const uint8_t* peer,uint32_t now){
    bool same=!memcmp(address,peer,6);
    if(up==linked && (!up || same))return false;
    if(!up && !same)return false;
    ++serial;changed=now;linked=up;streaming=false;playback=-1;
    track.reset(now);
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
  bool notify(uint32_t now,bool modal)const{return serial && !modal && now-changed<2000;}
};
inline unsigned cueEvent(unsigned serial,bool up,bool audible){
  return (serial<<2)|(audible?2:0)|(up?1:0);
}
inline int volume(bool enabled,bool muted,int level){return enabled && !muted?level:0;}
}
