#pragma once
const char* nowPlayingText() {
  static char buf[170];
  char raw[170];
  if (btMode) {
    const auto& track=radioBT::view.track;
    if (!radioBT::view.linked) snprintf(raw, sizeof(raw), "Bluetooth: %s", BT_NAME);
    else if (track.title[0]) snprintf(raw, sizeof(raw), "%s%s%s", track.artist, track.artist[0] ? " - " : "", track.title);
    else strlcpy(raw, "Bluetooth connected", sizeof(raw));
  } else {
    if (!wifiOk) strlcpy(raw, "No WiFi", sizeof(raw));
    else if (streamTitle[0]) snprintf(raw, sizeof(raw), "%s - %s", curStationName(), streamTitle);
    else strlcpy(raw, curStationName(), sizeof(raw));
  }
  sanitizeAscii(buf, sizeof(buf), raw);
  return buf;
}

void drawHome() {
  if(clockMode || dimmed){
    struct tm now;char b[20]="--:--";
    if(getNow(now))fmtClock(b,sizeof(b),now);
    u8g2.setFont(u8g2_font_profont17_mf);drawCentered(38,b);return;
  }
  if(fmMode){drawPlayer();return;}
  static MarqueeSlot homeSlot = {"", 0};
  struct tm t; bool ok = getNow(t);
  u8g2.setFont(u8g2_font_profont10_mf);
  if(!clockMode) drawSourceIcon();

  char vb[12];
  if (muted) strlcpy(vb, "MUTE", sizeof(vb)); else snprintf(vb, sizeof(vb), "VOL: %d", uiVol);
  if(!clockMode) u8g2.drawStr(128 - u8g2.getStrWidth(vb), 8, vb);

  char hh[4], mm[4], ss[4];
  if (ok) {
    int h = t.tm_hour;
    if (!set24h) { h %= 12; if (h == 0) h = 12; }
    snprintf(hh, sizeof(hh), set24h ? "%02d" : "%d", h);
    snprintf(mm, sizeof(mm), "%02d", t.tm_min);
    snprintf(ss, sizeof(ss), ":%02d", t.tm_sec);
  } else {
    strlcpy(hh, "--", sizeof(hh));
    strlcpy(mm, "--", sizeof(mm));
    strlcpy(ss, "", sizeof(ss));
  }

  // Single boxy numeric font family (ProFont) for Home & standby clock
  u8g2.setFont(showSeconds ? u8g2_font_profont17_mn : u8g2_font_profont22_mn);
  int wH = u8g2.getStrWidth(hh);
  int wC = u8g2.getStrWidth(":");
  int wM = u8g2.getStrWidth(mm);

  u8g2.setFont(u8g2_font_profont10_mf);
  int wS = (ok && showSeconds) ? u8g2.getStrWidth(ss) : 0;
  const char* ap = (!set24h && ok) ? (t.tm_hour < 12 ? "AM" : "PM") : "";
  int wAp = ap[0] ? (u8g2.getStrWidth(ap) + 3) : 0;

  u8g2.setFont(showSeconds ? u8g2_font_profont17_mn : u8g2_font_profont22_mn);
  int total = wH + wC + wM + wS + wAp;
  int x0 = max(0, (128 - total) / 2);
  int yClock = 29;

  u8g2.drawStr(x0, yClock, hh);
  u8g2.drawStr(x0 + wH, yClock, ":");
  u8g2.drawStr(x0 + wH + wC, yClock, mm);

  u8g2.setFont(u8g2_font_profont10_mf);
  int curX = x0 + wH + wC + wM;
  if (ok && showSeconds) { u8g2.drawStr(curX + 1, yClock - 3, ss); curX += wS + 1; }
  if (ap[0]) u8g2.drawStr(curX + 2, yClock - 3, ap);

  char db[28];
  if (ok && hasCalendarDate()) strftime(db, sizeof(db), "%a, %d %b %Y", &t); else strlcpy(db, "Time not synced", sizeof(db));
  drawCentered(40, db);

  if(clockMode) { drawCentered(62,"AUDIO OFF"); return; }
  if (btMode && audioActive) drawMiniViz(0, 44, 128, 9);

  if (btMode) drawMarqueeSlot(homeSlot, 0, 62, 128, nowPlayingText());
  else { char name[32]; sanitizeAscii(name, sizeof(name), curStationName());
    while (u8g2.getStrWidth(name) > 126) name[strlen(name)-1] = 0;
    drawCentered(62, name); }
}

