/* Radio v1.0 | No External RTC | Classic ESP32 WROOM, Arduino core 2.0.17, Huge APP
   ST7920 serial LCD, Si4703, MAX98357A (I2S speaker A).
   Si4703 jack L/R via separate 10k resistors to PAM8403 IN L (FM speaker B).
   Each speaker has its own floating output pair. No amplifier switching GPIO.
   See radio_v_9_guide.html before wiring. */
#include <Arduino.h>
#include <Wire.h>
#include <esp_sntp.h>
#include <SI470X.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <esp_bt.h>
#include <time.h>
#include <sys/time.h>
#include <Preferences.h>
#include <SPI.h>
#include <U8g2lib.h>
#include <math.h>
#include "Audio.h"
#include "BluetoothA2DPSink.h"

// ===================== USER SETTINGS =====================
#define RADIO_VERSION "1.0"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASS ""
#endif
#define BT_NAME "Audio Receiver"
#define WIFI_AP_NAME "Audio-Setup"
#define WIFI_PAGE_TITLE "Audio Setup"
#define VOL_PIN 34
#define FM_RST 14
#define FM_SDA 21
#define FM_SCL 16
#define TZ_OFFSET_SEC  19800          // seconds from UTC (19800 = UTC+5:30)
#define DST_OFFSET_SEC 0
#define NTP_SERVER     "pool.ntp.org"

// ===================== PINS =====================
#define LCD_CS    5
#define LCD_RST   17
// VSPI: SCLK = GPIO 18, SID = GPIO 23
#define LCD_BL    15 // optional MOSFET backlight driver; never drive LED directly

#define I2S_DOUT  22
#define I2S_BCLK  26
#define I2S_LRC   25

#define ENC_CLK   32
#define ENC_DT    33
#define ENC_SW    27

#define BTN_PREV  13
#define BTN_PLAY  4
#define BTN_NEXT   19
#define BTN_MENU  35 // external 10k pull-up

#define USE_BIGBUF       1
#define AUDIO_BUF_BYTES  12288        // leaves heap room for TLS / A2DP / UI
#define USE_LONG_TIMEOUT 1
#define STEPS_PER_DETENT 4
#define LONG_PRESS_MS    700
#define USE_BT_PLAYPOS   0

// ===================== STATIONS =====================
// Note: Use direct MP3/AAC stream URLs rather than .m3u8 playlist pages.
struct Station { const char* name; const char* url; };
Station stations[] = {
  {"Hiru FM", "https://radio.lotustechnologieslk.net:2020/stream/hirufmgarden"},
  {"NETH FM", "https://cp11.serverse.com/proxy/nethfm/stream"},
  {"SomaFM Groove Salad", "http://ice1.somafm.com/groovesalad-128-mp3"},
  {"SomaFM Drone Zone", "http://ice1.somafm.com/dronezone-128-mp3"},
  {"SomaFM Secret Agent", "http://ice1.somafm.com/secretagent-128-mp3"},
  {"SomaFM Space Station", "http://ice1.somafm.com/spacestation-128-mp3"},
  {"SomaFM Deep Space", "http://ice1.somafm.com/deepspaceone-128-mp3"},
  {"SomaFM DEF CON", "http://ice1.somafm.com/defcon-128-mp3"},
  {"SomaFM Lush", "http://ice1.somafm.com/lush-128-mp3"},
  {"Radio Paradise", "http://stream.radioparadise.com/mp3-128"},
  {"Sirasa FM", "http://live.trusl.com:1170/;"},
  {"Y FM", "http://live.trusl.com:1180/;"},
  {"Siyatha FM", "https://srv01.onlineradio.voaplus.com/siyathafm"},
  {"Lakhanda", "https://cp12.serverse.com/proxy/itnfm?mp=/stream"},
  {"City FM", "http://220.247.227.20:8000/citystream"},
  {"Swadeshiya Sewaya", "http://220.247.227.6:8000/Snsstream"},
  {"Radio Sri Lanka", "http://220.247.227.20:8000/RSLstream"},
  {"Isira TNL", "http://124.43.10.122:8080/live"},
  {"Rangiri Sri Lanka", "https://rangiri.radioca.st/stream"},
  {"Parani Gee", "http://151.80.42.191:8288/stream"},
  {"Kiss FM", "https://srv02.onlineradio.voaplus.com/kissfm"},
  {"Yes FM", "http://live.trusl.com:1150/;"},
  {"Lite FM", "https://srv02.onlineradio.voaplus.com/lite878"},
  {"Sooriyan FM", "https://radio.lotustechnologieslk.net:8006/"},
  {"Shakthi FM", "https://mbc.thestreamtech.com:8086/stream"},
  {"Thendral FM", "http://220.247.227.20:8000/Threndralstream"},
  {"Lankasri FM", "http://media2.lankasri.fm/;stream.mp3"},
  {"Ran FM", "https://a3.asurahosting.com/listen/ranfm/radio.mp3"}
};
const int NUM_STATIONS = sizeof(stations) / sizeof(stations[0]);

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

// ===================== VISUALIZER DATA =====================
#define FFT_N 256
#define BANDS 16
volatile int16_t vizBuf[FFT_N];
volatile uint32_t vizPos = 0;

inline void vizPush(int16_t s) { vizBuf[vizPos & (FFT_N - 1)] = s; vizPos++; }

void audio_process_extern(int16_t* buff, uint16_t len, bool* continueI2S) {
  *continueI2S = true;
  if (len) lastRadioPCM = millis(); // No PCM copying or FFT in radio mode.
}

