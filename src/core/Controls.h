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
unsigned eventEpoch[8];
uint8_t evHead = 0, evTail = 0;

void pushEv(Ev e) { uint8_t n = (evHead + 1) & 7; if (n != evTail) { eventEpoch[evHead]=dialogs::epoch; evq[evHead] = e; evHead = n; } }
Ev popEv(){
  while(evTail!=evHead){
    int i=evTail;evTail=(evTail+1)&7;
    if(eventEpoch[i]==dialogs::epoch)return evq[i];
  }
  return EV_NONE;
}

void initBtn(Btn &b, uint8_t pin, Ev s, Ev l) {
  pinMode(pin, pin==BTN_MENU ? INPUT : INPUT_PULLUP);
  b.pin = pin; b.down = false; b.longFired = false; b.t0 = 0; b.lastChange = 0; b.sEv = s; b.lEv = l;
}

extern bool fmMode;
constexpr uint32_t StationHoldMs=800, SeekHoldMs=600;
void pollBtn(Btn &b) {
  bool pressed = (digitalRead(b.pin) == LOW);
  uint32_t now = millis();
  bool stationButton=b.pin==ENC_SW && !btMode && !clockMode &&
                     (screen==SCR_PLAYER || screen==SCR_STATIONS);
  bool seekButton=fmMode && screen==SCR_PLAYER && (b.pin==BTN_NEXT || b.pin==BTN_PREV);
  Ev longEvent=seekButton?(b.pin==BTN_NEXT?EV_SEEK_UP:EV_SEEK_DOWN):b.lEv;
  bool held=seekButton ? now-b.t0>=SeekHoldMs :
            stationButton ? now-b.t0>=StationHoldMs :
            now-b.t0>(b.pin==BTN_MENU ? 1500UL : LONG_PRESS_MS);
  // A hold that outlives its dialog must never select the next screen.
  if(b.down && b.pressEpoch!=dialogs::epoch)b.longFired=true;
  if (pressed && !b.down && now - b.lastChange > 30) {
    b.pressEpoch=dialogs::epoch; b.down = true; b.longFired = false; b.t0 = now; b.lastChange = now;
  } else if (pressed && b.down && !b.longFired && held) {
    if(longEvent!=EV_NONE){b.longFired=true;pushEv(longEvent);}
  } else if (!pressed && b.down && now - b.lastChange > 30) {
    b.down = false; b.lastChange = now;
    // The threshold may have passed between the last poll and release.
    if (!b.longFired) pushEv(longEvent!=EV_NONE && held ? longEvent : b.sEv);
  }
}

// ===================== BACKLIGHT & STORAGE =====================
uint8_t actualLight=0;
void setBacklight(uint8_t level) {
  if (level > 10) level = 10;
  actualLight=level;
  ledcWrite(0, (level * 255) / 10);
}
