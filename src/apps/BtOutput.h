#pragma once
#include "BtCuePlayer.h"
#include "BtSession.h"
#include <atomic>

namespace radioBT {
// The library installs its legacy driver once. Keep TX running with DMA
// auto-clear on idle. Only the worker changes its clock or submits samples.
class Output : public BluetoothA2DPOutputLegacy {
  struct Packet {
    uint32_t session;
    unsigned bytes;
    int16_t pcm[256];
  };
  QueueHandle_t queue=nullptr;
  TaskHandle_t volatile worker=nullptr;
  // Session identity gates music only. Manual tests must never fake a link
  // transition or invalidate packets already queued by the phone.
  std::atomic<unsigned> rate{44100},session{0},event{0};
  std::atomic<int> level{0};
  std::atomic<bool> running{false};
  unsigned sequence=0; // serialized by the session guard
  struct Trace {
    const char* text;
    unsigned token,frames,peak;
    int error;
  };
  QueueHandle_t traces=nullptr;
  void log(const char* text,unsigned token,unsigned frames=0,unsigned peak=0,int error=0){
    Trace item{text,token,frames,peak,error};
    if(!traces || !xQueueSend(traces,&item,0))++lostLogs;
  }
  void pump(){
    unsigned hz=44100,frames=0,peak=0;
    Mixer mixer;
    Packet p;
    bool playing=false;
    while(running){
      bool music=xQueueReceive(queue,&p,mixer.pending(event.load())?0:1+pdMS_TO_TICKS(4))==pdTRUE;
      unsigned token=event.load();
      if(music && (p.session!=session.load() || !(p.session&1)))continue;
      unsigned nextRate=rate.load();
      if(nextRate!=hz){
        esp_err_t err=i2s_set_clk(i2s_port,nextRate,I2S_BITS_PER_SAMPLE_16BIT,I2S_CHANNEL_STEREO);
        if(err!=ESP_OK){
          ++errors;log("clock error",token,0,0,err);
          rate=hz;
        }else{
          mixer.cue.phase=0;
          hz=nextRate;
          activeRate=hz;
        }
      }
      int gain=level.load(),pct=percent.load();
      if(token!=mixer.seen || gain<=0 || !pct){
        if(playing)log(token!=mixer.seen?"cancelled: superseded":
                       gain==-2?"cancelled: sounds off":gain==-1?"cancelled: muted":
                       !gain?"cancelled: VOL 0":"cancelled: gain 0",mixer.seen,frames,peak);
        playing=false;
        frames=peak=0;
      }
      if(!music)p.bytes=sizeof(p.pcm);
      if(!mixer.fill(token,max(0,gain),hz,p.pcm,p.bytes/4,music,pct))continue;
      if(!running || (music && p.session!=session.load()))continue;
      if(!music && token!=event.load())continue;
      bool hasCue=mixer.cue.count!=0;
      if(!music)p.bytes=mixer.rendered*4;
      if(hasCue && !playing){
        playing=true;
        log("playback started",token);
      }
      // The legacy write wrapper replaces bytes_written with the requested
      // size even on failure. Check the driver directly in this sole writer.
      size_t written=0;
      esp_err_t err=i2s_write(i2s_port,p.pcm,p.bytes,&written,pdMS_TO_TICKS(40));
      if(hasCue){
        frames+=written/4;
        for(unsigned i=0;i<written/2;i++){
          unsigned magnitude=abs(int(p.pcm[i]));
          if(magnitude>peak)peak=magnitude;
        }
      }
      if(err!=ESP_OK || written!=p.bytes){
        if(++errors==1 || hasCue)log("write error",token,frames,peak,err==ESP_OK?-1:err);
        mixer.finish();
        playing=false;frames=peak=0;
      }else if(hasCue && mixer.cue.index>=mixer.cue.count){
        log("playback completed",token,frames,peak);
        mixer.finish();
        playing=false;frames=peak=0;
      }
    }
    worker=nullptr;
    vTaskDelete(nullptr);
  }
 public:
  std::atomic<unsigned> overruns{0},errors{0},lostLogs{0},activeRate{0};
  std::atomic<int> percent{100};
  bool diagnostic(char* buf,size_t n){
    Trace item;
    if(!traces || !xQueueReceive(traces,&item,0))return false;
    if(!strncmp(item.text,"link ",5)){
      snprintf(buf,n,"[bt session %u] %s\n",item.token,item.text);
      return true;
    }
    snprintf(buf,n,"[cue %u %s] %s samples/ch=%u peak=%u err=%d\n",
             item.token>>2,item.token&1?"connect":"disconnect",item.text,
             item.frames,item.peak,item.error);
    return true;
  }
  bool prepare(){
    queue=xQueueCreate(16,sizeof(Packet));
    traces=xQueueCreate(12,sizeof(Trace));
    if(!queue)return false;
    running=true;
    TaskHandle_t handle=nullptr;
    if(xTaskCreate([](void* self){static_cast<Output*>(self)->pump();},
                   "btOut",3072,this,19,&handle)!=pdPASS){
      running=false;vQueueDelete(queue);queue=nullptr;return false;
    }
    worker=handle;
    return true;
  }
  bool begin()override{
    if(BluetoothA2DPOutputLegacy::begin()){
      activeRate=i2s_config.sample_rate;
      return true;
    }
    ++errors;
    log("I2S init failed",0,0,0,-1);
    stop();
    return false;
  }
  // The sink gates decoded music on suspend. Keep DMA active for idle cues.
  void set_output_active(bool)override{}
  void set_sample_rate(int hz)override{if(hz>=16000 && hz<=48000)rate=hz;}
  void gain(bool enabled,bool muted,int v){
    level=!enabled?-2:muted?-1:v;
  }
  void request(bool up){
    int v=level.load();
    const char* reason=!running || !activeRate?"suppressed: I2S unavailable":
      v==-2?"suppressed: sounds off":v==-1?"suppressed: muted":
      !v?"suppressed: VOL 0":!percent?"suppressed: gain 0":nullptr;
    unsigned token=cueEvent(++sequence,up,!reason);
    log("requested",token);
    log(reason?reason:"accepted, queued",token);
    event=token;
  }
  void intermediate(unsigned serial,bool connecting){
    log(connecting?"link connecting":"link disconnecting",serial);
  }
  void connection(unsigned serial,bool up,bool changed,bool mismatch,bool missing){
    const char* state=up?"link connected":"link disconnected";
    if(!changed)state=mismatch?"link stale disconnect ignored":
      up?"link duplicate connect ignored":"link redundant disconnect ignored";
    else if(!up && mismatch)state=missing?"link disconnected (address absent)":
                                         "link disconnected (address changed)";
    log(state,serial);
  }
  void link(unsigned serial,bool up){
    session=(serial<<1)|unsigned(up);
    request(up);
  }
  void stop(){running=false;activeRate=0;session=0;event=0;}
  void end()override{
    stop();
    while(worker)vTaskDelay(1);
    BluetoothA2DPOutputLegacy::end();
    if(queue)vQueueDelete(queue);
    queue=nullptr;
  }
  size_t write(const uint8_t* data,size_t len)override{
    Packet p;
    p.session=session.load();
    for(size_t offset=0;running && offset<len;offset+=p.bytes){
      p.bytes=min(sizeof(p.pcm),len-offset);
      memcpy(p.pcm,data+offset,p.bytes);
      if(!xQueueSend(queue,&p,0)){++overruns;break;}
    }
    // Returning zero would make the installed sink retry forever.
    return len;
  }
};
Output output;
}
