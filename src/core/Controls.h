#pragma once
// ===================== ENCODER =====================
volatile int8_t  encAcc = 0;
volatile int16_t encSteps = 0;
volatile uint8_t encPrev = 0;

void IRAM_ATTR encoderISR() {
  static DRAM_ATTR int8_t table[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
  uint8_t s = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  encAcc += table[(encPrev << 2) | s];
  encPrev = s;
  if (encAcc >= STEPS_PER_DETENT)       { encSteps++; encAcc = 0; }
  else if (encAcc <= -STEPS_PER_DETENT) { encSteps--; encAcc = 0; }
}

// ===================== BUTTONS + EVENT QUEUE =====================
Btn btns[5];
Ev  evq[8];
uint8_t evHead = 0, evTail = 0;

void pushEv(Ev e) { uint8_t n = (evHead + 1) & 7; if (n != evTail) { evq[evHead] = e; evHead = n; } }
Ev popEv() { if (evTail == evHead) return EV_NONE; Ev e = evq[evTail]; evTail = (evTail + 1) & 7; return e; }

void initBtn(Btn &b, uint8_t pin, Ev s, Ev l) {
  pinMode(pin, pin==BTN_MENU ? INPUT : INPUT_PULLUP);
  b.pin = pin; b.down = false; b.longFired = false; b.t0 = 0; b.lastChange = 0; b.sEv = s; b.lEv = l;
}

void pollBtn(Btn &b) {
  bool pressed = (digitalRead(b.pin) == LOW);
  uint32_t now = millis();
  if (pressed && !b.down && now - b.lastChange > 30) {
    b.down = true; b.longFired = false; b.t0 = now; b.lastChange = now;
  } else if (pressed && b.down && !b.longFired && now - b.t0 > (b.pin == BTN_MENU ? 1500UL : LONG_PRESS_MS)) {
    if (b.lEv != EV_NONE) { b.longFired = true; pushEv(b.lEv); }
  } else if (!pressed && b.down && now - b.lastChange > 30) {
    b.down = false; b.lastChange = now;
    if (!b.longFired) pushEv(b.sEv);
  }
}

// ===================== BACKLIGHT & STORAGE =====================
void setBacklight(uint8_t level) {
  if (level > 10) level = 10;
  ledcWrite(0, (level * 255) / 10);
}

void saveSettings() {
  prefs.putUChar("br", setBright);
  prefs.putUChar("dim", setDim);
  prefs.putUChar("sb", setStandbyIdx);
  prefs.putBool("h24", set24h);
}
