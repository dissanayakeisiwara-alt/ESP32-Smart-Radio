#pragma once
// Shared by the ESP32 firmware and the desktop preview.
void drawCentered(int y, const char* s) {
  u8g2.drawStr((128 - u8g2.getStrWidth(s)) / 2, y, s);
}

// Scrolls once per cycle, rests stationary at offset 0 for restMs (default 60s), then repeats.
void drawMarqueeSlot(MarqueeSlot &slot, int x, int y, int w, const char* s,
                     uint32_t restMs = 60000UL, uint32_t msPerPx = 35UL) {
  char clean[96];
  sanitizeAscii(clean, sizeof(clean), s);

  if (strcmp(clean, slot.lastText) != 0) {
    strlcpy(slot.lastText, clean, sizeof(slot.lastText));
    slot.cycleStart = millis();
  }

  int tw = u8g2.getStrWidth(clean);
  u8g2.setClipWindow(x, y - 9, x + w, y + 3);

  if (tw <= w || w <= 4) {
    u8g2.drawStr(x, y, clean);
    u8g2.setMaxClipWindow();
    return;
  }

  const int gap = 24;
  uint32_t travelPx = (uint32_t)(tw + gap);
  uint32_t scrollMs = travelPx * msPerPx;
  uint32_t totalMs  = restMs + scrollMs;
  uint32_t elapsed  = (millis() - slot.cycleStart) % totalMs;

  int off = 0;
  if (elapsed >= restMs) {
    off = (int)(((uint64_t)(elapsed - restMs) * travelPx) / scrollMs);
  }

  u8g2.drawStr(x - off, y, clean);
  if (off > 0) {
    u8g2.drawStr(x - off + tw + gap, y, clean);
  }

  u8g2.setMaxClipWindow();
}


void drawWifiIcon(int x, int y, int bars) {
  for (int i = 0; i < 4; i++) {
    int h = 2 + 2 * i, bx = x + i * 3;
    if (i < bars) u8g2.drawBox(bx, y + 8 - h, 2, h);
    else          u8g2.drawHLine(bx, y + 7, 2);
  }
}

void drawBtIcon(int x, int y) {
  u8g2.drawVLine(x + 3, y, 10);
  u8g2.drawLine(x + 3, y,     x + 6, y + 3);
  u8g2.drawLine(x + 6, y + 3, x,     y + 6);
  u8g2.drawLine(x + 3, y + 9, x + 6, y + 6);
  u8g2.drawLine(x + 6, y + 6, x,     y + 3);
}

void drawPlayGlyph(int x, int y, bool playing) {
  if (playing) u8g2.drawTriangle(x, y, x, y + 7, x + 5, y + 3);
  else { u8g2.drawBox(x, y, 2, 8); u8g2.drawBox(x + 4, y, 2, 8); }
}

void drawSourceIcon() {
  if (btMode) { if (a2dp_sink.is_connected() || ((millis() / 500) % 2)) drawBtIcon(0, 0); }
  else drawWifiIcon(0, 1, wifiOk ? wifiBars : 0);
}

// ===================== VISUALIZER (Bars only) =====================
#define VIZ_TOP 11
#define VIZ_BOT 40

void drawBars(int baseY, int maxH, bool withPeaks) {
  for (int b = 0; b < BANDS; b++) {
    int x = b * 8;
    int h = (int)(vizBars[b] * maxH);
    if (h > 0) u8g2.drawBox(x, baseY - h + 1, 6, h);
    if (withPeaks) {
      int py = baseY - (int)(vizPeaks[b] * maxH);
      if (py < VIZ_TOP) py = VIZ_TOP;
      u8g2.drawHLine(x, py, 6);
    }
  }
}

void drawViz() { drawBars(VIZ_BOT, VIZ_BOT - VIZ_TOP, true); }

void drawMiniViz(int x, int y, int w, int h) {
  int bars = 16;
  int step = max(1, w / bars);
  for (int i = 0; i < bars; i++) {
    int bh = max(1, (int)(vizBars[i] * h));
    u8g2.drawBox(x + i * step, y + h - bh, max(2, step - 2), bh);
  }
}