// ===================== LISTS & INFO =====================
void drawHeader(const char* title,const char* hint=nullptr) {
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(2, 9, title);
  struct tm t; char cb[16];
  if(hint)u8g2.drawStr(126-u8g2.getStrWidth(hint),9,hint);
  else if (getNow(t)) { fmtClock(cb, sizeof(cb), t); u8g2.drawStr(126 - u8g2.getStrWidth(cb), 9, cb); }
  u8g2.drawHLine(0, 11, 128);
}

bool stationsFromMenu=false;
enum FmPage { FM_CONTEXT, FM_DELETE };
FmPage fmPage=FM_CONTEXT;
constexpr int FmActions=3;
int pendingDeleteFrequency=0;
int stationCount(){
  return fmMode ? fmStations::count+(fmPage==FM_CONTEXT?FmActions:0) : NUM_STATIONS;
}

void openStations(bool fromMenu){
  stationsFromMenu=fromMenu;
  fmPage=FM_CONTEXT;
  stSel=fmMode ? (fmStations::count ? FmActions+fmStations::nearest(fmFreq) : 0) : stationIdx;
  screen=SCR_STATIONS;
  if(fmMode && !fmStations::readable)dialogs::showError("Storage error");
}

void fmFrequencyText(char* buf,size_t size,int index,bool withName);
void deleteConfirmed(){
  const int i=fmStations::find(pendingDeleteFrequency);
  if(i<0 || i!=stSel || !fmStations::removeAt(i)){
    dialogs::showError("Delete failed");return;
  }
  stSel=min(i,max(0,int(fmStations::count)-1));
  char text[16];
  snprintf(text,sizeof(text),"%d.%d0 MHz",pendingDeleteFrequency/10,pendingDeleteFrequency%10);
  dialogs::showSuccess("Station deleted",text);
}

void saveCurrentStation(){
  if(!fmReady || fmTarget!=fmFreq){dialogs::showError("Save failed","FM unavailable");return;}
  const char* result=fmStations::saveCurrent(fmFreq,psLearner.stable(millis()));
  char text[20];
  if(!strcmp(result,"Already saved")){
    snprintf(text,sizeof(text),"Channel %d",fmStations::find(fmFreq)+1);
    dialogs::showInfo(result,text);
  }else if(!strcmp(result,"Saved")){
    snprintf(text,sizeof(text),"%d.%d0 MHz",fmFreq/10,fmFreq%10);
    dialogs::showSuccess("Station saved",text);
  }else if(!strcmp(result,"Station list full"))dialogs::showInfo(result);
  else dialogs::showError("Save failed");
}

void selectStation(){
  if(stSel<0 || stSel>=stationCount())return;
  if(!fmMode){
    if(customActive || radioPaused || stSel!=stationIdx)playStation(stSel);
    screen=SCR_PLAYER;
    return;
  }
  if(fmPage==FM_DELETE){
    char label[24];
    fmFrequencyText(label,sizeof(label),stSel,false);
    pendingDeleteFrequency=fmStations::entries[stSel].frequency;
    dialogs::showConfirm("Delete station?",label,fmStations::entries[stSel].name,deleteConfirmed);
    return;
  }
  if(stSel==0){
    dialogs::showConfirm("Start auto scan?","Replace scanned list","Keep manual stations",
                         [](){fmScan::begin();});
    return;
  }
  if(stSel==1){saveCurrentStation();return;}
  if(stSel==2){
    fmPage=FM_DELETE;
    stSel=fmStations::nearest(fmFreq);
    return;
  }
  fmTarget=fmStations::entries[stSel-FmActions].frequency;
  screen=SCR_PLAYER;
}

