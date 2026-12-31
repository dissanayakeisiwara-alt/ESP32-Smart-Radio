#pragma once
void trackClockTick() {
  if(btMode){radioBT::poll();return;}
  static uint32_t lastT=0;
  uint32_t now=millis();
  audioActive=!radioPaused && lastRadioPCM && now-lastRadioPCM<1500;
  if (lastT && audioActive) elapsedMs += now - lastT;
  lastT = now;
}


// A10K wiper on GPIO34. Linear ADC mapping with smoothing and hysteresis, no taper correction.
void pollPot(){
  static int filtered=-1, last=-1;
  static uint32_t tick=0;
  if(clockMode || (last>=0 && millis()-tick<25))return;
  tick=millis();
  int sample=0;for(int i=0;i<8;i++)sample+=analogRead(VOL_PIN);
  sample/=8;
  filtered=filtered<0?sample:(3*filtered+sample)/4;
  int level=(filtered*15+2047)/4095;
  if(last>=0 && (level==last || abs(filtered-last*273)<168))return;
  if(last>=0){lastInput=millis();if(dimmed){dimmed=false;setBacklight(setBright);screen=SCR_PLAYER;}}
  last=uiVol=level;
  if(fmReady || netRadio::worker || v9SinkReady)applyVolume();
}


void applyVolume() {
  int v = muted ? 0 : uiVol;
  if(clockMode)return;
  if(fmMode){if(fmReady && !fmScan::active()){tuner.setVolume(v);tuner.setMute(v==0);}return;}
  if(btMode){
    radioBT::output.gain(btSounds,muted,uiVol);
    a2dp_sink.set_volume(levels::bluetooth(v));
  }
  else netRadio::sendRequest(false);
}

// Diagnostic only: no audio buffer or playback changes.
void printHeapStats() {
  if(btMode)Serial.printf("BT queue overruns: %u\n",radioBT::output.overruns.load());
  Serial.printf("HEAP free=%u largest=%u minimum=%u bytes | RSSI=%d dBm | PCM age=%lu ms\n",
    (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
    (unsigned)ESP.getMinFreeHeap(), netRadio::worker ? netRadio::cachedRSSI : (wifiOk && !btMode ? (int)WiFi.RSSI() : 0),
    (unsigned long)(lastRadioPCM ? millis()-lastRadioPCM : 0));
  if(netRadio::worker)Serial.printf("[net] gen=%u stack_min=%u UI_stack_min=%u bytes\n",
    (unsigned)netRadio::generation,(unsigned)uxTaskGetStackHighWaterMark(netRadio::worker),
    (unsigned)uxTaskGetStackHighWaterMark(nullptr));
}
bool heapMonitor = false;


void nextItem() { if(fmMode){fmSeek(true);return;} if(clockMode) return; if (btMode) radioBT::skip(true);     else playStation(stationIdx + 1); }
void prevItem() { if(fmMode){fmSeek(false);return;} if(clockMode) return; if (btMode) radioBT::skip(false); else playStation(stationIdx - 1); }

void togglePlay() {
  if(fmMode){muted=!muted;applyVolume();return;}
  if(clockMode) return;
  if (btMode) {
    if (a2dp_sink.get_audio_state() == ESP_A2D_AUDIO_STATE_STARTED) radioBT::pause();
    else a2dp_sink.play();
  } else {
    radioPaused = !radioPaused;
    netRadio::sendRequest(true);
  }
}

void toggleMute() { if (!clockMode) { muted = !muted; applyVolume(); } }

void changeVolume(int d) {
  if(clockMode) return;
  uiVol = constrain(uiVol + d, 0, 15);
  if (d != 0) muted = false;
  applyVolume();


}

void stopSource(){
  if(btMode)radioBT::output.stop();
  dialogs::closeDialog();
  if(timeValid())savedEpoch=time(nullptr);
  if(fmReady){fmSave();tuner.setMute(true);}
  digitalWrite(FM_RST,LOW);
  if(netRadio::worker){radioPaused=true;netRadio::sendRequest(true);}
  if(netRadio::stationDirty)netRadio::saveStation();
  if(btMode){a2dp_sink.set_volume(0);a2dp_sink.pause();}

}
void startDigitalSource(bool fromFM);
void selectSource(int id){
  if(!clockMode && id==(fmMode?2:btMode?1:0)){screen=SCR_PLAYER;return;}
  stopSource();
  prefs.putBool("clock",false);prefs.putUChar("source",id);
  // Only FM has neither an I2S owner nor an active network stack.
  if(fmMode && !clockMode && (id==1 || (id==0 && radioSSID().length()))){
    fmReady=fmMode=false;
    btMode=(id==1);
    elapsedMs=0;
    audioActive=false;
    startDigitalSource(true);
    return;
  }
  ESP.restart();
}
void setModeTarget(bool bt){selectSource(bt?1:0);}
void switchMode(){selectSource(fmMode?0:btMode?2:1);}
void rebootSpecial(bool clock,bool portal=false){
  stopSource();prefs.putBool("clock",clock);prefs.putBool("portal",portal);
  ESP.restart();
}
void toggleClock(){rebootSpecial(!clockMode);}
