#pragma once
#include "AudioDiagnostics.h"
// ===================== SERIAL COMMANDS =====================
const char* SCREEN_NAMES[] = {"home", "player", "menu", "stations", "settings", "info", "eq", "wifi settings", "wifi help"};

void setVolumeAbs(int v) {
  if(clockMode) return;
  uiVol = constrain(v, 0, 15);
  muted = false;
  applyVolume();


}

void handleCommand(String line) {
  if(fmScan::active()){if(line=="cancel")fmScan::cancel();return;}
  line.trim();
  if (line.length() == 0) return;
  String cl = line, arg = "";
  int sp = line.indexOf(' ');
  if (sp > 0) { cl = line.substring(0, sp); arg = line.substring(sp + 1); arg.trim(); }
  String urlArg = arg;
  cl.toLowerCase();
  arg.toLowerCase();

  if(dialogs::turn && (cl=="fm" || cl=="wifi" || cl=="bt" || cl=="clock" ||
      cl=="eq" || cl=="preset" || cl=="station" || cl=="stations" ||
      cl=="url" || cl.startsWith("http")))dialogs::closeDialog();
  if(cl=="fm"){selectSource(2);return;}
  if(cl=="+"||cl=="-"){changeVolume(cl=="+"?1:-1);return;}
  if(fmMode){
    if(cl=="s"||cl=="status"||cl=="r"||cl=="rds"){fmStatus();return;}
    if(cl=="u"||cl=="d"){fmSeek(cl=="u");return;}
    if(cl=="n"||cl=="p"){fmStep(cl=="n"?1:-1);return;}
    if(cl=="play"||cl=="pause"){muted=cl=="pause";applyVolume();return;}
    if(isDigit(line[0])){
      char* end=nullptr; double f=strtod(line.c_str(),&end);
      if(*end || !isfinite(f) || f<87.5 || f>108.0) Serial.println("Use MHz 87.5 to 108.0");
      else {fmTune(lround(f*10));fmStatus();}return;
    }
  }
  if (line.startsWith("http://") || line.startsWith("https://")) playUrl(line.c_str());
  else if (cl == "stations" || cl == "list") {
    for (int i = 0; i < NUM_STATIONS; i++) Serial.printf("%d. %s\n", i + 1, stations[i].name);
  }
  else if (cl == "eq") {
    int b,m,t; if(sscanf(arg.c_str(),"%d %d %d",&b,&m,&t)==3) {
      eqGain[0]=constrain(b,-6,6); eqGain[1]=constrain(m,-6,6); eqGain[2]=constrain(t,-6,6); publishEQ(); saveEQ();
    }
    eqSel=constrain(eqSel,0,eqRows()-1);
    Serial.printf("Global EQ: %s (%d %d %d dB)\n",activeEQName(),eqGain[0],eqGain[1],eqGain[2]);
  }
  else if (cl == "preset") {
    if (!arg.length()) {
      for(int p=0;p<EQ_COUNT;p++) Serial.printf("%c %s\n",p==activeEQ()?'*':' ',EQ_PRESETS[p]);
      Serial.printf("Active: %s\n",activeEQName());
    } else {
      int found=-1;
      for(int p=0;p<EQ_COUNT;p++) { String name=EQ_PRESETS[p]; name.toLowerCase(); if(name==arg) { found=p; break; } }
      if(found>=0) { presetEQ(found); eqSel=found; Serial.println(activeEQName()); }
      else Serial.println("Unknown preset; type preset to list names");
    }
  }
  else if (cl == "help") Serial.println("fm | MHz | r | rds | u/d | n/p | wifi | bt | stations | station N | vol 0-15 | url <direct stream URL> | paste URL | next | prev | play | pause | mute | clock | status | heap | heap on | heap off | audioinfo | test connect | test disconnect | cuegain 0-100 | eq B M T | preset [name]");
  else if (cl == "clock") toggleClock();
  else if (cl == "wifisetup") rebootSpecial(clockMode,true);
  else if (cl == "sleep") { int m=arg.toInt(); sleepDuration=(uint32_t)constrain(m,0,120)*60000UL; sleepStart=millis(); }
  else if (cl == "wifi") setModeTarget(false);
  else if (cl == "bt" || cl == "bluetooth") setModeTarget(true);
  else if (cl == "mode") switchMode();
  else if (cl == "vol") { if (arg.length()) setVolumeAbs(arg.toInt()); Serial.printf("VOL: %d\n", uiVol); }
  else if (cl == "next" || cl == "n") nextItem();
  else if (cl == "prev" || cl == "p") prevItem();
  else if (cl == "station" || cl == "st") {
    int n = arg.toInt();
    if (!btMode && n >= 1 && n <= NUM_STATIONS) playStation(n - 1);
  }
  else if (cl == "url") {
    if (urlArg.startsWith("http://") || urlArg.startsWith("https://")) playUrl(urlArg.c_str());
    else Serial.println("Use url http://... or https://...");
  }
  else if (cl == "play" || cl == "pause") {
    bool playing = btMode ? a2dp_sink.get_audio_state() == ESP_A2D_AUDIO_STATE_STARTED : !radioPaused;
    if ((cl == "play") != playing) togglePlay();
  }
  else if (cl == "mute") toggleMute();
  else if (cl == "sec") {
    Serial.println("Clock seconds disabled.");
  }
  else if(cl=="heap"){if(arg.length())heapMonitor=arg=="on";printHeapStats();}
  else if (cl == "status" || cl == "s") {
    Serial.printf("Mode:%s | Heap:%uKB | Muted:%d | Paused:%d\n",
                  clockMode ? "Clock" : btMode ? "BT" : "WiFi", (unsigned)(ESP.getFreeHeap() / 1024),
                  muted, btMode ? !audioActive : radioPaused);
  }
}

void serialPoll() {
  audioDiagnostics::poll();
  static String buf;
  static bool overflow = false;
  while (Serial.available() && !audioDiagnostics::pending[audioDiagnostics::offset]) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (overflow) Serial.println("Command too long; discarded.");
      else if (buf.length() && !audioDiagnostics::command(buf)) { if(dimmed)screen=clockMode?SCR_HOME:SCR_PLAYER; wake(); handleCommand(buf); }
      buf = ""; overflow = false;
    } else if (!overflow) {
      if (buf.length() < 520) buf += c; else overflow = true;
    }
  }
}

// ===================== SETUP / LOOP =====================