// Three RBJ peaking biquads, separate filter history per stereo channel.
// No allocations or new tasks. Coefficients change only on settings/rate changes.
struct BTEQBand {
  float b0,b1,b2,a1,a2;
  float z1[2],z2[2];
  bool enabled;
};
static BTEQBand btFilters[3];
static uint32_t btAppliedWord = 0xffffffff, btAppliedRate = 0;
static float btHeadroom = 1.0f;
void btSampleRate(uint16_t rate) {
  if (rate >= 16000) __atomic_store_n(&btEQRate, uint32_t(rate), __ATOMIC_RELEASE);
}
void configureBTEQ(uint32_t word, uint32_t rate) {
  const float centers[3] = {100.0f, 1000.0f, 8000.0f};
  int positive = 0;
  for (int i=0;i<3;i++) {
    int gain = int((word >> (8*i)) & 255)-8;
    BTEQBand &f = btFilters[i];
    f = {};
    f.enabled = gain != 0;
    if (!f.enabled) continue;
    if (gain > 0) positive += gain;
    float A = powf(10.0f, gain/40.0f);
    float w = 2.0f*PI*fminf(centers[i], rate*0.4f)/rate;
    float c = cosf(w), alpha = sinf(w)/(2.0f*0.7f);
    float a0 = 1.0f + alpha/A;
    f.b0 = (1.0f+alpha*A)/a0;
    f.b1 = -2.0f*c/a0;
    f.b2 = (1.0f-alpha*A)/a0;
    f.a1 = f.b1;
    f.a2 = (1.0f-alpha/A)/a0;
  }
  btHeadroom = powf(10.0f, -positive/20.0f);
  btAppliedWord = word; btAppliedRate = rate;
}
// ESP32-A2DP raw reader runs before its volume control and I2S output.
// Uses the decoded writable PCM buffer in place (legacy A2DP implementation).
void btEQProcess(const uint8_t* data, uint32_t len) {
  uint32_t word = __atomic_load_n(&btEQWord, __ATOMIC_ACQUIRE);
  uint32_t rate = __atomic_load_n(&btEQRate, __ATOMIC_ACQUIRE);
  if (word != btAppliedWord || rate != btAppliedRate) configureBTEQ(word, rate);
  if (word == 0x080808) return;
  int16_t* pcm = reinterpret_cast<int16_t*>(const_cast<uint8_t*>(data));
  for (uint32_t i=0; i+1<len/2; i+=2) {
    for (int ch=0;ch<2;ch++) {
      float x = pcm[i+ch]*btHeadroom;
      for (int k=0;k<3;k++) {
        BTEQBand &f = btFilters[k];
        if (!f.enabled) continue;
        float y = f.b0*x+f.z1[ch];
        f.z1[ch] = f.b1*x-f.a1*y+f.z2[ch];
        f.z2[ch] = f.b2*x-f.a2*y;
        x=y;
      }
      pcm[i+ch] = (int16_t)fmaxf(-32768.0f,fminf(32767.0f,x));
    }
  }
}

void a2dpStream(const uint8_t* data, uint32_t len) {
  const int16_t* s = (const int16_t*)data;
  uint32_t n = len / 4;
  for (uint32_t i = 0; i < n; i++) {
    vizPush((int16_t)(((int32_t)s[2 * i] + s[2 * i + 1]) / 2));
  }
}

float hann[FFT_N];
float fre[FFT_N], fim[FFT_N];
float vizBars[BANDS], vizPeaks[BANDS];
uint8_t vizHold[BANDS];
const int bandEdge[BANDS + 1] = {1, 2, 3, 4, 5, 6, 8, 10, 13, 17, 22, 29, 38, 50, 66, 86, 110};

void fftRun(float* re, float* im, int n) {
  for (int i = 1, j = 0; i < n; i++) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2.0f * PI / len;
    float wlr = cosf(ang), wli = sinf(ang);
    int half = len >> 1;
    for (int i = 0; i < n; i += len) {
      float wr = 1.0f, wi = 0.0f;
      for (int j = 0; j < half; j++) {
        float ur = re[i + j], ui = im[i + j];
        float xr = re[i + j + half], xi = im[i + j + half];
        float vr = xr * wr - xi * wi;
        float vi = xr * wi + xi * wr;
        re[i + j] = ur + vr;          im[i + j] = ui + vi;
        re[i + j + half] = ur - vr;   im[i + j + half] = ui - vi;
        float nwr = wr * wlr - wi * wli;
        wi = wr * wli + wi * wlr;
        wr = nwr;
      }
    }
  }
}

void updateViz() {
  uint32_t pos = vizPos;
  bool active = audioActive && !muted && (!btMode || a2dp_sink.is_connected());

  for (int i = 0; i < FFT_N; i++) {
    float s = active ? (float)vizBuf[(pos - FFT_N + i) & (FFT_N - 1)] : 0.0f;
    fre[i] = s * hann[i];
    fim[i] = 0.0f;
  }

  float lvl[BANDS];
  if (active) {
    fftRun(fre, fim, FFT_N);
    for (int b = 0; b < BANDS; b++) {
      float mx = 0;
      for (int k = bandEdge[b]; k < bandEdge[b + 1]; k++) {
        float m = sqrtf(fre[k] * fre[k] + fim[k] * fim[k]);
        if (m > mx) mx = m;
      }
      float m = mx / (32768.0f * FFT_N / 4.0f);
      float db = 20.0f * log10f(m + 1e-9f);
      float l = (db + 64.0f) / 52.0f + 0.015f * b;
      lvl[b] = fminf(1.0f, fmaxf(0.0f, l));
    }
  } else {
    for (int b = 0; b < BANDS; b++) lvl[b] = 0;
  }

  for (int b = 0; b < BANDS; b++) {
    if (lvl[b] > vizBars[b]) vizBars[b] = lvl[b];
    else vizBars[b] = fmaxf(lvl[b], vizBars[b] - 0.07f);
    if (vizBars[b] >= vizPeaks[b]) { vizPeaks[b] = vizBars[b]; vizHold[b] = 10; }
    else if (vizHold[b] > 0) vizHold[b]--;
    else vizPeaks[b] = fmaxf(0.0f, vizPeaks[b] - 0.035f);
  }
}

