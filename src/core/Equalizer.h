#pragma once
extern bool fmMode;
const char* EQ_PRESETS[] = {"Flat", "Bass Boost", "Deep Bass", "Rock", "Pop", "Jazz", "Classical", "Vocal", "Electronic", "Soft", "Night"};
const int8_t EQ_VALUES[][3] = {{0,0,0},{6,1,0},{6,-2,-1},{4,-2,4},{1,3,2},{3,0,3},{2,-1,4},{-3,5,1},{5,-1,4},{2,0,-4},{-4,2,-2}};
const int EQ_COUNT = sizeof(EQ_VALUES)/sizeof(EQ_VALUES[0]);

int8_t eqGain[3]={};
int eqSel=0;
bool eqPending=false;
const int8_t* audibleEQ=eqGain;
uint32_t btEQRate=44100;
constexpr uint32_t FlatEQ=0x080808;
uint32_t btEQWord=0,eqProcessed=0;
bool eqWaiting=false;

uint32_t packEQ(const int8_t* gains){
  uint32_t word=0;
  for(int i=0;i<3;i++)word|=uint32_t(gains[i]+8)<<(8*i);
  return word;
}
int identifyEQ(const int8_t* gains){
  for(int p=0;p<EQ_COUNT;p++)if(!memcmp(gains,EQ_VALUES[p],3))return p;
  return -1;
}
int activeEQ(){return identifyEQ(eqGain);}
const char* activeEQName(){int p=activeEQ();return p<0?"Custom":EQ_PRESETS[p];}
int eqSelection(){return activeEQ()<0?EQ_COUNT+1:activeEQ();}
uint32_t eqRequest(){return __atomic_load_n(&btEQWord,__ATOMIC_ACQUIRE);}
void acknowledgeEQ(uint32_t request){
  __atomic_store_n(&eqProcessed,request,__ATOMIC_RELEASE);
}
bool eqApplied(){
  return eqRequest()==__atomic_load_n(&eqProcessed,__ATOMIC_ACQUIRE);
}
void reportEQ(const char* result){
  int p=identifyEQ(audibleEQ);
  Serial.printf("[EQ] %s bass=%d mid=%d treble=%d mode=%s DSP=%s NVS=%s\n",
    p<0?"Custom":EQ_PRESETS[p],audibleEQ[0],audibleEQ[1],audibleEQ[2],
    clockMode?"Clock":fmMode?"FM":btMode?"Bluetooth":"Internet",
    fmMode?"analog-bypass":clockMode?"off":eqApplied()?"applied":"pending",result);
}
// UI owns the pointers. Audio consumers receive immutable copies only.
// The high byte distinguishes a return to a previously processed curve.
void publishEQ(){
  uint32_t old=eqRequest(),bands=packEQ(audibleEQ);
  if((old&0xffffff)==bands)return;
  uint32_t request=((old+0x1000000u)&0xff000000u)|bands;
  __atomic_store_n(&btEQWord,request,__ATOMIC_RELEASE);
  eqPending=eqWaiting=true;
}
void restoreEQ(){
  uint32_t saved=prefs.getUInt("eqBands",0);
  bool valid=saved && saved<=0xffffff;
  for(int i=0;i<3;i++){
    int band=int((saved>>(8*i))&255)-8;
    if(band< -6 || band>6)valid=false;
    eqGain[i]=band;
  }
  if(!valid){
    const char* keys[]={"eq0","eq1","eq2"};
    for(int i=0;i<3;i++){
      int band=prefs.getChar(keys[i],0);
      eqGain[i]=constrain(band,-6,6);
    }
  }
  audibleEQ=eqGain;eqSel=eqSelection();publishEQ();
}
void cancelEQ(){
  if(audibleEQ!=eqGain){audibleEQ=eqGain;publishEQ();}
}
void previewEQ(int index){
  eqSel=index;
  audibleEQ=index>=0 && index<EQ_COUNT?EQ_VALUES[index]:eqGain;
  publishEQ();
}
bool commitEQ(const int8_t* gains){
  // One atomic NVS value for all bands, including custom serial EQ.
  bool changed=memcmp(eqGain,gains,3)!=0;
  bool ok=!changed || prefs.putUInt("eqBands",packEQ(gains))==sizeof(uint32_t);
  if(!ok){
    int index=identifyEQ(gains);
    Serial.printf("[EQ] %s save failed, restoring %s\n",index<0?"Custom":EQ_PRESETS[index],activeEQName());
  }
  if(ok && changed)memcpy(eqGain,gains,3);
  audibleEQ=eqGain;eqSel=eqSelection();publishEQ();
  reportEQ(!ok?"failed, restored":changed?"saved":"unchanged");
  return ok;
}
bool presetEQ(int index){
  return index>=0 && index<EQ_COUNT && commitEQ(EQ_VALUES[index]);
}
// Internet Radio owns setTone. Slew by one dB per update during live
// audio. A new request replaces the target without restarting the decoder.
struct RadioTone {
  int8_t applied[3]={127,127,127};
  uint32_t last=0;
  template<class Player>
  bool update(Player& player,const int8_t* target,bool live,uint32_t now){
    if(!memcmp(applied,target,3))return true;
    if(live && applied[0]!=127){
      if(now-last<8)return false;
      for(int i=0;i<3;i++)applied[i]+=(target[i]>applied[i])-(target[i]<applied[i]);
    }else memcpy(applied,target,3);
    last=now;
    player.setTone(applied[0],applied[1],applied[2]);
    return !memcmp(applied,target,3);
  }
};
void pollEQ(){
  if(screen!=SCR_EQ)cancelEQ();
  if(eqWaiting && !fmMode && !clockMode && eqApplied()){
    eqWaiting=false;
    reportEQ(audibleEQ==eqGain?"active":"preview");
  }
}
