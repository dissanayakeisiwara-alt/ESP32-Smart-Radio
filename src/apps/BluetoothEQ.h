#pragma once
#include <math.h>
// Only the PCM callback touches the filter state. Keep the previous bank
// during a 5 ms crossfade instead of clearing live filter history abruptly.
struct BTEQCurve {
  struct Band {
    float b0,b1,b2,a1,a2;
    float z1[2],z2[2];
    bool enabled;
  };
  Band filters[3]={};
  float headroom=1;
  bool flat=true;
  void configure(uint32_t word,uint32_t rate){
    flat=word==FlatEQ;
    const float centers[3] = {100.0f, 1000.0f, 8000.0f};
    int positive = 0;
    for (int i=0;i<3;i++) {
      int gain = int((word >> (8*i)) & 255)-8;
      Band &f = filters[i];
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
    headroom = powf(10.0f, -positive/20.0f);
  }
  float filter(float sample,int channel){
    if(flat)return sample;
    float x=sample*headroom;
    for(auto& f:filters){
      if(!f.enabled)continue;
      float y=f.b0*x+f.z1[channel];
      f.z1[channel]=f.b1*x-f.a1*y+f.z2[channel];
      f.z2[channel]=f.b2*x-f.a2*y;
      x=y;
    }
    return x;
  }
};

void btSampleRate(uint16_t rate){
  if(rate>=16000)__atomic_store_n(&btEQRate,uint32_t(rate),__ATOMIC_RELEASE);
}
void btEQProcess(const uint8_t* data,uint32_t len){
  if(!data || len<4)return;
  levels::btInput.observe(reinterpret_cast<const int16_t*>(data),len/2);
  static BTEQCurve current,previous;
  static uint32_t word=0,rate=0;
  static unsigned left=0,fade=0;
  const uint32_t request=eqRequest(),bands=request&0xffffff;
  const uint32_t hz=__atomic_load_n(&btEQRate,__ATOMIC_ACQUIRE);
  if(rate!=hz || (bands!=word && !left)){
    if(rate==hz){previous=current;fade=left=hz/200;}
    else left=0;
    current.configure(bands,hz);
    word=bands;rate=hz;
  }
  // The installed legacy A2DP raw reader supplies writable decoded stereo
  // PCM before volume control. No heap operations or logging on this path.
  int16_t* pcm=reinterpret_cast<int16_t*>(const_cast<uint8_t*>(data));
  if(!current.flat || left){
    for(uint32_t i=0;i+1<len/2;i+=2){
      float blend=left?float(left)/fade:0;
      for(int ch=0;ch<2;ch++){
        float input=pcm[i+ch],out=current.filter(input,ch);
        if(left)out+=(previous.filter(input,ch)-out)*blend;
        pcm[i+ch]=int16_t(fmaxf(-32768.0f,fminf(32767.0f,out)));
      }
      if(left)--left;
    }
  }
  if(!left && word==bands)acknowledgeEQ(request);
}