// Section headings occupy a display row, never a selection index.
void drawSectionHeading(const char* text,int y){
  int width=u8g2.getStrWidth(text), x=(128-width)/2;
  u8g2.drawStr(x,y+9,text);
  if(x>6){
    u8g2.drawHLine(2,y+5,x-5);
    u8g2.drawHLine(128-x+3,y+5,x-5);
  }
}

void fmFrequencyText(char* buf,size_t size,int index,bool withName){
  const auto& e=fmStations::entries[index];
  snprintf(buf,size,"%d. %d.%d0 MHz%s%s",index+1,e.frequency/10,e.frequency%10,
           withName && *e.name?" ":"",withName?e.name:"");
}

void drawList(const char* title, int count, int sel, void (*label)(int, char*, size_t),
              int sectionAt=-1,const char* section=nullptr,int stationStart=0) {
  if(section && sectionAt>=0 && sectionAt<count){
    if(sel>=sectionAt)++sel;
    ++count;
  }else sectionAt=-1;
  drawHeader(title,screen==SCR_STATIONS && fmMode && fmPage==FM_DELETE?"MENU Back":nullptr);
  const int rows = 4;
  int top = constrain(sel - 1, 0, max(0, count - rows));
  char buf[40];
  for (int r = 0; r < rows; r++) {
    int idx = top + r;
    if (idx >= count) break;
    int y = 14 + r * 12;
    if(idx==sectionAt){drawSectionHeading(section,y);continue;}
    int item=idx-(sectionAt>=0 && idx>sectionAt);
    label(item, buf, sizeof(buf));
    if (idx == sel) { u8g2.drawBox(0, y, 124, 11); u8g2.setDrawColor(0); }
    if (screen == SCR_STATIONS && item>=stationStart) {
      while (u8g2.getStrWidth(buf) > 108) buf[strlen(buf)-1] = 0;
      if (fmMode ? fmStations::entries[item-stationStart].frequency==fmFreq : !customActive && item==stationIdx)
        u8g2.drawTriangle(114, y+2, 114, y+8, 120, y+5);
    }
    u8g2.drawStr(3, y + 9, buf);
    u8g2.setDrawColor(1);
  }
  if (count > rows) {
    u8g2.drawVLine(126, 14, 48);
    int h = max(4, 48 * rows / count);
    int ty = 14 + (48 - h) * sel / (count - 1);
    u8g2.drawBox(125, ty, 3, h);
  }
}

int buildMenu(MenuId* ids) {
  int n = 0;
  if(!clockMode) ids[n++] = M_PLAYER;
  ids[n++] = M_FM; ids[n++] = M_WIFI_RADIO;
  ids[n++] = M_BT_MODE;
  if(!fmMode && !clockMode) ids[n++] = M_EQ;
  ids[n++] = M_SETTINGS;
  ids[n++] = M_STANDBY;
  ids[n++] = M_INFO;
  ids[n++] = M_CLOCK;
  ids[n++] = M_SETUP;
  return n;
}

void menuLabel(int idx, char* buf, size_t n) {
  MenuId ids[12]; buildMenu(ids);
  switch (ids[idx]) {
    case M_FM: snprintf(buf,n,"FM radio%s",fmMode?" *":"");break;
    case M_PLAYER:     strlcpy(buf, "Now playing", n); break;
    case M_WIFI_RADIO: snprintf(buf, n, "Internet radio%s", !fmMode && !btMode && !clockMode ? " *" : ""); break;
    case M_BT_MODE:    snprintf(buf, n, "Bluetooth%s", btMode ? " *" : ""); break;
    case M_EQ: strlcpy(buf, "Sound Presets", n); break;
    case M_SETTINGS:   strlcpy(buf, "Settings", n); break;
    case M_STANDBY:    strlcpy(buf, "Standby (dim clock)", n); break;
    case M_CLOCK: strlcpy(buf,"Clock mode",n); break;
    case M_SETUP: strlcpy(buf,"WiFi settings",n); break;
    case M_INFO:       strlcpy(buf, "Info", n); break;
  }
}

