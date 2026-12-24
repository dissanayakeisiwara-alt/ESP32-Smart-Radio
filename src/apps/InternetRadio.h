#pragma once
// ESP32-audioI2S 3.0.12 calls this hook for decoded audio before I2S output.
// Keep samples untouched and acknowledge playback without doing FFT work.
void audio_process_i2s(int16_t*, uint16_t len, uint8_t, uint8_t, bool* continueI2S) {
  *continueI2S = true;
  if (len) lastRadioPCM = millis(); // No PCM copying or FFT in radio mode.
}


// ===================== AUDIO LIBRARY CALLBACKS =====================
#define VERBOSE_AUDIO_LOG 0
void audio_info(const char* info) {
#if VERBOSE_AUDIO_LOG
  Serial.print("audio_info: "); Serial.println(info);
#else
  static uint32_t lastPrint = 0;
  if ((strstr(info, "slow") || strstr(info, "rror") || strstr(info, "ailed") || strstr(info, "lost"))
      && millis() - lastPrint > 2500) {
    lastPrint = millis();
    Serial.print("audio: "); Serial.println(info);
  }
#endif
}

void audio_showstation(const char* s) {
  sanitizeAscii(icyStation, sizeof(icyStation), s);
}

void audio_showstreamtitle(const char* s) {
  char clean[96];
  sanitizeAscii(clean, sizeof(clean), s);
  if (strcmp(clean, streamTitle) != 0) elapsedMs = 0;
  strlcpy(streamTitle, clean, sizeof(streamTitle));
}


// ===================== AUDIO CONTROL =====================
void serviceAudio() {
  if (!audio || btMode) return;
  if (radioStopPending) { radioStopPending = false; audio->stopSong(); }
  if (radioPaused) return;

  if (eqPending) { eqPending = false; audio->setTone(eqGain[0], eqGain[1], eqGain[2]); }

  if (reqVolume >= 0) {
    int v = reqVolume;
    reqVolume = -1;
    audio->setVolume(v);
  }

  if (reqUrlFlag) {
    reqUrlFlag = false;
    reqStation = -1;
    streamTitle[0] = 0;
    icyStation[0] = 0;
    elapsedMs = 0;
    Serial.printf("Connecting URL: %s (free heap %u KB)\n",
                  reqUrl, (unsigned)(ESP.getFreeHeap() / 1024));
    audio->connecttohost(reqUrl);
  } else if (reqStation >= 0) {
    int s = reqStation;
    reqStation = -1;
    if (s >= 0 && s < NUM_STATIONS) {
      streamTitle[0] = 0;
      icyStation[0] = 0;
      elapsedMs = 0; lastRadioPCM = 0;
      Serial.printf("Connecting station [%d] %s: %s (free heap %u KB)\n",
                    s + 1, stations[s].name, stations[s].url,
                    (unsigned)(ESP.getFreeHeap() / 1024));
      audio->connecttohost(stations[s].url);
    }
  }

  // This must be called very frequently, just as in the isolated test sketch.
  audio->loop();
}


void startStream() {
  if (!audio) {
    Serial.println("Before audio initialization:"); printHeapStats();
    audio = new Audio();
#if USE_BIGBUF
    audio->setBufsize(AUDIO_BUF_BYTES, 0);
#endif
    audio->setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
    audio->setVolume(muted ? 0 : (uiVol * 21 + 7) / 15);
    audio->setTone(eqGain[0], eqGain[1], eqGain[2]);
#if USE_LONG_TIMEOUT
    audio->setConnectionTimeout(8000, 15000);
#endif
  }
  // No dedicated audio task. The main loop services audio like the
  // standalone diagnostic sketch, avoiding a separate 16 KB task stack.
  reqStation = stationIdx;
  streamStarted = true;
  Serial.println("After audio initialization (before stream connection):"); printHeapStats();
}


void playUrl(const char* url) {
  if (fmMode || clockMode || btMode || !wifiOk) { Serial.println("Switch to WiFi radio and connect WiFi first."); return; }
  if (strlen(url) >= sizeof(reqUrl)) { Serial.println("URL too long"); return; }
  strlcpy(reqUrl, url, sizeof(reqUrl));
  screen = SCR_PLAYER;
  radioPaused = false;
  customActive = true;
  streamTitle[0] = 0;
  if (!streamStarted && wifiOk) startStream();
  reqUrlFlag = true;
}

void playStation(int idx) {
  if(fmMode || btMode)return;
  if(clockMode) return;
  radioPaused = false;
  customActive = false;
  reqUrlFlag = false;
  stationIdx = ((idx % NUM_STATIONS) + NUM_STATIONS) % NUM_STATIONS;
  prefs.putInt("st", stationIdx);
  if (screen == SCR_STATIONS) stSel = stationIdx;
  streamTitle[0] = 0;
  if (streamStarted) reqStation = stationIdx;
  else if (wifiOk) startStream();
}
