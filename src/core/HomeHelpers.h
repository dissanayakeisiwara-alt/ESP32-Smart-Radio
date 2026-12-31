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
  int off=lcd::scroll::offset(millis()-slot.cycleStart,tw+gap,btMode?lcd::scroll::TitleMsPerPixel:lcd::scroll::StationMsPerPixel);
  u8g2.drawStr(x - off, y, clean);
  if (off > 0) {
    u8g2.drawStr(x - off + tw + gap, y, clean);
  }

  u8g2.setMaxClipWindow();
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
