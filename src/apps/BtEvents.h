#pragma once
#include "BtOutput.h"

namespace radioBT {
Session live;
Snapshot view;
portMUX_TYPE guard=portMUX_INITIALIZER_UNLOCKED;
struct Locked {
  Locked(){portENTER_CRITICAL(&guard);}
  ~Locked(){portEXIT_CRITICAL(&guard);}
};
bool notice=false;
std::atomic<int> remoteVolume{-1};

// Observe the existing library request. Its cached get_peer_name() has no
// address or freshness information. Always forward GAP to the original sink.
class Sink : public BluetoothA2DPSink {
public:
  float musicGain(){
    auto* v=volume_control();
    return float(v->get_volume_factor())/v->get_volume_factor_max();
  }
protected:
  void handle_connection_state(uint16_t event,void* data)override{
    auto& c=static_cast<esp_a2d_cb_param_t*>(data)->conn_stat;
    {
      Locked lock;
      bool up=c.state==ESP_A2D_CONNECTION_STATE_CONNECTED;
      if(up || c.state==ESP_A2D_CONNECTION_STATE_DISCONNECTED){
        bool mismatch=!up && live.linked && memcmp(live.address,c.remote_bda,6);
        bool changed=live.link(up,c.remote_bda,millis());
        output.connection(live.serial,up,changed,mismatch,Session::unknown(c.remote_bda));
        if(changed)output.link(live.serial,up);
      }else{
        output.intermediate(live.serial,c.state==ESP_A2D_CONNECTION_STATE_CONNECTING);
      }
    }
    BluetoothA2DPSink::handle_connection_state(event,data);
  }
  void app_gap_callback(esp_bt_gap_cb_event_t event,esp_bt_gap_cb_param_t* data)override{
    if(event==ESP_BT_GAP_READ_REMOTE_NAME_EVT && data->read_rmt_name.stat==ESP_BT_STATUS_SUCCESS){
      Locked lock;
      live.remote(data->read_rmt_name.bda,data->read_rmt_name.rmt_name);
    }
    BluetoothA2DPSink::app_gap_callback(event,data);
  }
};

Sink a2dp_sink;
void stream(esp_a2d_audio_state_t state,void*){
  Locked lock;
  live.streamState(state==ESP_A2D_AUDIO_STATE_STARTED,millis());
}
void status(esp_avrc_playback_stat_t state){
  Locked lock;
  live.playbackState(state==ESP_AVRC_PLAYBACK_ERROR?-1:int(state),millis());
}
void position(uint32_t ms){
  Locked lock;
  live.position(ms,millis());
}
void newTrack(uint8_t*){
  Locked lock;
  live.trackEvent(millis());
}
void metadata(uint8_t id,const uint8_t* text){
  char clean[64];
  sanitizeAscii(clean,sizeof(clean),(const char*)text);
  if(!clean[0])return;
  Locked lock;
  if(!live.linked)return;
  uint32_t now=millis();
  if(id==ESP_AVRC_MD_ATTR_TITLE){
    live.title(clean,now);
  }else if(id==ESP_AVRC_MD_ATTR_ARTIST)live.artist(clean,now);
  else if(id==ESP_AVRC_MD_ATTR_PLAYING_TIME){
    uint64_t ms=0;
    for(char* p=clean;*p;p++){
      if(*p<'0'||*p>'9')return;
      ms=ms*10+(*p-'0');
      if(ms>=UINT32_MAX){live.duration(0,now);return;}
    }
    live.duration(ms,now);
  }
}
void skip(bool next){
  {
    Locked lock;
    live.skip(millis());
  }
  if(next)a2dp_sink.next();else a2dp_sink.previous();
}
void pause(){
  {
    Locked lock;
    live.localPause(millis());
  }
  a2dp_sink.pause();
}
void poll(){
  int v=remoteVolume.exchange(-1);
  if(v>=0 && a2dp_sink.get_volume()==v){
    uiVol=constrain((v*15+63)/127,0,15);
    if(v>0)muted=false;
  }
  output.gain(btSounds,muted,uiVol);
  uint32_t old=view.serial;
  {
    Locked lock;
    live.tick(millis());
    view=live;
  }
  if(old!=view.serial)notice=true;
  if(!view.notify(millis(),dialogs::state.active() || dimmed ||
      (screen!=SCR_PLAYER && screen!=SCR_HOME)))notice=false;
  audioActive=view.playing();
  elapsedMs=view.track.elapsed;
}
void overlay(){
  if(!notice || !view.notify(millis(),dialogs::state.active()))return;
  lcd::Dialog d;
  d.open(lcd::DialogType::Info,view.changed,view.linked?"Connected":"Disconnected",view.name);
  dialogs::paint(d);
}
}

using radioBT::a2dp_sink;