void trackClockTick() {
  static uint32_t lastPos = 0, lastMove = 0, lastT = 0;
  uint32_t now = millis();
  uint32_t pos = vizPos;
  if (pos != lastPos) { lastPos = pos; lastMove = now; }
  audioActive = btMode ? (a2dp_sink.is_connected() && a2dp_sink.get_audio_state() == ESP_A2D_AUDIO_STATE_STARTED && now - lastMove < 500) : (!radioPaused && lastRadioPCM != 0 && now - lastRadioPCM < 1500);
  if (lastT && audioActive) elapsedMs += now - lastT;
  lastT = now;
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

void avrcMeta(uint8_t id, const uint8_t* text) {
  char clean[64];
  sanitizeAscii(clean, sizeof(clean), (const char*)text);
  if (id == ESP_AVRC_MD_ATTR_TITLE) {
    if (strncmp(btTitle, clean, sizeof(btTitle) - 1) != 0) { elapsedMs = 0; btDurMs = 0; btArtist[0] = 0; }
    strlcpy(btTitle, clean, sizeof(btTitle));
  }
  else if (id == ESP_AVRC_MD_ATTR_ARTIST)       strlcpy(btArtist, clean, sizeof(btArtist));
  else if (id == ESP_AVRC_MD_ATTR_PLAYING_TIME) btDurMs = strtoul(clean, NULL, 10);
}

void btVolumeChanged(int v) {
  uiVol=constrain((v*15+63)/127,0,15);
  if(muted && v>0) muted=false;
}
// v_9 • SI4703. All frequencies here are integer tenths of a MHz.
// 87.5 -> channel 0, 100.2 -> 127, 108.0 -> 205.
SI470X tuner;
bool fmMode=false, fmReady=false, fmStereo=false, fmSync=false;
int fmFreq=1002, fmRSSI=0, fmTarget=1002;
uint32_t fmChanged=0;
char ps[9]={}, rt[65]={}, rtB[33]={}, ct[24]={};
uint8_t historyRSSI[11]={};
void applyVolume();
void showMsg(const char*,const char*);

void fmStatus(){
  if(!fmReady){Serial.println("FM unavailable");return;}
  if(Wire.requestFrom((uint8_t)0x10,(uint8_t)32)!=32){Serial.println("I2C read failed");return;}
  uint16_t reg[16];
  for(int i=0;i<16;i++){
    int hi=Wire.read(); reg[(10+i)%16]=(hi<<8)|Wire.read();
  }
  int ch=reg[11]&1023, band=(reg[5]>>6)&3, space=(reg[5]>>4)&3;
  Serial.printf("FM %.1f MHz | BAND=%d SPACE=%d CH=%d RSSI=%d VOL: %d\n",
    fmFreq/10.0,band,space,ch,reg[10]&255,muted?0:uiVol);
  if(band!=0 || space!=1 || ch!=fmFreq-875) Serial.println("Tuning mismatch: check wiring and band");
  Serial.printf("PS %s | RT %s | 2B %s | CT %s\n",ps,rt,rtB,ct);
}
void fmSave(){
  if(fmReady && prefs.getInt("fm10",-1)!=fmFreq) prefs.putInt("fm10",fmFreq);
}
void fmResetText(){
  tuner.clearRdsBuffer();
  ps[0]=rt[0]=rtB[0]=ct[0]=0;
  memset(historyRSSI,0,sizeof(historyRSSI));
  fmSync=fmStereo=false; fmRSSI=0; fmChanged=millis();
  Serial.printf("FM %.1f MHz\n",fmFreq/10.0);
}
void fmTune(int f){
  if(!fmReady || f<875 || f>1080) return;
  tuner.setChannel(f-875);
  fmTarget=fmFreq=f;
  fmResetText();
}
void fmStep(int d){
  fmTarget=875+(((fmTarget-875+d)%206)+206)%206;
}
void fmSeek(bool up){
  if(!fmReady)return;
  tuner.seek(SI470X_SEEK_WRAP,up?SI470X_SEEK_UP:SI470X_SEEK_DOWN);
  int c=tuner.getRealChannel();
  if(c>205){fmTune(fmFreq);return;}
  fmTarget=fmFreq=875+c; fmResetText();
}
void startFM(){
  WiFi.mode(WIFI_OFF);
  esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);
  // Probe before entering the library's blocking tune routine.
  pinMode(FM_SDA,OUTPUT); digitalWrite(FM_SDA,LOW);
  delay(2); digitalWrite(FM_RST,HIGH); delay(5);
  Wire.begin(FM_SDA,FM_SCL,100000);
  Wire.beginTransmission(0x10);
  bool ok=Wire.endTransmission()==0;
  // Keep custom I2C pins active for the tuner.
  if(!ok){digitalWrite(FM_RST,LOW);Serial.println("Si4703 missing at 0x10");return;}
  tuner.setup(FM_RST,FM_SDA);
  tuner.setMute(true);
  tuner.setSpace(1); tuner.setBand(0); // order matters on PU2CLR 1.0.5
  tuner.setFmDeemphasis(1); tuner.setSeekThreshold(25);
  tuner.setRdsMode(1); tuner.setRds(true);
  fmReady=true;
  int saved=prefs.getInt("fm10",1002);
  fmTune(constrain(saved,875,1080)); applyVolume(); fmStatus();
}
void copyRDS(char* dst,size_t cap,const char* src,const char* tag){
  if(!src)return;
  char buf[65]; size_t n=0;
  while(n+1<cap && src[n] && src[n]!=13){
    unsigned char c=src[n]; buf[n++]=(c>=32 && c<127)?c:' ';
  }
  while(n && buf[n-1]==' ') --n;
  buf[n]=0;
  if(n && strcmp(buf,dst)){strlcpy(dst,buf,cap); Serial.printf("%s %s\n",tag,dst);}
}
void serviceFM(){
  if(!fmReady)return;
  static uint32_t poll=0, meter=0;
  static bool dirty=false;
  uint32_t now=millis();
  if(fmTarget!=fmFreq){fmTune(fmTarget);return;}
  if(now-fmChanged<2000)dirty=true;
  else if(dirty){fmSave();dirty=false;}
  if(now-fmChanged<220 || now-poll<30)return;
  poll=now;
  char *a=nullptr,*b=nullptr,*c=nullptr,*d=nullptr;
  if(tuner.getRdsAllData(&a,&b,&c,&d)){
    copyRDS(ps,sizeof(ps),a,"PS"); copyRDS(rtB,sizeof(rtB),b,"RT2B");
    copyRDS(rt,sizeof(rt),c,"RT"); copyRDS(ct,sizeof(ct),d,"CT");
  }
  if(now-meter>=200){
    meter=now; fmRSSI=tuner.getRssi(); fmStereo=tuner.isStereo(); fmSync=tuner.getRdsSync();
    memmove(historyRSSI,historyRSSI+1,10); historyRSSI[10]=constrain(fmRSSI/5,0,10);
  }
}
bool v9SinkReady=false;
// Parallel A10K gangs on GPIO34. Linear ADC mapping with smoothing and hysteresis, no taper correction.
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