void stationLabel(int idx, char* buf, size_t n) {
  if(!fmMode){strlcpy(buf,stations[idx].name,n);return;}
  if(fmPage==FM_CONTEXT){
    static const char* const actions[]={"Auto Scan","Save Current","Delete Station"};
    if(idx<FmActions){strlcpy(buf,actions[idx],n);return;}
    idx-=FmActions;
  }
  fmFrequencyText(buf,n,idx,true);
}

#define SETTINGS_ROWS 7
void settingLabel(int idx, char* buf, size_t n) {
  switch (idx) {
    case 0: snprintf(buf, n, "Backlight %d", setBright); break;
    case 1: snprintf(buf, n, "Dim level %d", setDim); break;
    case 2: snprintf(buf, n, "Standby %s", STANDBY_NAMES[setStandbyIdx]); break;
    case 3: snprintf(buf, n, "Clock %s", set24h ? "24 h" : "12 h"); break;
    case 4: strlcpy(buf,"Set date / time",n);break;
    case 5: snprintf(buf,n,"Bluetooth sounds %s",btSounds?"On":"Off");break;
    default: strlcpy(buf, "< Back", n); break;
  }
}

void drawInfo() {
  drawHeader("Info");
  char b[40];
  snprintf(b, sizeof(b), "Mode: %s", fmMode?"FM":clockMode?"Clock":btMode ? "Bluetooth" : "WiFi radio");
  u8g2.drawStr(2, 21, b);
  if(fmMode) snprintf(b,sizeof(b),"%.1f MHz  RSSI %d",fmFreq/10.0,fmRSSI);
  else if (btMode) snprintf(b, sizeof(b), "Name: %s", BT_NAME);
  else if (wifiOk) snprintf(b, sizeof(b), "IP %s", (netRadio::worker ? IPAddress(netRadio::cachedIP) : WiFi.localIP()).toString().c_str());
  else snprintf(b, sizeof(b), "WiFi: not connected");
  u8g2.drawStr(2, 31, b);
  if (!btMode && wifiOk) snprintf(b, sizeof(b), "Signal %d dBm", netRadio::worker ? netRadio::cachedRSSI : WiFi.RSSI());
  else snprintf(b, sizeof(b), "Time: %s", hasCalendarDate() ? "valid" : "offline");
  u8g2.drawStr(2, 41, b);
  snprintf(b, sizeof(b), "Heap %u KB", (unsigned)(ESP.getFreeHeap() / 1024));
  u8g2.drawStr(2, 51, b);
  snprintf(b, sizeof(b), "Up %lu min", (unsigned long)(millis() / 60000));
  u8g2.drawStr(2, 61, b);
}

