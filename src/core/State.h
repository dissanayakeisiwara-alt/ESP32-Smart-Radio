#pragma once
// ===================== TYPES =====================
enum Screen : uint8_t {
  SCR_HOME, SCR_PLAYER, SCR_MENU, SCR_STATIONS, SCR_SETTINGS, SCR_INFO, SCR_EQ, SCR_WIFI_SETTINGS, SCR_WIFI_HELP, SCR_WIFI_RESET, SCR_TIME
};
enum MenuId : uint8_t {
  M_FM, M_PLAYER, M_WIFI_RADIO, M_BT_MODE, M_SETTINGS, M_STANDBY, M_INFO, M_EQ, M_CLOCK, M_SETUP
};
enum Ev : uint8_t {
  EV_NONE = 0, EV_ENC_SHORT, EV_ENC_LONG, EV_PREV, EV_NEXT, EV_PLAY, EV_PLAY_LONG, EV_MENU, EV_MENU_LONG
};

struct Btn {
  uint8_t pin; bool down; bool longFired; uint32_t t0; uint32_t lastChange; Ev sEv; Ev lEv;
};

struct MarqueeSlot {
  char lastText[96];
  uint32_t cycleStart;
};

// ===================== GLOBALS =====================
U8G2_ST7920_128X64_F_HW_SPI u8g2(U8G2_R0, LCD_CS, LCD_RST);
Preferences prefs;
Audio* audio = nullptr;
BluetoothA2DPSink a2dp_sink;

RTC_DATA_ATTR time_t savedEpoch = 0;
bool btMode = false;
bool clockMode=false, setupMode=false;
uint32_t sleepStart=0, sleepDuration=0;
bool wifiOk = false;
bool streamStarted = false;
volatile uint32_t lastRadioPCM = 0;
int  stationIdx = 0;
int uiVol = 0; // ADC34, 0..15
bool muted = false;
bool radioPaused = false;
bool radioStopPending = false;

volatile int reqStation = -1;
volatile int reqVolume  = -1;

char streamTitle[96] = "";
char icyStation[64]  = "";
char btTitle[64]     = "";
char btArtist[64]    = "";
char reqUrl[512]     = "";
volatile bool reqUrlFlag = false;
bool customActive = false;

bool timeValid();
const char* curStationName() { return customActive ? "Custom stream" : stations[stationIdx].name; }

// Keep only standard printable ASCII characters so non-English Unicode never renders as gibberish
void sanitizeAscii(char* dst, size_t dstSize, const char* src) {
  if (!dst || dstSize == 0) return;
  if (!src) { dst[0] = 0; return; }
  size_t j = 0;
  for (size_t i = 0; src[i] != 0 && j + 1 < dstSize; i++) {
    uint8_t c = (uint8_t)src[i];
    if (c >= 0x20 && c <= 0x7E) {
      dst[j++] = (char)c;
    }
  }
  dst[j] = 0;
}

// Settings (persisted)
uint8_t setBright = 8;                // 1..10
uint8_t setDim = 1;                   // 0..10
uint8_t setStandbyIdx = 2;            // index into STANDBY_SECS
bool    set24h = true;
const bool showSeconds = false;

const uint16_t STANDBY_SECS[5]  = {0, 30, 60, 120, 300};
const char*    STANDBY_NAMES[5] = {"Off", "30 s", "1 min", "2 min", "5 min"};


// UI state
Screen   screen = SCR_HOME;
bool     dimmed = false;
int      menuSel = 0, stSel = 0, setSel = 0;
bool     editing = false;
int8_t eqGain[3] = {0,0,0};
int eqSel = 0;
bool eqPending = false;
// Atomic packed settings: UI writes, Bluetooth audio callback reads.
uint32_t btEQWord = 0x080808;
uint32_t btEQRate = 44100;
void publishEQ() {
  uint32_t word = 0;
  for (int i=0;i<3;i++) word |= uint32_t(eqGain[i]+8) << (8*i);
  __atomic_store_n(&btEQWord, word, __ATOMIC_RELEASE);
  eqPending = true;
}
const char* EQ_PRESETS[] = {"Flat", "Bass Boost", "Deep Bass", "Rock", "Pop", "Jazz", "Classical", "Vocal", "Electronic", "Soft", "Night"};
const int8_t EQ_VALUES[][3] = {{0,0,0},{6,1,0},{6,-2,-1},{4,-2,4},{1,3,2},{3,0,3},{2,-1,4},{-3,5,1},{5,-1,4},{2,0,-4},{-4,2,-2}};
const int EQ_COUNT = sizeof(EQ_VALUES)/sizeof(EQ_VALUES[0]);
int activeEQ() {
  for (int p=0;p<EQ_COUNT;p++) {
    if (eqGain[0]==EQ_VALUES[p][0] && eqGain[1]==EQ_VALUES[p][1] && eqGain[2]==EQ_VALUES[p][2]) return p;
  }
  return -1;
}
const char* activeEQName() { int p=activeEQ(); return p<0 ? "Custom" : EQ_PRESETS[p]; }
void saveEQ() { for (int i=0;i<3;i++) prefs.putChar(i==0?"eq0":i==1?"eq1":"eq2", eqGain[i]); }
void presetEQ(int p) { if(p<0 || p>=EQ_COUNT || p==activeEQ()) return; for(int i=0;i<3;i++) eqGain[i]=EQ_VALUES[p][i]; publishEQ(); saveEQ(); }

uint32_t lastInput = 0;

volatile uint32_t elapsedMs = 0;
uint32_t btDurMs = 0;
bool     audioActive = false;
int      wifiBars = 0;
