#pragma once
// v_9 • SI4703. All frequencies here are integer tenths of a MHz.
// 87.5 -> channel 0, 100.2 -> 127, 108.0 -> 205.
#include "RdsFilter.h"
RdsFilter fmRds;
SI470X tuner;
bool fmMode=false, fmReady=false, fmStereo=false, fmSync=false;
int fmFreq=1002, fmRSSI=0, fmTarget=1002;
uint32_t fmChanged=0;
char ps[9]={}, rt[65]={}, rtB[33]={}, ct[24]={};
uint8_t historyRSSI[32]={};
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
  Serial.printf("RDS sync=%d PI=%04X groups=%u rejected=%u PSgroups=%u RTgroups=%u I2Cerrors=%u\n",
    fmSync,fmRds.pi,fmRds.groups,fmRds.bad,fmRds.psGroups,fmRds.rtGroups,fmRds.io);
  Serial.printf("PS %s | RT %s | 2B %s | CT %s\n",ps,rt,rtB,ct);
}
void fmSave(){
  if(fmReady && prefs.getInt("fm10",-1)!=fmFreq) prefs.putInt("fm10",fmFreq);
}
void fmResetText(){
  fmRds.reset();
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
  // One snapshot for both text and signal indicators.
  if(Wire.requestFrom((uint8_t)0x10,(uint8_t)12)!=12){fmRds.io++;return;}
  uint16_t reg[6];
  for(int i=0;i<6;i++){int hi=Wire.read();reg[i]=(hi<<8)|Wire.read();}
  fmSync=(reg[0]&0x0800)!=0;
  if((reg[1]&1023)==fmFreq-875)fmRds.feed(reg,now,ps,rt,rtB,ct);
  if(now-meter>=200){
    meter=now; fmRSSI=reg[0]&255; fmStereo=(reg[0]&0x100)!=0;
    memmove(historyRSSI,historyRSSI+1,31); historyRSSI[31]=constrain((fmRSSI+5)/8,0,6);
  }
}
