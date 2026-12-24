#pragma once
void trackClockTick() {
  static uint32_t lastPos = 0, lastMove = 0, lastT = 0;
  uint32_t now = millis();
  uint32_t pos = vizPos;
  if (pos != lastPos) { lastPos = pos; lastMove = now; }
  audioActive = btMode ? (a2dp_sink.is_connected() && a2dp_sink.get_audio_state() == ESP_A2D_AUDIO_STATE_STARTED && now - lastMove < 500) : (!radioPaused && lastRadioPCM != 0 && now - lastRadioPCM < 1500);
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
  if(fmReady || audio || v9SinkReady)applyVolume();
}


void applyVolume() {
  int v = muted ? 0 : uiVol;
  if(clockMode)return;
  if(fmMode){if(fmReady){tuner.setVolume(v);tuner.setMute(v==0);}return;}
  if (btMode) a2dp_sink.set_volume((v * 127+7) / 15);
  else        reqVolume = (v * 21 + 7) / 15;
}

// Diagnostic only: no audio buffer or playback changes.
void printHeapStats() {
  Serial.printf("HEAP free=%u largest=%u minimum=%u bytes | RSSI=%d dBm | PCM age=%lu ms\n",
    (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
    (unsigned)ESP.getMinFreeHeap(), wifiOk && !btMode ? (int)WiFi.RSSI() : 0,
    (unsigned long)(lastRadioPCM ? millis()-lastRadioPCM : 0));
}
bool heapMonitor = false;


void nextItem() { if(fmMode){fmSeek(true);return;} if(clockMode) return; if (btMode) a2dp_sink.next();     else playStation(stationIdx + 1); }
void prevItem() { if(fmMode){fmSeek(false);return;} if(clockMode) return; if (btMode) a2dp_sink.previous(); else playStation(stationIdx - 1); }

void togglePlay() {
  if(fmMode){muted=!muted;applyVolume();return;}
  if(clockMode) return;
  if (btMode) {
    if (a2dp_sink.get_audio_state() == ESP_A2D_AUDIO_STATE_STARTED) a2dp_sink.pause();
    else a2dp_sink.play();
  } else {
    radioPaused = !radioPaused;
    if (radioPaused) {
      reqStation = -1; reqUrlFlag = false; radioStopPending = true;
      lastRadioPCM = 0; audioActive = false;
    } else {
      if (!streamStarted && wifiOk) startStream();
      if (customActive) reqUrlFlag = true; else reqStation = stationIdx;
    }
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
  if(timeValid())savedEpoch=time(nullptr);
  if(fmReady){fmSave();tuner.setMute(true);}
  digitalWrite(FM_RST,LOW);
  if(audio)audio->stopSong();
  if(btMode){a2dp_sink.set_volume(0);a2dp_sink.pause();}
  saveSettings();
}
void selectSource(int id){
  if(!clockMode && id==(fmMode?2:btMode?1:0)){screen=SCR_PLAYER;return;}
  stopSource();
  prefs.putBool("clock",false);prefs.putUChar("source",id);
  showMsg("Switching to",id==2?"FM radio":id==1?"Bluetooth":"Internet radio");
  delay(180); ESP.restart();
}
void setModeTarget(bool bt){selectSource(bt?1:0);}
void switchMode(){selectSource(fmMode?0:btMode?2:1);}
void rebootSpecial(bool clock,bool portal=false){
  stopSource();prefs.putBool("clock",clock);prefs.putBool("portal",portal);
  ESP.restart();
}
void toggleClock(){rebootSpecial(!clockMode);}