#if USE_BT_PLAYPOS
void btPlayPos(uint32_t posMs) { elapsedMs = posMs; }
#endif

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

void startBluetooth() {
  i2s_pin_config_t pins = {
    .mck_io_num = I2S_PIN_NO_CHANGE,
    .bck_io_num = I2S_BCLK,
    .ws_io_num = I2S_LRC,
    .data_out_num = I2S_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };
  a2dp_sink.set_pin_config(pins);
  a2dp_sink.set_sample_rate_callback(btSampleRate);
  a2dp_sink.set_raw_stream_reader(btEQProcess);
  a2dp_sink.set_stream_reader(a2dpStream, true);
  a2dp_sink.set_avrc_metadata_callback(avrcMeta);
  a2dp_sink.set_on_volumechange(btVolumeChanged);
#if USE_BT_PLAYPOS
  a2dp_sink.set_avrc_rn_play_pos_callback(btPlayPos, 1);
#endif
  Serial.printf("Heap before Bluetooth: %u KB\n", (unsigned)(ESP.getFreeHeap() / 1024));
  a2dp_sink.start(BT_NAME);
  v9SinkReady=true;
  Serial.printf("Bluetooth started as \"%s\". Heap now: %u KB\n", BT_NAME, (unsigned)(ESP.getFreeHeap() / 1024));
  applyVolume();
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
  stationIdx = (idx + NUM_STATIONS) % NUM_STATIONS;
  prefs.putInt("st", stationIdx);
  if (screen == SCR_STATIONS) stSel = stationIdx;
  streamTitle[0] = 0;
  if (streamStarted) reqStation = stationIdx;
  else if (wifiOk) startStream();
}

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

// ===================== WIFI + TIME =====================
// Resolve the pair together. A stored empty string must not override the sketch.
String radioSSID() {
  return WIFI_SSID[0] ? String(WIFI_SSID) : prefs.getString("ssid", "");
}
String radioPassword() {
  return WIFI_SSID[0] ? String(WIFI_PASS) : prefs.getString("pass", "");
}
bool connectWifi(uint32_t timeoutMs) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  String ssid=radioSSID(), pass=radioPassword();
  if(!ssid.length()) return false;
  WiFi.begin(ssid.c_str(),pass.c_str());
  WiFi.setSleep(false);
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < timeoutMs) delay(200);
  WiFi.setSleep(false);
  return WiFi.status() == WL_CONNECTED;
}

volatile bool ntpPending=false;
int timeField=0, editYear=2026, editMonth=1, editDay=1, editHour=0, editMinute=0;
// Jan 1, 2000 at noon in Sri Lanka. This placeholder date stays hidden.
constexpr time_t OFFLINE_NOON = 946684800L + 43200L - TZ_OFFSET_SEC;
bool timeValid() { return time(nullptr) >= OFFLINE_NOON; }
bool hasCalendarDate() { return time(nullptr) > 1700000000; }
void ntpNotice(struct timeval*) { ntpPending=true; }
void initSystemClock(){
  setenv("TZ","IST-5:30",1); tzset();
  if(!timeValid()){
    time_t initial = savedEpoch >= OFFLINE_NOON ? savedEpoch + 2 : OFFLINE_NOON;
    struct timeval tv={initial,0}; settimeofday(&tv,nullptr);
    if(initial == OFFLINE_NOON) Serial.println("Offline clock starts at 12:00 PM");
  }
  sntp_set_time_sync_notification_cb(ntpNotice);
}
int monthDays(){
  static const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
  return days[editMonth-1]+(editMonth==2 && editYear%4==0);
}
void beginTimeEdit(){
  time_t n=time(nullptr); struct tm t={};
  if(timeValid()){localtime_r(&n,&t);if(hasCalendarDate()){editYear=t.tm_year+1900;editMonth=t.tm_mon+1;editDay=t.tm_mday;}editHour=t.tm_hour;editMinute=t.tm_min;}
  timeField=0;screen=SCR_TIME;
}
void rotateTime(int d){
  switch(timeField){
    case 0: editYear=constrain(editYear+d,2024,2099);break;
    case 1: editMonth=constrain(editMonth+d,1,12);break;
    case 2: editDay=constrain(editDay+d,1,monthDays());break;
    case 3: editHour=((editHour+d)%24+24)%24;break;
    case 4: editMinute=((editMinute+d)%60+60)%60;break;
  }
  editDay=constrain(editDay,1,monthDays());
}
void saveTimeEdit(){
  struct tm local={};
  local.tm_year=editYear-1900; local.tm_mon=editMonth-1;
  local.tm_mday=editDay; local.tm_hour=editHour; local.tm_min=editMinute;
  local.tm_isdst=0;
  time_t utc=mktime(&local);
  if(utc!=(time_t)-1){
    struct timeval tv={utc,0}; settimeofday(&tv,nullptr);
    savedEpoch=utc;
  }
  screen=SCR_SETTINGS;
}


