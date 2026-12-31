#pragma once
#include "BtEvents.h"
#include "../core/AudioLevels.h"
// ===================== VISUALIZER DATA =====================
#define FFT_N 256
#define BANDS 16
volatile int16_t vizBuf[FFT_N];
volatile uint32_t vizPos = 0;

inline void vizPush(int16_t s) { vizBuf[vizPos & (FFT_N - 1)] = s; vizPos++; }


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
  levels::btInput.observe(reinterpret_cast<const int16_t*>(data),len/2);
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
  levels::btMusic.observe(s,len/2);
  uint32_t n = len / 4;
  for (uint32_t i = 0; i < n; i++) {
    vizPush((int16_t)(((int32_t)s[2 * i] + s[2 * i + 1]) / 2));
  }
}

float hann[FFT_N];
float fre[FFT_N], fim[FFT_N];
float vizBars[BANDS];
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

// Display only. The A2DP stream reader receives volume-attenuated PCM.
// At VOL 5 the default volume curve attenuates by about 26 dB.
namespace viz {
constexpr float GainDbPerStep = 2.6f;
constexpr float MaxBoostDb = 26.0f;
constexpr float FloorDb = -56.0f;
constexpr float FullHeightDb = -11.0f;
constexpr float NoiseGateDb = -76.0f;
constexpr float TrebleLiftDb = 5.0f;
constexpr float DecayMs = 380.0f; // full height to zero
static_assert(FullHeightDb>FloorDb && DecayMs>0, "Invalid visualizer settings");
}

void updateViz() {
  static uint32_t previous=0;
  uint32_t now=millis();
  float decay=(now-previous)/viz::DecayMs;
  previous=now;
  float boost=fminf(viz::MaxBoostDb,(15-uiVol)*viz::GainDbPerStep);
  uint32_t pos = vizPos;
  static uint32_t previousPos=0,lastFrame=0;
  if(pos!=previousPos){previousPos=pos;lastFrame=now;}
  bool active = now-lastFrame<250 && audioActive && uiVol>0 && !muted && (!btMode || radioBT::view.linked);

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
      float displayDb = db + boost + viz::TrebleLiftDb*b/(BANDS-1);
      float l = db<=viz::NoiseGateDb ? 0.0f :
                (displayDb-viz::FloorDb)/(viz::FullHeightDb-viz::FloorDb);
      lvl[b] = fminf(1.0f, fmaxf(0.0f, l));
    }
  } else {
    for (int b = 0; b < BANDS; b++) lvl[b] = 0;
  }

  for (int b = 0; b < BANDS; b++) {
    if (lvl[b] > vizBars[b]) vizBars[b] = lvl[b];
    else vizBars[b] = fmaxf(lvl[b], vizBars[b] - decay);
  }
}


void btVolumeChanged(int v) {
  radioBT::remoteVolume=v;
}

bool v9SinkReady=false;

void startBluetooth() {
  i2s_pin_config_t pins = {
    .mck_io_num = I2S_PIN_NO_CHANGE,
    .bck_io_num = I2S_BCLK,
    .ws_io_num = I2S_LRC,
    .data_out_num = I2S_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };
  if(radioBT::output.prepare())a2dp_sink.set_output(radioBT::output);
  else Serial.println("Bluetooth cues unavailable: low heap");
  radioBT::output.gain(btSounds,muted,uiVol);
  a2dp_sink.set_pin_config(pins);
  a2dp_sink.set_sample_rate_callback(btSampleRate);
  a2dp_sink.set_raw_stream_reader(btEQProcess);
  a2dp_sink.set_stream_reader(a2dpStream, true);
  a2dp_sink.set_on_audio_state_changed(radioBT::stream);
  a2dp_sink.set_avrc_metadata_attribute_mask(ESP_AVRC_MD_ATTR_TITLE | ESP_AVRC_MD_ATTR_ARTIST |
                                             ESP_AVRC_MD_ATTR_PLAYING_TIME);
  a2dp_sink.set_avrc_metadata_callback(radioBT::metadata);
  a2dp_sink.set_avrc_rn_track_change_callback(radioBT::newTrack);
  a2dp_sink.set_avrc_rn_playstatus_callback(radioBT::status);
  a2dp_sink.set_on_volumechange(btVolumeChanged);
#if USE_BT_PLAYPOS
  a2dp_sink.set_avrc_rn_play_pos_callback(radioBT::position, 1);
#endif
  Serial.printf("Heap before Bluetooth: %u KB\n", (unsigned)(ESP.getFreeHeap() / 1024));
  a2dp_sink.start(BT_NAME);
  v9SinkReady=true;
  Serial.printf("Bluetooth started as \"%s\". Heap now: %u KB\n", BT_NAME, (unsigned)(ESP.getFreeHeap() / 1024));
  applyVolume();
}