void eqLabel(int idx, char* buf, size_t n) {
  if(idx==EQ_COUNT) { strlcpy(buf,"< Back",n); return; }
  if(idx==EQ_COUNT+1) { strlcpy(buf,"* Custom (serial)",n); return; }
  snprintf(buf,n,"%c %s",idx==activeEQ()?'*':' ',EQ_PRESETS[idx]);
}
int eqRows() { return EQ_COUNT+1+(activeEQ()<0 ? 1 : 0); }
void drawEQ() { drawList("Presets",eqRows(),eqSel,eqLabel); }
int wifiSel=0;
void wifiLabel(int idx, char* buf, size_t n) {
  const char* labels[]={"Connect new WiFi", "Setup help", "Reset WiFi", "< Back"};
  strlcpy(buf,labels[idx],n);
}
void drawWifiHelp() {
  drawHeader("WiFi help");
  drawCentered(22,WIFI_AP_NAME);
  drawCentered(34,"Scan QR or use key");
  drawCentered(46,"192.168.4.1");
  drawCentered(60,"Press to return");
}
#include "Settings.h"
void render() {
  u8g2.clearBuffer();
  switch (screen) {
    case SCR_HOME:     drawHome(); break;
    case SCR_PLAYER:   drawPlayer(); break;
    case SCR_MENU: {
      MenuId ids[12]; int n = buildMenu(ids);
      drawMainMenu(n);
      break;
    }
    case SCR_STATIONS:
      if(!fmMode)drawList("Stations",NUM_STATIONS,stSel,stationLabel);
      else if(fmPage==FM_DELETE){
        drawList("Delete Station",stationCount(),stSel,stationLabel);
        if(!fmStations::count){drawCentered(32,"No saved stations");drawCentered(47,"MENU Back");}
      }else drawList("FM STATIONS",stationCount(),stSel,stationLabel,
                     FmActions,"Saved Stations",FmActions);
      break;

    case SCR_SETTINGS: drawList("Settings", SETTINGS_ROWS, setSel, settingLabel); break;
    case SCR_INFO:     drawInfo(); break;
    case SCR_EQ: drawEQ(); break;
    case SCR_WIFI_SETTINGS: drawList("WiFi settings",4,wifiSel,wifiLabel); break;
    case SCR_WIFI_HELP: drawWifiHelp(); break;

  }
  if(btMode)radioBT::overlay();
  dialogs::render();
  // Avoid SPI transfers when the radio screen has not changed.
  static uint8_t previous[1024];
  static bool valid = false;
  if (btMode || !valid || memcmp(previous, u8g2.getBufferPtr(), sizeof(previous)) != 0) {
    u8g2.sendBuffer();
    memcpy(previous, u8g2.getBufferPtr(), sizeof(previous));
    valid = true;
  }
}

// ===================== UI LOGIC =====================
void enterStandby(bool toHome) {

  if (toHome) screen = SCR_HOME;
  dimmed = true;
  setBacklight(setDim);
}

void wake() {
  if (dimmed) { dimmed = false; setBacklight(setBright); }
  lastInput = millis();
}

void handleRotate(int d) {
  if(dialogs::state.active()){
    if(dialogs::turn)dialogs::turn(d);
    else dialogs::state.rotate(d);
    return;
  }
  if(fmScan::active())return;
  switch (screen) {
    case SCR_HOME:
    case SCR_PLAYER:
      if(clockMode)break;
      if(fmMode)fmStep(d);
      else if(btMode){
        static uint32_t lastSkip=0;
        static bool sent=false;
        const uint32_t now=millis();
        if(d && radioBT::view.linked && (!sent || now-lastSkip>=350)){
          sent=true; lastSkip=now;
          if(d>0)nextItem();else prevItem();
        }
      }
      else playStation(stationIdx+d);
      break;
    case SCR_MENU: {
      MenuId ids[12]; int n = buildMenu(ids);
      menuSel = constrain(menuSel + d, 0, n - 1);
      break;
    }
    case SCR_EQ:
      eqSel=constrain(eqSel+d,0,eqRows()-1);
      break;
    case SCR_WIFI_SETTINGS: wifiSel=constrain(wifiSel+d,0,3); break;
    case SCR_STATIONS:
      if(stationCount())stSel=constrain(stSel+d,0,stationCount()-1);
      break;
    case SCR_SETTINGS:
      setSel=constrain(setSel+d,0,SETTINGS_ROWS-1);break;
    default: break;
  }
}