int rssiToBars(int rssi) {
  if (rssi >= -55) return 4;
  if (rssi >= -65) return 3;
  if (rssi >= -75) return 2;
  if (rssi >= -85) return 1;
  return 0;
}

void syncTime() {
  ntpPending=false;
  configTzTime("IST-5:30", NTP_SERVER);
  uint32_t t = millis();
  while (!ntpPending && millis() - t < 6000) delay(200);
}

// ESP32 system clock, set manually or by WiFi/NTP.
bool getNow(struct tm &t) {
  if (!timeValid()) return false;
  time_t n = time(nullptr);
  localtime_r(&n, &t);
  return true;
}

void fmtClock(char* buf, size_t n, const struct tm &t) {
  if (set24h) {
    if (showSeconds) snprintf(buf, n, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    else             snprintf(buf, n, "%02d:%02d", t.tm_hour, t.tm_min);
  } else {
    int h = t.tm_hour % 12; if (h == 0) h = 12;
    if (showSeconds) snprintf(buf, n, "%d:%02d:%02d%s", h, t.tm_min, t.tm_sec, t.tm_hour < 12 ? " AM" : " PM");
    else             snprintf(buf, n, "%d:%02d%s", h, t.tm_min, t.tm_hour < 12 ? " AM" : " PM");
  }
}

// ===================== DRAWING HELPERS =====================
void showMsg(const char* a, const char* b) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr((128 - u8g2.getStrWidth(a)) / 2, 30, a);
  u8g2.drawStr((128 - u8g2.getStrWidth(b)) / 2, 44, b);
  u8g2.sendBuffer();
}

// Setup-only portal. Existing credentials are replaced only after a successful connection.
void runWifiPortal() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  char key[12];snprintf(key,sizeof(key),"%08u",(unsigned)(esp_random()%100000000));
  WiFi.softAP(WIFI_AP_NAME, key);
  WebServer server(80); DNSServer dns;
  dns.start(53,"*",WiFi.softAPIP());
  u8g2.clearBuffer(); u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(2,10,"WiFi setup");
  u8g2.drawStr(2,24,WIFI_AP_NAME);
  u8g2.drawStr(2,38,key);
  u8g2.drawStr(2,52,"192.168.4.1"); u8g2.sendBuffer();
  server.on("/", HTTP_GET, [&](){
    server.send(200,"text/html", "<meta name='viewport' content='width=device-width,initial-scale=1'><h2>" WIFI_PAGE_TITLE "</h2><form method='POST' action='/save'>Network name<br><input name='ssid' maxlength='32' required><br>Password<br><input name='pass' type='password' maxlength='64'><br><button>Save and connect</button></form><p>Use your phone WiFi list to find the network name.</p>");
  });
  bool saved=false;
  server.on("/save", HTTP_POST, [&](){
    String ssid=server.arg("ssid"), pass=server.arg("pass");
    if(!ssid.length() || ssid.length()>32 || pass.length()>64){server.send(400,"text/plain","Invalid credentials");return;}
    WiFi.begin(ssid.c_str(),pass.c_str());
    uint32_t start=millis();
    while(WiFi.status()!=WL_CONNECTED && millis()-start<15000) delay(100);
    if(WiFi.status()!=WL_CONNECTED){server.send(200,"text/html","Connection failed. <a href='/'>Try again</a>");return;}
    prefs.putString("ssid",ssid); prefs.putString("pass",pass);
    server.send(200,"text/plain","Connected. Radio restarting."); saved=true;
  });
  server.onNotFound([&](){server.sendHeader("Location","http://192.168.4.1/");server.send(302,"text/plain","");});
  server.begin(); uint32_t start=millis();
  while(!saved && millis()-start<300000UL){dns.processNextRequest();server.handleClient();if(digitalRead(ENC_SW)==LOW && millis()-start>1500) break;delay(5);}
  if(!saved && !radioSSID().length())prefs.putUChar("source",2);
  delay(500); server.stop(); dns.stop(); WiFi.softAPdisconnect(true); ESP.restart();
}

#include "PlayerUI.h"

