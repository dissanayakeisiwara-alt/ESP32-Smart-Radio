#pragma once
#include <new>
#include <lwip/dns.h>
#include <lwip/tcpip.h>

// The PlatformIO adapter defines this symbol only for the single-owner build.
void radioSingleOwnerBuild();

namespace netRadio {
constexpr uint32_t StackBytes = 10240;
constexpr uint32_t StartLimitMs = 20000;
constexpr uint32_t SilentLimitMs = 9000;
constexpr uint32_t JoinIntervalMs = 12000;
constexpr uint32_t SelectDelayMs = 140;

// One producer per mailbox. A full snapshot lets overwrite coalesce rapid
// encoder events without losing changes to volume, mute, EQ or custom URLs.
struct Request {
  uint32_t generation;
  int station, volume;
  uint32_t eqTicket;
  int8_t tone[3];
  bool paused;
  char url[512];
};
struct AudioState {
  bool configured=false;
  int volume=-1;
  unsigned rate=0;
  int8_t tone[3]={};
};
AudioState observed;
struct Report {
  AudioState audio;
  uint32_t generation, pcm, ip;
  int rssi;
  bool online;
  char title[96], station[64];
};
QueueHandle_t requests=nullptr, reports=nullptr;
TaskHandle_t worker=nullptr;
uint32_t wanted=0; // published atomically by the UI before overwriting the mailbox
uint32_t generation=0; // UI only
int cachedRSSI=0;
uint32_t cachedIP=0;
uint32_t stationChanged=0;
bool stationDirty=false;
String networkName, networkKey; // moved to the worker on startup, cleared after begin

// Worker-only state, including callbacks invoked synchronously by Audio.
Report current={};
uint32_t toneTicket=0;
uint32_t attemptStart=0;

bool superseded(){
  return current.generation!=__atomic_load_n(&wanted,__ATOMIC_ACQUIRE);
}
bool expired(){
  uint32_t now=millis();
  return current.pcm ? now-current.pcm>=SilentLimitMs : now-attemptStart>=StartLimitMs;
}

// Keep separate rate limits per operation. Never print URLs or Wi-Fi settings.
struct Timer {
  const char* name;
  uint32_t last=0;
  explicit Timer(const char* label):name(label){}
  void finish(uint32_t start){
    uint32_t now=millis(), ms=now-start;
    if(ms>100 && (!last || now-last>=3000)){
      last=now;
      Serial.printf("[stall] %s %lu ms\n",name,(unsigned long)ms);
    }
  }
};
Timer uiGap("UI loop"), join("WiFi.begin"), reconnect("WiFi.reconnect"),
      dns("DNS"), tcp("TCP"), tls("TCP/TLS"), connectTimer("connect+request"),
      pump("HTTP/buffer/decode"), stopping("stopSong"), init("Audio init");

void publish(){
  xQueueOverwrite(reports,&current);
}

void clearStream(){
  current.pcm=0;
  current.title[0]=current.station[0]=0;
}

void stop(Audio& player){
  uint32_t start=millis();
  player.stopSong();
  stopping.finish(start);
  clearStream();
}

// lwIP owns the DNS callback. Never give it the worker's stack or a player.
// Only the short tcpip callback owns a heap copy of the hostname. A later
// DNS reply carries just a sequence number and cannot wake the wrong lookup.
namespace lookup {
struct Query { uint32_t id; char host[256]; };
struct Result { uint32_t id, address; };
QueueHandle_t replies=nullptr;
uint32_t sequence=0;

void complete(const char*,const ip_addr_t* address,void* token){
  uint32_t id=(uintptr_t)token;
  if(id!=__atomic_load_n(&sequence,__ATOMIC_ACQUIRE))return;
  Result result={id,0};
  if(address && IP_IS_V4(address))result.address=ip4_addr_get_u32(ip_2_ip4(address));
  xQueueOverwrite(replies,&result);
}

void start(void* data){
  Query* q=static_cast<Query*>(data);
  ip_addr_t address;
  void* token=(void*)(uintptr_t)q->id;
  err_t err=dns_gethostbyname(q->host,&address,complete,token);
  if(err!=ERR_INPROGRESS)complete(nullptr,err==ERR_OK?&address:nullptr,token);
  delete q;
}

bool resolve(const char* host,IPAddress& ip){
  if(ip.fromString(host))return true;
  Query* q=new(std::nothrow) Query;
  if(!q)return false;
  uint32_t id=__atomic_add_fetch(&sequence,1U,__ATOMIC_ACQ_REL);
  q->id=id;
  if(strlcpy(q->host,host,sizeof(q->host))>=sizeof(q->host) ||
     tcpip_try_callback(start,q)!=ERR_OK){
    delete q;
    return false;
  }
  uint32_t began=millis();
  while(!superseded() && !expired() && millis()-began<4000){
    Result result;
    if(xQueueReceive(replies,&result,pdMS_TO_TICKS(25))==pdTRUE && result.id==id){
      ip=IPAddress(result.address);
      return result.address!=0;
    }
  }
  return false;
}
} // namespace lookup
} // namespace netRadio

