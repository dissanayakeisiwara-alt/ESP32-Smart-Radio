#pragma once
#include <stdint.h>

namespace levels {
constexpr int bluetooth(int v){return (v*127+7)/15;}
constexpr int internet(int v){return (v*21+7)/15;}

// Single audio producer per meter. The main loop takes a snapshot at audioinfo.
struct Peak {
  unsigned value=0;
  void observe(const int16_t* pcm,unsigned count){
    unsigned high=0;
    for(unsigned i=0;i<count;i++){
      int s=pcm[i];
      unsigned magnitude=s<0?-s:s;
      if(magnitude>high)high=magnitude;
    }
    if(high>__atomic_load_n(&value,__ATOMIC_RELAXED))
      __atomic_store_n(&value,high,__ATOMIC_RELAXED);
  }
  unsigned take(){return __atomic_exchange_n(&value,0u,__ATOMIC_RELAXED);}
};
static Peak btInput,btMusic,radioMusic;
}