const char* nowPlayingText() {
  static char buf[170];
  char raw[170];
  if (btMode) {
    if (!a2dp_sink.is_connected()) snprintf(raw, sizeof(raw), "Bluetooth: %s", BT_NAME);
    else if (btTitle[0]) snprintf(raw, sizeof(raw), "%s%s%s", btArtist, btArtist[0] ? " - " : "", btTitle);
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
  if(fmMode){drawFM();return;}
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

  if (btMode) drawMarqueeSlot(homeSlot, 0, 62, 128, nowPlayingText(), 60000UL, 35UL);
  else { char name[32]; sanitizeAscii(name, sizeof(name), curStationName());
    while (u8g2.getStrWidth(name) > 126) name[strlen(name)-1] = 0;
    drawCentered(62, name); }
}

// ===================== LISTS & INFO =====================
void drawHeader(const char* title) {
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr(2, 9, title);
  struct tm t; char cb[16];
  if (getNow(t)) { fmtClock(cb, sizeof(cb), t); u8g2.drawStr(126 - u8g2.getStrWidth(cb), 9, cb); }
  u8g2.drawHLine(0, 11, 128);
}

void drawList(const char* title, int count, int sel, void (*label)(int, char*, size_t)) {
  drawHeader(title);
  const int rows = 4;
  int top = constrain(sel - 1, 0, max(0, count - rows));
  char buf[40];
  for (int r = 0; r < rows; r++) {
    int idx = top + r;
    if (idx >= count) break;
    int y = 14 + r * 12;
    label(idx, buf, sizeof(buf));
    if (idx == sel) { u8g2.drawBox(0, y, 124, 11); u8g2.setDrawColor(0); }
    if (screen == SCR_STATIONS) {
      while (u8g2.getStrWidth(buf) > 108) buf[strlen(buf)-1] = 0;
      if (!customActive && idx == stationIdx)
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
  strlcpy(buf, stations[idx].name, n);
}

#define SETTINGS_ROWS 6
void settingLabel(int idx, char* buf, size_t n) {
  bool e = editing && idx == setSel;
  const char* l = e ? "<" : ""; const char* r = e ? ">" : "";
  switch (idx) {
    case 0: snprintf(buf, n, "Backlight %s%d%s", l, setBright, r); break;
    case 1: snprintf(buf, n, "Dim level %s%d%s", l, setDim, r); break;
    case 2: snprintf(buf, n, "Standby %s%s%s", l, STANDBY_NAMES[setStandbyIdx], r); break;
    case 3: snprintf(buf, n, "Clock %s%s%s", l, set24h ? "24 h" : "12 h", r); break;
    case 4: strlcpy(buf,"Set date / time",n);break;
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
  else if (wifiOk) snprintf(b, sizeof(b), "IP %s", WiFi.localIP().toString().c_str());
  else snprintf(b, sizeof(b), "WiFi: not connected");
  u8g2.drawStr(2, 31, b);
  if (!btMode && wifiOk) snprintf(b, sizeof(b), "Signal %d dBm", WiFi.RSSI());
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
  drawCentered(34,"Key shown on startup");
  drawCentered(46,"192.168.4.1");
  drawCentered(60,"Press to return");
}
void drawWifiReset() {
  drawHeader("Reset WiFi?");
  drawCentered(25,"Forget saved network");
  drawCentered(37,"and open setup?");
  drawCentered(49,"Press: confirm");
  drawCentered(61,"Hold: cancel");
}
void drawTimeEdit(){
  drawHeader("Set date / time");
  char b[32];
  const char* names[]={"Year","Month","Day","Hour (24h)","Minute","Save"};
  snprintf(b,sizeof(b),"%04d-%02d-%02d",editYear,editMonth,editDay);drawCentered(25,b);
  snprintf(b,sizeof(b),"%02d:%02d",editHour,editMinute);drawCentered(38,b);
  drawCentered(50,names[timeField]);
  drawCentered(62,timeField==5?"Press to save":"Turn / press next");
}
void render() {
  u8g2.clearBuffer();
  switch (screen) {
    case SCR_HOME:     drawHome(); break;
    case SCR_PLAYER:   drawPlayer(); break;
    case SCR_MENU: {
      MenuId ids[12]; int n = buildMenu(ids);
      drawList("Menu", n, menuSel, menuLabel);
      break;
    }
    case SCR_STATIONS: drawList("Stations", NUM_STATIONS, stSel, stationLabel); break;
    case SCR_TIME: drawTimeEdit();break;
    case SCR_SETTINGS: drawList("Settings", SETTINGS_ROWS, setSel, settingLabel); break;
    case SCR_INFO:     drawInfo(); break;
    case SCR_EQ: drawEQ(); break;
    case SCR_WIFI_SETTINGS: drawList("WiFi settings",4,wifiSel,wifiLabel); break;
    case SCR_WIFI_HELP: drawWifiHelp(); break;
    case SCR_WIFI_RESET: drawWifiReset(); break;
  }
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
  editing = false;
  if (toHome) screen = SCR_HOME;
  dimmed = true;
  setBacklight(setDim);
}

void wake() {
  if (dimmed) { dimmed = false; setBacklight(setBright); }
  lastInput = millis();
}

void handleRotate(int d) {
  switch (screen) {
    case SCR_TIME: rotateTime(d);break;
    case SCR_HOME:
    case SCR_PLAYER:
      if(clockMode)break;
      if(fmMode)fmStep(d);
      else if(btMode){if(d>0)nextItem();else prevItem();}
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
    case SCR_STATIONS: stSel = constrain(stSel + d, 0, NUM_STATIONS - 1); break;
    case SCR_SETTINGS:
      if (!editing) { setSel = constrain(setSel + d, 0, SETTINGS_ROWS - 1); break; }
      switch (setSel) {
        case 0: setBright = constrain((int)setBright + d, 1, 10); setBacklight(setBright); break;
        case 1: setDim = constrain((int)setDim + d, 0, 10); break;
        case 2: setStandbyIdx = constrain((int)setStandbyIdx + d, 0, 4); break;
        case 3: set24h = !set24h; break;
      }
      break;
    default: break;
  }
}

void onSelect() {
  switch (screen) {
    case SCR_TIME: if(timeField<5)++timeField;else saveTimeEdit();break;
    case SCR_HOME:
    case SCR_PLAYER: menuSel = 0; screen = SCR_MENU; break;
    case SCR_MENU: {
      MenuId ids[12]; buildMenu(ids);
      switch (ids[menuSel]) {
        case M_PLAYER:     screen = SCR_PLAYER; break;
        case M_FM: selectSource(2);break;
        case M_WIFI_RADIO:
          if (!clockMode && !fmMode && !btMode) {
            stSel = stationIdx;
            screen = SCR_STATIONS;
          } else {
            setModeTarget(false);
          }
          break;
        case M_BT_MODE:    setModeTarget(true); break;
        case M_EQ: eqSel=activeEQ()<0 ? EQ_COUNT+1 : activeEQ(); editing=false; screen=SCR_EQ; break;
        case M_SETTINGS:   setSel = 0; editing = false; screen = SCR_SETTINGS; break;
        case M_STANDBY:    enterStandby(true); break;
        case M_CLOCK: if(!clockMode) rebootSpecial(true); else screen=SCR_HOME; break;
        case M_SETUP: wifiSel=0; screen=SCR_WIFI_SETTINGS; break;
        case M_INFO:       screen = SCR_INFO; break;
      }
      break;
    }
    case SCR_STATIONS: playStation(stSel);screen=SCR_PLAYER;break;
    case SCR_SETTINGS:
      if (setSel == SETTINGS_ROWS - 1) { screen = SCR_MENU; saveSettings(); }
      else if(setSel==4){editing=false;beginTimeEdit();}
      else { editing = !editing; if (!editing) saveSettings(); }
      break;
    case SCR_EQ:
      if(eqSel==EQ_COUNT) screen=SCR_MENU;
      else if(eqSel<EQ_COUNT) { presetEQ(eqSel); Serial.println(activeEQName()); }
      break;
    case SCR_WIFI_SETTINGS:
      if(WIFI_SSID[0] && wifiSel<3){ showMsg("Using sketch WiFi","Clear SSID to edit"); delay(1500); break; }
      if(wifiSel==0) rebootSpecial(clockMode,true);
      else if(wifiSel==1) screen=SCR_WIFI_HELP;
      else if(wifiSel==2) screen=SCR_WIFI_RESET;
      else screen=SCR_MENU;
      break;
    case SCR_WIFI_HELP: screen=SCR_WIFI_SETTINGS; break;
    case SCR_WIFI_RESET:
      prefs.putString("ssid", ""); prefs.putString("pass", "");
      WiFi.mode(WIFI_STA); WiFi.disconnect(true,true);
      rebootSpecial(clockMode,true); break;
    case SCR_INFO: screen = SCR_MENU; break;
  }
}

void onBack() {
  switch (screen) {
    case SCR_TIME: screen=SCR_SETTINGS;break;
    case SCR_PLAYER:   menuSel = 0; screen = SCR_MENU; break;
    case SCR_MENU:     screen = SCR_HOME; break;
    case SCR_STATIONS: screen = SCR_MENU; break;
    case SCR_SETTINGS:
      if (editing) { editing = false; saveSettings(); }
      else { screen = SCR_MENU; saveSettings(); }
      break;
    case SCR_EQ: editing=false; screen=SCR_MENU; break;
    case SCR_WIFI_SETTINGS: screen=SCR_MENU; break;
    case SCR_WIFI_HELP: case SCR_WIFI_RESET: screen=SCR_WIFI_SETTINGS; break;
    case SCR_INFO:     screen = SCR_MENU; break;
    default: break;
  }
}

void handleEvent(Ev e) {
  if(screen==SCR_TIME && e==EV_ENC_LONG){screen=SCR_SETTINGS;return;}
  if (e == EV_MENU_LONG) { wake(); toggleClock(); return; }
  if(clockMode && e==EV_ENC_LONG){editing=false;screen=SCR_HOME;return;}
  if(dimmed){wake();screen=clockMode?SCR_HOME:SCR_PLAYER;return;}
  switch (e) {
    case EV_ENC_SHORT:
      onSelect();
      break;
    case EV_ENC_LONG:
      if (!clockMode) { if (editing) saveSettings(); editing = false; screen = SCR_PLAYER; }
      break;
    case EV_MENU:
      if (screen == SCR_HOME || screen == SCR_PLAYER) { menuSel = 0; screen = SCR_MENU; }
      else if (screen == SCR_MENU) screen = clockMode ? SCR_HOME : SCR_PLAYER;
      else onBack();
      break;
    case EV_PREV: prevItem(); break;
    case EV_NEXT: nextItem(); break;
    case EV_PLAY: togglePlay(); break;
    case EV_PLAY_LONG: toggleMute(); break;
    default: break;
  }
}

// ===================== SERIAL COMMANDS =====================
const char* SCREEN_NAMES[] = {"home", "player", "menu", "stations", "settings", "info", "eq", "wifi settings", "wifi help", "wifi reset", "time settings"};

void setVolumeAbs(int v) {
  if(clockMode) return;
  uiVol = constrain(v, 0, 15);
  muted = false;
  applyVolume();


}

void handleCommand(String line) {
  line.trim();
  if (line.length() == 0) return;
  String cl = line, arg = "";
  int sp = line.indexOf(' ');
  if (sp > 0) { cl = line.substring(0, sp); arg = line.substring(sp + 1); arg.trim(); }
  String urlArg = arg;
  cl.toLowerCase();
  arg.toLowerCase();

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
  else if (cl == "help") Serial.println("fm | MHz | r | rds | u/d | n/p | wifi | bt | stations | station N | vol 0-15 | url <direct stream URL> | paste URL | next | prev | play | pause | mute | clock | status | heap | heap on | heap off | eq B M T | preset [name]");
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
  static String buf;
  static bool overflow = false;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (overflow) Serial.println("Command too long; discarded.");
      else if (buf.length()) { if(dimmed)screen=clockMode?SCR_HOME:SCR_PLAYER; wake(); handleCommand(buf); }
      buf = ""; overflow = false;
    } else if (!overflow) {
      if (buf.length() < 520) buf += c; else overflow = true;
    }
  }
}

// ===================== SETUP / LOOP =====================
void setup() {
  Serial.begin(115200);
  Serial.println("Radio v" RADIO_VERSION);

  prefs.begin("player", false);
  for(int i=0;i<3;i++) eqGain[i]=constrain((int)prefs.getChar(i==0?"eq0":i==1?"eq1":"eq2",0),-6,6);
  publishEQ();
  clockMode=prefs.getBool("clock",false);
  setupMode=prefs.getBool("portal",false);
  if(setupMode) prefs.putBool("portal",false);
  int src=prefs.getUChar("source",2);
  fmMode=!clockMode && !setupMode && src==2;
  btMode=!clockMode && !setupMode && src==1;
  pinMode(FM_RST,OUTPUT);digitalWrite(FM_RST,LOW);
  initSystemClock();
  Wire.setPins(FM_SDA,FM_SCL);
  pinMode(VOL_PIN,INPUT); analogReadResolution(12);pollPot();
  screen=clockMode?SCR_HOME:SCR_PLAYER;
  stationIdx    = prefs.getInt("st", 0);
  
  setBright     = prefs.getUChar("br", 8);
  setDim        = prefs.getUChar("dim", 1);
  setStandbyIdx = prefs.getUChar("sb", 2);
  set24h        = prefs.getBool("h24", false);

  if (stationIdx < 0 || stationIdx >= NUM_STATIONS) stationIdx = 0;
  if (setStandbyIdx > 4) setStandbyIdx = 2;

  ledcSetup(0, 5000, 8);
  ledcAttachPin(LCD_BL, 0);
  setBacklight(setBright);

  SPI.begin(18,-1,23,5);
  u8g2.begin();

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT,  INPUT_PULLUP);
  encPrev = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_DT),  encoderISR, CHANGE);
  initBtn(btns[0], ENC_SW,   EV_ENC_SHORT, EV_ENC_LONG);
  initBtn(btns[1], BTN_PREV, EV_PREV, EV_NONE);
  initBtn(btns[2], BTN_PLAY, EV_PLAY, EV_PLAY_LONG);
  initBtn(btns[3], BTN_NEXT, EV_NEXT, EV_NONE);
  initBtn(btns[4], BTN_MENU, EV_MENU, EV_MENU_LONG);
  // Ignore buttons held through a reboot until released.
  for (auto &b : btns) {
    if (digitalRead(b.pin) == LOW) { b.down = true; b.longFired = true; b.lastChange = millis(); }
  }

  for (int i = 0; i < FFT_N; i++) hann[i] = 0.5f * (1.0f - cosf(2.0f * PI * i / (FFT_N - 1)));

  if(setupMode && WIFI_SSID[0]){
    showMsg("Using sketch WiFi","Clear SSID to edit");
    delay(1500); ESP.restart(); return;
  }
  if(setupMode){esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);runWifiPortal();return;}
  if(fmMode){
    showMsg("FM radio","Starting...");
    startFM();lastInput=millis();return;
  }
  if(!btMode && !clockMode && !radioSSID().length()){
    esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);runWifiPortal();return;
  }
  showMsg(btMode ? "Bluetooth mode" : "WiFi radio", "Starting...");
  delay(400);

  if (btMode) {
    WiFi.mode(WIFI_OFF);
    wifiOk = false;
    showMsg("Bluetooth ready", BT_NAME);
    startBluetooth();
  } else {
    // Mode switching already reboots, so BT memory can be released for this boot.
    esp_err_t released = esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);
    Serial.printf("BT memory release: %d; heap: %u\n", (int)released, ESP.getFreeHeap());
    screen = clockMode ? SCR_HOME : SCR_PLAYER;
    showMsg("Connecting WiFi", radioSSID().c_str());
    wifiOk = connectWifi(12000);
    if (wifiOk) { showMsg("Syncing time", "..."); syncTime(); wifiBars = rssiToBars(WiFi.RSSI()); if(!clockMode) startStream(); }
  }
  lastInput = millis();
  Serial.println(F("\nReady. Type help for commands."));
}