// ===================== NOW PLAYING & HOME =====================
void drawStatusBar() {
  if(fmMode){
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawStr(0,8,"FM");
    for(int i=0;i<4;i++) if(fmRSSI>=6+i*8)u8g2.drawBox(12+3*i,7-2*i,2,2+2*i);
  } else {
    drawSourceIcon();
    drawPlayGlyph(15, 1, audioActive);
  }

  // Unified boxy font for top-right volume and top-middle clock
  u8g2.setFont(u8g2_font_profont10_mf);
  char vb[12];
  if (muted) strlcpy(vb, "MUTE", sizeof(vb));
  else       snprintf(vb, sizeof(vb), "VOL: %d", uiVol);
  int volW = u8g2.getStrWidth(vb);
  int volX = 128 - volW;
  u8g2.drawStr(volX, 8, vb);

  struct tm t; char cb[16];
  if (getNow(t)) fmtClock(cb, sizeof(cb), t); else strlcpy(cb, "--:--", sizeof(cb));
  int clkW = u8g2.getStrWidth(cb);
  int leftBound = 24;
  int rightBound = volX - 3;
  int clkX = (128 - clkW) / 2;
  if (clkX < leftBound) clkX = leftBound;
  if (clkX + clkW > rightBound) clkX = max(leftBound, rightBound - clkW);
  u8g2.drawStr(clkX, 8, cb);

  u8g2.drawHLine(0, 10, 128);
}

