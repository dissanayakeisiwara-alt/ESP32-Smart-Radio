#pragma once

// The main loop drains short chunks as UART space becomes available.
// No formatting, serial output or playback waits in Bluetooth callbacks.
namespace audioDiagnostics {
char pending[640]={};
size_t offset=0;
void poll(){
  if(!pending[offset]){
    offset=0;
    if(!radioBT::output.diagnostic(pending,sizeof(pending)))return;
  }
  int space=Serial.availableForWrite();
  if(space>0)offset+=Serial.write((const uint8_t*)pending+offset,
                                min(size_t(space),strlen(pending+offset)));
}

void info(){
  auto& out=radioBT::output;
  const auto& net=netRadio::observed;
  bool internet=!btMode && !fmMode && !clockMode;
  int v=muted?0:uiVol;
  const int8_t* eq=internet?net.tone:audibleEQ;
  int boost=0;
  for(int i=0;i<3;i++){
    if(btMode)boost+=max(0,int(eq[i]));
    else if(internet)boost=max(boost,int(eq[i]));
  }
  float preamp=powf(10.0f,-boost/20.0f);
  float volumeGain=btMode?a2dp_sink.musicGain():
    internet && net.volume>=0?net.volume*net.volume/441.0f:0.0f;
  int pct=out.percent.load();
  bool ready=btMode && out.activeRate.load();
  const char* driver=btMode?(ready?"BT ready":"BT unavailable or fallback"):
    internet?(net.configured?"radio configured":"radio pending"):"off";
  snprintf(pending,sizeof(pending),
    "[audio] mode=%s UI=%d effective=%d/15 muted=%d sounds=%s heap=%u\n"
    "BT target=%d/127 actual=%d linked=%d streaming=%d radio target=%d/21 actual=%d (-1 inactive)\n"
    "I2S=%s rate=%u Hz PCM=16-bit stereo errors=%u overruns=%u lostLogs=%u\n"
    "EQ=%d,%d,%d dB preamp=%.4f volumeGain=%.4f musicGain=%.4f cueGain=%.4f trim=%d%%\n"
    "Peaks since audioinfo: BT input=%u BT music=%u radio music=%u\n",
    btMode?"Bluetooth":fmMode?"FM":clockMode?"Clock":"Internet",uiVol,v,muted,
    btSounds?"on":"off",ESP.getFreeHeap(),levels::bluetooth(v),btMode?a2dp_sink.get_volume():-1,
    radioBT::view.linked,radioBT::view.streaming,levels::internet(v),internet?net.volume:-1,
    driver,btMode?out.activeRate.load():internet?net.rate:0u,
    out.errors.load(),out.overruns.load(),out.lostLogs.load(),
    eq[0],eq[1],eq[2],preamp,volumeGain,volumeGain*preamp,
    ready && btSounds?v*pct/1500.0f:0.0f,pct,levels::btInput.take(),levels::btMusic.take(),levels::radioMusic.take());
  offset=0;
}

bool command(String& line){
  line.trim();
  if(line.equalsIgnoreCase("audioinfo")){info();return true;}
  bool up=line.equalsIgnoreCase("test connect");
  if(up || line.equalsIgnoreCase("test disconnect")){
    if(!btMode){
      snprintf(pending,sizeof(pending),"[cue] %s requested, suppressed: select Bluetooth mode\n",
               up?"connect":"disconnect");
      offset=0;
    }else{
      radioBT::output.gain(btSounds,muted,uiVol);
      radioBT::Locked lock;
      radioBT::output.request(up);
    }
    return true;
  }
  if(line.startsWith("cuegain ")){
    char* end=nullptr;
    long pct=strtol(line.c_str()+8,&end,10);
    if(*end || pct<0 || pct>100)snprintf(pending,sizeof(pending),"Use cuegain 0-100\n");
    else{
      radioBT::output.percent=int(pct);
      snprintf(pending,sizeof(pending),"[cue] trim=%ld%% until reboot\n",pct);
    }
    offset=0;
    return true;
  }
  return false;
}
}