void loop() {
  serviceAudio();
  uint32_t now = millis();

  for (auto &b : btns) pollBtn(b);
  serialPoll();
  static uint32_t lastHeapReport = 0;
  if (heapMonitor && millis()-lastHeapReport >= 5000UL) {
    lastHeapReport = millis();
    printHeapStats();
  }

  int16_t steps;
  noInterrupts(); steps = encSteps; encSteps = 0; interrupts();
  if(steps){if(dimmed)screen=clockMode?SCR_HOME:SCR_PLAYER;wake();handleRotate(steps);}

  Ev e;
  while ((e = popEv()) != EV_NONE) { lastInput = now; handleEvent(e); }

  if(sleepDuration && millis()-sleepStart>=sleepDuration) {sleepDuration=0;if(!clockMode) rebootSpecial(true);}
  pollPot();
  if(fmMode)serviceFM();else trackClockTick();
  if (btMode) updateViz();

  uint16_t sb = STANDBY_SECS[setStandbyIdx];
  if (screen != SCR_TIME && sb > 0 && !dimmed && millis() - lastInput > (uint32_t)sb * 1000UL) {
    enterStandby(true);
  }

  

  static uint32_t lastHk = 0, lastReconn = 0;
  if (!fmMode && !btMode && now - lastHk > 2000) {
    lastHk = now;
    bool wasOnline = wifiOk;
    wifiOk = (WiFi.status() == WL_CONNECTED);
    if (wifiOk && !wasOnline) configTzTime("IST-5:30", NTP_SERVER);
    wifiBars = wifiOk ? rssiToBars(WiFi.RSSI()) : 0;
    if (!clockMode && !radioPaused && wifiOk && !streamStarted) { startStream(); if (customActive) reqUrlFlag = true; }
    else if (!wifiOk && now - lastReconn > 10000) { lastReconn = now; WiFi.reconnect(); }
  }

  static uint32_t lastDraw = 0;
  uint32_t interval = fmMode ? 70 : !btMode ? 250 : (screen == SCR_PLAYER) ? 40 : (screen == SCR_HOME ? (dimmed ? 250 : 60) : 80);
  if (now - lastDraw >= interval) {
    lastDraw = now;
    render();
  }
  serviceAudio();
  if(btMode || fmMode || clockMode)delay(2);
}