// Called by the generated library translation unit and the PCM gate.
bool radioCancelled(){
  return netRadio::superseded() || netRadio::expired();
}

bool radioConnect(WiFiClient& plain, WiFiClientSecure& secure, bool ssl,
                  const char* host, uint16_t port, uint16_t timeoutMs){
  using namespace netRadio;
  if(radioCancelled())return false;
  IPAddress ip;
  uint32_t start=millis();
  bool resolved=lookup::resolve(host,ip);
  dns.finish(start);
  if(!resolved || radioCancelled())return false;
  start=millis();
  bool ok;
  if(ssl){
    // Keep the original hostname for TLS SNI and the library's TLS policy.
    secure.setTimeout((timeoutMs+999)/1000);
    secure.setHandshakeTimeout(6);
    ok=secure.connect(ip,port,host,nullptr,nullptr,nullptr);
    tls.finish(start);
  }else{
    ok=plain.connect(ip,port,(int32_t)timeoutMs);
    tcp.finish(start);
  }
  if(ok && radioCancelled()){
    if(ssl)secure.stop();else plain.stop();
    return false;
  }
  return ok;
}

void audio_process_i2s(int16_t* pcm,uint16_t len,uint8_t bits,uint8_t channels,bool* send){
  *send=!radioCancelled();
  if(*send && len){
    netRadio::current.pcm=millis();
    if(netRadio::toneTicket)acknowledgeEQ(netRadio::toneTicket);
    // The pinned decoder doubles len when expanding mono to stereo.
    if(bits==16)levels::radioMusic.observe(pcm,channels==2?2u*len:len);
  }
}
void audio_showstation(const char* text){
  auto& r=netRadio::current;
  sanitizeAscii(r.station,sizeof(r.station),text);
}
void audio_showstreamtitle(const char* text){
  auto& r=netRadio::current;
  sanitizeAscii(r.title,sizeof(r.title),text);
}