void fmtTime(char* b, size_t n, uint32_t sec) {
  if (sec >= 3600) snprintf(b, n, "%u:%02u:%02u", (unsigned)(sec / 3600), (unsigned)((sec / 60) % 60), (unsigned)(sec % 60));
  else             snprintf(b, n, "%02u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
}

void splitStreamTitle(char* artistOut, size_t an, char* titleOut, size_t tn) {
  const char* sep = strstr(streamTitle, " - ");
  if (sep) {
    size_t alen = min((size_t)(sep - streamTitle), an - 1);
    memcpy(artistOut, streamTitle, alen); artistOut[alen] = 0;
    strlcpy(titleOut, sep + 3, tn);
  } else {
    artistOut[0] = 0;
    strlcpy(titleOut, streamTitle, tn);
  }
}

void drawTrackInfo() {
  static char tb[96], ab[96], cleanArtist[96];
  static MarqueeSlot titleSlot = {"", 0};
  static MarqueeSlot artistSlot = {"", 0};
  const char* title;
  bool showBottomBar = true;

  if (btMode) {
    if (a2dp_sink.is_connected()) {
      title = btTitle[0] ? btTitle : "Bluetooth audio";
      sanitizeAscii(cleanArtist, sizeof(cleanArtist), btArtist[0] ? btArtist : "Bluetooth");
    } else {
      title = "Waiting for phone";
      cleanArtist[0] = 0;
      showBottomBar = false;
    }
  } else if (!wifiOk) {
    title = "No WiFi";
    cleanArtist[0] = 0;
    showBottomBar = false;
  } else if (streamTitle[0]) {
    splitStreamTitle(ab, sizeof(ab), tb, sizeof(tb));
    title = tb[0] ? tb : curStationName();
    sanitizeAscii(cleanArtist, sizeof(cleanArtist), ab[0] ? ab : curStationName());
  } else {
    title = curStationName();
    sanitizeAscii(cleanArtist, sizeof(cleanArtist), audioActive ? "Internet radio" : "Connecting...");
  }

  u8g2.setFont(u8g2_font_profont10_mf);
  int titleW = 128;
  if (showBottomBar) {
    char durBuf[16];
    fmtTime(durBuf, sizeof(durBuf), elapsedMs / 1000);
    int durX = 128 - u8g2.getStrWidth(durBuf);
    titleW = max(12, durX - 4);
    u8g2.drawStr(durX, 51, durBuf);
  }
  drawMarqueeSlot(titleSlot, 0, 51, titleW, title, 1500UL, 150UL);
  if (showBottomBar) drawMarqueeSlot(artistSlot, 0, 63, 128, cleanArtist, 1500UL, 150UL);
}

// Bold monochrome broadcast tower, stored in flash. XBM uses LSB-first rows.
static const uint8_t broadcastTower[] PROGMEM = {
  0x38, 0x00, 0x00, 0x0E,
  0x3C, 0x00, 0x00, 0x1E,
  0x1C, 0x00, 0x00, 0x1C,
  0x1E, 0x03, 0x60, 0x3C,
  0x8E, 0x03, 0xE0, 0x38,
  0xCF, 0xC3, 0xE1, 0x79,
  0xC7, 0xF1, 0xC7, 0x71,
  0xC7, 0xF1, 0xC7, 0x71,
  0xC7, 0xF9, 0xCF, 0x71,
  0xC7, 0xF9, 0xCF, 0x71,
  0xC7, 0xF9, 0xCF, 0x71,
  0xC7, 0xF1, 0xC7, 0x71,
  0xC7, 0xE1, 0xC3, 0x71,
  0xCF, 0xE3, 0xE3, 0x39,
  0x8E, 0xE7, 0xF3, 0x38,
  0x1E, 0xF3, 0x67, 0x3C,
  0x1C, 0x70, 0x07, 0x1C,
  0x3C, 0x70, 0x07, 0x1E,
  0x18, 0x38, 0x0E, 0x0C,
  0x00, 0x38, 0x0E, 0x00,
  0x00, 0x9C, 0x1F, 0x00,
  0x00, 0xFC, 0x1F, 0x00,
  0x00, 0xFE, 0x3D, 0x00,
  0x00, 0x7E, 0x38, 0x00,
  0x00, 0xFF, 0x79, 0x00,
  0x00, 0xF7, 0x7F, 0x00,
  0x00, 0x87, 0x7F, 0x00,
  0x80, 0x03, 0xFC, 0x00,
  0x80, 0x03, 0xFF, 0x00,
  0xC0, 0xF1, 0xFF, 0x01,
  0xC0, 0xFF, 0xC3, 0x01,
  0xE0, 0x3F, 0xC0, 0x03,
  0xE0, 0x07, 0x80, 0x03,
  0xF0, 0x00, 0x80, 0x07,
  0x70, 0x00, 0x00, 0x07,
  0x70, 0x00, 0x00, 0x07,
};
void drawBroadcastIcon() {
  u8g2.drawXBMP(4, 12, 31, 36, broadcastTower);
}

void drawFM(){
  static MarqueeSlot scroll={"",0};
  u8g2.setFont(u8g2_font_profont10_mf);
  if(!fmReady){drawCentered(25,"Check FM wiring");drawCentered(42,"MENU: change source");return;}
  drawStatusBar();
  char s[18];
  snprintf(s,sizeof(s),"%d.%d",fmFreq/10,fmFreq%10);
  u8g2.setFont(u8g2_font_profont22_mn);u8g2.drawStr(0,31,s);
  int x=u8g2.getStrWidth(s)+2;
  u8g2.setFont(u8g2_font_profont10_mf);
  if(fmStereo) u8g2.drawStr(x+(u8g2.getStrWidth("MHz")-u8g2.getStrWidth("ST"))/2,21,"ST");
  u8g2.drawStr(x,31,"MHz");
  u8g2.setFont(u8g2_font_profont12_mf);u8g2.drawStr(1,46,ps[0]?ps:"FM RADIO");
  for(int i=0;i<11;i++)for(int j=0;j<historyRSSI[i];j++)u8g2.drawBox(84+i*4,46-j*3,3,2);
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawHLine(0,51,128);
  drawMarqueeSlot(scroll,0,62,128,muted?"MUTED":rt[0]?rt:rtB[0]?rtB:"",1300,45);
}

void drawPlayer() {
  if(fmMode){drawFM();return;}
  drawStatusBar();
  if (!btMode) {
    drawBroadcastIcon();
    u8g2.setFont(u8g2_font_profont10_mf);
    const int left = 39, width = 89;
    const char* heading = "INTERNET RADIO";
    u8g2.drawStr(left + (width - u8g2.getStrWidth(heading))/2, 20, heading);
    char name[40]; sanitizeAscii(name, sizeof(name), curStationName());
    u8g2.setFont(u8g2_font_helvB12_tr);
    if (u8g2.getStrWidth(name) <= width) {
      u8g2.drawStr(left + (width - u8g2.getStrWidth(name))/2, 39, name);
    } else {
      // Long names use two static lines, not a scrolling animation.
      u8g2.setFont(u8g2_font_profont10_mf);
      char* second = nullptr;
      if (u8g2.getStrWidth(name) > width) {
        char* split = nullptr;
        for (char* q = name; *q; ++q) {
          if (*q == ' ') {
            *q = 0; bool fits = u8g2.getStrWidth(name) <= width; *q = ' ';
            if (fits) split = q; else break;
          }
        }
        if (split) { *split = 0; second = split + 1; }
      }
      while (u8g2.getStrWidth(name) > width) name[strlen(name)-1] = 0;
      u8g2.drawStr(left + (width-u8g2.getStrWidth(name))/2, second ? 32 : 39, name);
      if (second) {
        while (u8g2.getStrWidth(second) > width) second[strlen(second)-1] = 0;
        u8g2.drawStr(left + (width-u8g2.getStrWidth(second))/2, 43, second);
      }
    }
    u8g2.setFont(u8g2_font_profont10_mf);
    u8g2.drawHLine(0, 50, 128);
    if (wifiOk && audioActive && !muted) {
      if ((millis()/1000UL)%2 == 0) u8g2.drawDisc(4, 58, 2);
      u8g2.drawStr(10, 62, "LIVE");
    } else u8g2.drawStr(2, 62, radioPaused ? "Paused" : !wifiOk ? "No WiFi" : muted ? "Muted" : "Buffering");
    char pos[16];
    if (customActive) strlcpy(pos, "URL", sizeof(pos));
    else snprintf(pos, sizeof(pos), "%02d/%02d", stationIdx+1, (int)NUM_STATIONS);
    u8g2.drawStr(126-u8g2.getStrWidth(pos), 62, pos);
    return;
  }
  drawViz();
  u8g2.drawHLine(0, 41, 128);
  drawTrackInfo();
}

