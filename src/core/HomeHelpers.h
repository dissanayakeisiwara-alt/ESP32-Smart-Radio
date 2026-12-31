#pragma once
// Shared by the ESP32 firmware and the desktop preview.
void drawCentered(int y, const char* s) {
  u8g2.drawStr((128 - u8g2.getStrWidth(s)) / 2, y, s);
}

#include "../ui/UiConfig.h"
void drawMarqueeSlot(MarqueeSlot &slot, int x, int y, int w, const char* s) {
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

  const int gap = lcd::scroll::GapPixels;
  int off=lcd::scroll::offset(millis()-slot.cycleStart,tw+gap,lcd::scroll::TitleMsPerPixel);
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
  if (btMode) { if (radioBT::view.linked || ((millis() / 500) % 2)) drawBtIcon(0, 0); }
  else drawWifiIcon(0, 1, wifiOk ? wifiBars : 0);
}

void drawMiniViz(int x, int y, int w, int h) {
  int bars = 16;
  int step = max(1, w / bars);
  for (int i = 0; i < bars; i++) {
    int bh = (int)(vizBars[i] * h + 0.5f);
    if(!bh)continue;
    u8g2.drawBox(x + i * step, y + h - bh, max(2, step - 2), bh);
  }
}