namespace netRadio {
void run(void*){
  radioSingleOwnerBuild();
  uint32_t start=millis();
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(networkName.c_str(),networkKey.c_str());
  WiFi.setSleep(false);
  networkName=String();
  networkKey=String();
  join.finish(start);

  // One worker and one player for this boot. All exits from NET already
  // restart the chip. Never forcibly delete a task holding a socket or I2S.
  Audio* player=nullptr;
  Request cmd={};
  bool running=false, configured=false;
  uint32_t lastJoin=millis(), lastPoll=lastJoin-250, lastReport=0;
  uint32_t retryAt=0, backoff=1000, lastFailure=0;
  int volume=-1;
  RadioTone tone;
  for(;;){
    if(xQueueReceive(requests,&cmd,running ? 0 : pdMS_TO_TICKS(40))==pdTRUE){
      if(current.generation!=cmd.generation){
        if(running)stop(*player);
        running=false;
        clearStream();
        current.generation=cmd.generation;
        retryAt=millis()+SelectDelayMs;
        backoff=1000;
        publish();
      }
    }
    uint32_t now=millis();
    if(now-lastPoll>=250){
      lastPoll=now;
      bool online=WiFi.status()==WL_CONNECTED;
      if(online!=current.online){
        current.online=online;
        if(online){
          current.ip=WiFi.localIP();
          syncTime();
        }else{
          if(running)stop(*player);
          running=false;
          lastJoin=now;
          current.ip=0;
        }
      }
      current.rssi=online?WiFi.RSSI():0;
      if(!online && now-lastJoin>=JoinIntervalMs){
        lastJoin=now;
        WiFi.reconnect();
        reconnect.finish(now);
      }
    }
    if(now-lastReport>=100){
      publish();
      lastReport=now;
    }
    if(superseded()){vTaskDelay(1);continue;}
    if(!current.online || cmd.paused || !cmd.generation)continue;
    if(!running && (int32_t)(now-retryAt)<0)continue;

    if(!configured){
      start=millis();
      // Upstream allocates the output, DMA and input buffers in stages.
      // Avoid invoking its constructor when even the initial blocks won't fit.
      if(!player && ESP.getMaxAllocHeap()>=AUDIO_BUF_BYTES && ESP.getFreeHeap()>=65536){
        player=new(std::nothrow) Audio();
#if USE_BIGBUF
        if(player)player->setBufsize(AUDIO_BUF_BYTES,0);
#endif
      }
      configured=player && player->setPinout(I2S_BCLK,I2S_LRC,I2S_DOUT);
      current.audio.configured=configured;
      init.finish(start);
      if(!configured){
        Serial.printf("[net] init failed free=%u largest=%u\n",ESP.getFreeHeap(),ESP.getMaxAllocHeap());
        retryAt=millis()+10000;
        continue;
      }
#if USE_LONG_TIMEOUT
      player->setConnectionTimeout(3500,5000);
#endif
      Serial.printf("[net] ready free=%u largest=%u stack_min=%u\n",ESP.getFreeHeap(),
                    ESP.getMaxAllocHeap(),(unsigned)uxTaskGetStackHighWaterMark(nullptr));
    }
    if(volume!=cmd.volume){
      volume=cmd.volume;
      player->setVolume(volume);
      current.audio.volume=player->getVolume();
    }
    toneTicket=tone.update(*player,cmd.tone,running && current.pcm,now)?cmd.eqTicket:0;
    memcpy(current.audio.tone,tone.applied,sizeof(tone.applied));

    if(!running){
      if(superseded())continue;
      attemptStart=millis();
      const char* url=cmd.station<0 ? cmd.url : stations[cmd.station].url;
      running=player->connecttohost(url);
      connectTimer.finish(attemptStart);
    }else{
      start=millis();
      bool awaitingPCM=!current.pcm;
      player->loop();
      current.audio.rate=player->getSampleRate();
      pump.finish(start);
      running=player->isRunning();
      if(awaitingPCM && current.pcm && !superseded()){
        static uint32_t lastNotice=0;
        if(!lastNotice || millis()-lastNotice>=1500){
          lastNotice=millis();
          Serial.printf("[net] gen=%u station=%d first PCM=%lu ms free=%u stack_min=%u\n",
            (unsigned)current.generation,cmd.station+1,(unsigned long)(current.pcm-attemptStart),
            ESP.getFreeHeap(),(unsigned)uxTaskGetStackHighWaterMark(nullptr));
        }
      }
    }
    if(!running || radioCancelled()){
      stop(*player);
      running=false;
      publish();
      if(superseded())continue;
      now=millis();
      retryAt=now+backoff;
      if(!lastFailure || now-lastFailure>=3000){
        lastFailure=now;
        Serial.printf("[net] station=%d retry=%lu ms free=%u stack_min=%u\n",
          cmd.station+1,(unsigned long)backoff,ESP.getFreeHeap(),
          (unsigned)uxTaskGetStackHighWaterMark(nullptr));
      }
      backoff=min(backoff*2,30000U);
    }else{
      if(current.pcm && millis()-attemptStart>15000)backoff=1000;
      vTaskDelay(1);
    }
  }
}

// UI only. Never acquire a decoder lock or wait on a queue.
void sendRequest(bool change){
  if(!worker)return;
  if(change){
    ++generation;
    __atomic_store_n(&wanted,generation,__ATOMIC_RELEASE);
    streamTitle[0]=icyStation[0]=0;
    lastRadioPCM=0;
    audioActive=false;
    elapsedMs=0;
  }
  Request cmd={};
  cmd.generation=generation;
  cmd.station=customActive?-1:stationIdx;
  if(customActive)strlcpy(cmd.url,reqUrl,sizeof(cmd.url));
  cmd.volume=muted?0:levels::internet(uiVol);
  memcpy(cmd.tone,audibleEQ,sizeof(cmd.tone));
  cmd.eqTicket=eqRequest();
  cmd.paused=radioPaused;
  xQueueOverwrite(requests,&cmd);
  eqPending=false;
}

void begin(){
  wifiOk=false;
  wifiJoining=true;
  wifiBars=0;
  networkName=radioSSID();
  networkKey=radioPassword();
  requests=xQueueCreate(1,sizeof(Request));
  reports=xQueueCreate(1,sizeof(Report));
  lookup::replies=xQueueCreate(1,sizeof(lookup::Result));
  if(!requests || !reports || !lookup::replies ||
     xTaskCreatePinnedToCore(run,"NetAudio",StackBytes,nullptr,2,&worker,0)!=pdPASS){
    if(requests)vQueueDelete(requests);
    if(reports)vQueueDelete(reports);
    if(lookup::replies)vQueueDelete(lookup::replies);
    lookup::replies=nullptr;
    requests=reports=nullptr;
    worker=nullptr;
    wifiJoining=false;
    networkName=networkKey=String();
    Serial.printf("[net] worker allocation failed free=%u largest=%u\n",ESP.getFreeHeap(),ESP.getMaxAllocHeap());
    return;
  }
  sendRequest(true);
}

// Coalesce NVS writes while the encoder is moving. Flush before a mode reboot.
void saveStation(){
  if(stationDirty && prefs.putInt("st",stationIdx))stationDirty=false;
  stationChanged=millis();
}

void poll(){
  if(stationDirty && millis()-stationChanged>=800)saveStation();
  if(!worker)return;
  static uint32_t previous=0;
  if(previous)uiGap.finish(previous);
  previous=millis();
  if(eqPending)sendRequest(false);
  Report report;
  if(xQueueReceive(reports,&report,0)!=pdTRUE)return;
  observed=report.audio;
  wifiOk=report.online;
  wifiJoining=!wifiOk;
  cachedRSSI=report.rssi;
  cachedIP=report.ip;
  wifiBars=wifiOk?rssiToBars(cachedRSSI):0;
  if(report.generation!=generation)return;
  lastRadioPCM=report.pcm;
  if(strcmp(streamTitle,report.title))elapsedMs=0;
  strlcpy(streamTitle,report.title,sizeof(streamTitle));
  strlcpy(icyStation,report.station,sizeof(icyStation));
}
} // namespace netRadio

void playUrl(const char* url){
  if(fmMode || clockMode || btMode || !wifiOk){Serial.println("Connect WiFi first.");return;}
  if(strlen(url)>=502){Serial.println("URL too long");return;}
  strlcpy(reqUrl,url,sizeof(reqUrl));
  screen=SCR_PLAYER;
  radioPaused=false;
  customActive=true;
  netRadio::sendRequest(true);
}

void playStation(int idx){
  if(fmMode || btMode || clockMode)return;
  radioPaused=false;
  customActive=false;
  stationIdx=((idx%NUM_STATIONS)+NUM_STATIONS)%NUM_STATIONS;
  netRadio::sendRequest(true);
  netRadio::stationDirty=true;
  netRadio::stationChanged=millis();
  if(screen==SCR_STATIONS)stSel=stationIdx;
}
