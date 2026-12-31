#pragma once
#include "BtEvents.h"
#include "../core/AudioLevels.h"
// ===================== VISUALIZER DATA =====================
#define FFT_N 256
#define BANDS 16
volatile int16_t vizBuf[FFT_N];
volatile uint32_t vizPos = 0;

inline void vizPush(int16_t s) { vizBuf[vizPos & (FFT_N - 1)] = s; vizPos++; }


#include "BluetoothEQ.h"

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