void onSelect() {
  switch (screen) {
    case SCR_HOME:
    case SCR_PLAYER: menuSel = 0; screen = SCR_MENU; break;
    case SCR_MENU: {
      MenuId ids[12]; buildMenu(ids);
      switch (ids[menuSel]) {
        case M_PLAYER:     screen = SCR_PLAYER; break;
        case M_FM: selectSource(2);break;
        case M_WIFI_RADIO:
          if (!clockMode && !fmMode && !btMode) {
            openStations(true);
          } else {
            setModeTarget(false);
          }
          break;
        case M_BT_MODE:    setModeTarget(true); break;
        case M_EQ: eqSel=activeEQ()<0 ? EQ_COUNT+1 : activeEQ(); screen=SCR_EQ; break;
        case M_SETTINGS:   setSel = 0; screen = SCR_SETTINGS; break;
        case M_STANDBY:    enterStandby(true); break;
        case M_CLOCK: if(!clockMode) rebootSpecial(true); else screen=SCR_HOME; break;
        case M_SETUP: wifiSel=0; screen=SCR_WIFI_SETTINGS; break;
        case M_INFO:       screen = SCR_INFO; break;
      }
      break;
    }
    case SCR_STATIONS: selectStation();break;
    case SCR_SETTINGS:
      if(setSel==SETTINGS_ROWS-1)screen=SCR_MENU;
      else settings::begin(setSel);
      break;
    case SCR_EQ:
      if(eqSel==EQ_COUNT) screen=SCR_MENU;
      else if(eqSel<EQ_COUNT) settings::begin(settings::Preset);
      break;
    case SCR_WIFI_SETTINGS:

      if(wifiSel==0) rebootSpecial(clockMode,true);
      else if(wifiSel==1) screen=SCR_WIFI_HELP;
      else if(wifiSel==2) dialogs::showConfirm("Reset WiFi?","Forget saved network","and open setup?",settings::resetWifi);
      else screen=SCR_MENU;
      break;
    case SCR_WIFI_HELP: screen=SCR_WIFI_SETTINGS; break;
    case SCR_INFO: screen = SCR_MENU; break;
  }
}

void onBack() {
  switch (screen) {
    case SCR_PLAYER:   menuSel = 0; screen = SCR_MENU; break;
    case SCR_MENU:     screen = SCR_HOME; break;
    case SCR_STATIONS:
      if(fmMode && fmPage==FM_DELETE){fmPage=FM_CONTEXT;stSel=2;}
      else screen=stationsFromMenu ? SCR_MENU : SCR_PLAYER;
      break;
    case SCR_SETTINGS:
      screen=SCR_MENU;break;
    case SCR_EQ: screen=SCR_MENU; break;
    case SCR_WIFI_SETTINGS: screen=SCR_MENU; break;
    case SCR_WIFI_HELP: screen=SCR_WIFI_SETTINGS; break;
    case SCR_INFO:     screen = SCR_MENU; break;
    default: break;
  }
}

void handleEvent(Ev e) {
  if(dialogs::handle(e))return;
  if(fmScan::active()){
    if(e==EV_MENU || e==EV_MENU_LONG || e==EV_ENC_LONG)fmScan::cancel();
    return;
  }

  if (e == EV_MENU_LONG) { wake(); toggleClock(); return; }
  if(clockMode && e==EV_ENC_LONG){screen=SCR_HOME;return;}
  if(dimmed){wake();screen=clockMode?SCR_HOME:SCR_PLAYER;return;}
  switch (e) {
    case EV_ENC_SHORT:
      onSelect();
      break;
    case EV_ENC_LONG:
      if(!clockMode && !btMode && screen==SCR_PLAYER){openStations(false);break;}
      if(screen==SCR_STATIONS){screen=SCR_PLAYER;break;}
      if (!clockMode)screen=SCR_PLAYER;
      break;
    case EV_MENU:
      if (screen == SCR_HOME || screen == SCR_PLAYER) { menuSel = 0; screen = SCR_MENU; }
      else if (screen == SCR_MENU) screen = clockMode ? SCR_HOME : SCR_PLAYER;
      else onBack();
      break;
    case EV_SEEK_UP: case EV_SEEK_DOWN:
      if(fmMode && screen==SCR_PLAYER)fmSeek(e==EV_SEEK_UP);
      break;
    case EV_PREV: case EV_NEXT:
      if(fmMode && screen==SCR_PLAYER)fmPreset(e==EV_NEXT);
      else if(e==EV_NEXT)nextItem();
      else prevItem();
      break;
    case EV_PLAY: togglePlay(); break;
    case EV_PLAY_LONG: toggleMute(); break;
    default: break;
  }
}
