#pragma once

// Si4703 two-wire register sequence. The installed library waits indefinitely
// for STC in both seek() and setChannel(), so scans poll it from serviceFM.
namespace fmScan {
constexpr uint8_t MinRSSI=25, SeekSNR=4, SeekImpulse=4;
constexpr uint32_t TuneMs=800, SeekMs=12000, ClearMs=500, TotalMs=90000;
constexpr uint16_t DMUTE=0x4000, SEEK=0x0100, UP_STOP=0x0600, TUNE=0x8000;
constexpr uint16_t STC=0x4000, BAND_LIMIT=0x2000, AFC_RAIL=0x1000;
constexpr int Last=205;
static_assert(MinRSSI>0 && MinRSSI<=127 && SeekSNR<=7 && SeekImpulse<=15,"Scan limits");
enum Phase { Idle, WaitSet, WaitClear, RestClear, RestTune, RestDone };
enum Operation { First, Seek, LastChannel, SeekUp, SeekDown, Preset };
enum Outcome { Complete, Cancelled, Failed };
Phase phase=Idle;
Operation op=First;
Outcome result=Failed;
uint16_t original[5]; // POWERCFG through SYSCONFIG3
uint8_t strength[Last+1];
int origin, channel, displayChannel, found, reported;
uint16_t status;
uint32_t started, phaseStart, lastPoll;
bool limitHit;
bool active(){return phase!=Idle;}
bool restoring(){return phase>=RestClear;}

bool single(){return op==SeekUp || op==SeekDown || op==Preset;}
bool seeking(){return op==SeekUp || op==SeekDown || op==Seek;}
bool exitToPlayer=false;
int presetChannel=0;

void updateProgress(){
  if(single())return;
  char line[32];
  int f=875+displayChannel;
  snprintf(line,sizeof(line),"%d.%d0 MHz  %d found",f/10,f%10,found);
  dialogs::progress(displayChannel,Last,line);
  if(restoring())dialogs::state.copy(dialogs::state.detail,"Restoring FM");
}

bool read(uint16_t* words,int n){
  if(Wire.requestFrom((uint8_t)0x10,(uint8_t)(2*n))!=2*n)return false;
  for(int i=0;i<n;i++){
    int hi=Wire.read(),lo=Wire.read();
    if(hi<0 || lo<0)return false;
    words[i]=(hi<<8)|lo;
  }
  return true;
}

bool write(bool scanning,bool seek,int target,bool unmute=false){
  uint16_t r[5];
  memcpy(r,original,sizeof(r));
  r[0]&=~SEEK;
  if(!unmute)r[0]&=~DMUTE;
  r[1]&=~TUNE;
  if(scanning){
    r[3]=(r[3]&0xff)|(MinRSSI<<8);
    r[4]=(r[4]&0xff00)|(SeekSNR<<4)|SeekImpulse;
  }
  if(seek){
    // Full scans stop at the band limit. A single button seek wraps once.
    r[0]&=~UP_STOP;
    r[0]|=SEEK;
    if(op==Seek)r[0]|=UP_STOP;
    else if(op==SeekUp)r[0]|=0x0200;
  }
  if(target>=0)r[1]=(r[1]&0x7c00)|TUNE|target;
  Wire.beginTransmission(0x10);
  for(uint16_t word:r){Wire.write(uint8_t(word>>8));Wire.write(uint8_t(word));}
  return Wire.endTransmission()==0;
}

void enter(Phase next){phase=next;phaseStart=millis();}

void restore(Outcome outcome){
  result=outcome;
  enter(RestClear);
  write(false,false,-1); // clear both command bits before retuning
}

void cancel(){
  if(!active())return;
  if(!restoring())restore(Cancelled);
  else result=Cancelled;
}

void cancelProgress(bool player){
  exitToPlayer|=player;
  cancel();
}

void issue(Operation next){
  op=next;
  enter(WaitSet);
  int target=seeking()?-1:next==Preset?presetChannel:next==First?0:Last;
  if(!write(next!=Preset,seeking(),target))restore(Failed);
}

void begin(Operation next=First,int target=0){
  if(active())return;
  op=next;
  exitToPlayer=false;
  if(!fmReady || (!single() && !fmStations::readable)){
    dialogs::showError(single()?"FM unavailable":"Scan failed");return;
  }
  presetChannel=target;
  uint16_t snapshot[13]; // 0A..0F then 00..06
  if(!read(snapshot,13) || (snapshot[0]&STC) || (snapshot[1]&1023)!=fmFreq-875 ||
     (snapshot[11]&0xf0)!=0x10){
    dialogs::showError(single()?"Tuner unavailable":"Scan failed");return;
  }
  memcpy(original,snapshot+8,sizeof(original));
  origin=fmFreq;
  fmTarget=fmFreq;
  memset(strength,0,sizeof(strength));
  channel=displayChannel=found=0;
  started=lastPoll=millis();
  if(!single())dialogs::showProgress("Scanning FM",cancelProgress);
  issue(next);
  updateProgress();
}

void finish(bool restored){
  enter(Idle);
  fmTarget=fmFreq=origin;
  fmResetText();
  lastInput=millis();
  if(!single()){
    stSel=0;
    if(exitToPlayer)screen=SCR_PLAYER;
  }
  if(!restored){
    digitalWrite(FM_RST,LOW);
    fmReady=false;
    dialogs::showError(single()?"Tuner error":"Scan failed","Restore failed");
    return;
  }
  // Potentiometer updates are deferred only while the tuner is busy.
  applyVolume();
  if(single()){
    if(result==Failed)dialogs::showInfo(op==Preset?"Tune failed":"No station found");
    return;
  }
  if(result==Cancelled)dialogs::showInfo("Scan cancelled");
  else if(result!=Complete)dialogs::showError("Scan failed");
  else if(!found)dialogs::showInfo("No stations found");
  else if(!fmStations::merge(strength))dialogs::showError("Scan failed","Storage error");
  else{
    char text[28];
    snprintf(text,sizeof(text),"%d station%s found",found,found==1?"":"s");
    dialogs::showSuccess("Scan complete",text);
  }
}

void tick(){
  uint32_t now=millis();
  if(now-lastPoll<12)return;
  lastPoll=now;
  if(!restoring() && now-started>=TotalMs){restore(Failed);return;}
  uint16_t r[2];
  bool ok=read(r,2);
  uint32_t age=now-phaseStart;
  if(restoring()){
    if(age>TuneMs){finish(false);return;}
    if(!ok)return;
    if(phase==RestClear){
      if(r[0]&STC){write(false,false,-1);return;}
      if(write(false,false,origin-875))enter(RestTune);
    }else if(phase==RestTune){
      if(!(r[0]&STC))return;
      if(write(false,false,-1))enter(RestDone);
    }else if(!(r[0]&STC) && (r[1]&1023)==origin-875){
      // Original DMUTE and VOLUME bits restore the exact pre-scan settings.
      if(write(false,false,-1,true))finish(true);
    }
    return;
  }
  if(!ok){restore(Failed);return;}
  if(phase==WaitSet){
    if(age>(seeking()?SeekMs:TuneMs)){restore(Failed);return;}
    // Some revisions update READCHAN during seek. Never use an intermediate
    // reading as a station or allow a wrapped reading to move progress back.
    int cursor=r[1]&1023;
    if(op==Seek && cursor>displayChannel && cursor<=Last)displayChannel=cursor;
    if(!(r[0]&STC))return;
    reported=r[1]&1023;
    status=r[0];
    limitHit=seeking() && (status&BAND_LIMIT);
    if(!write(true,false,-1)){restore(Failed);return;}
    enter(WaitClear);
    return;
  }
  if(age>ClearMs){restore(Failed);return;}
  if(r[0]&STC)return;
  if(single()){
    bool valid=reported<=Last && (r[1]&1023)==reported;
    if(op==Preset)valid=valid && reported==presetChannel;
    else valid=valid && !limitHit && reported!=origin-875 && !((status|r[0])&AFC_RAIL)
               && (status&255)>=MinRSSI && (r[0]&255)>=MinRSSI;
    if(!valid || !write(false,false,-1,true)){restore(Failed);return;}
    enter(Idle);
    fmFreq=fmTarget=875+reported;
    fmResetText();
    applyVolume();
    return;
  }
  // A stop-at-limit seek can omit the upper endpoint. Check it explicitly.
  if(limitHit){issue(LastChannel);return;}
  if(reported>Last || (r[1]&1023)!=reported || (op==Seek && reported<=channel) ||
     (op==First && reported!=0) || (op==LastChannel && reported!=Last)){
    restore(Failed);return;
  }
  displayChannel=channel=reported;
  int rss=min(int(status&255),int(r[0]&255));
  if(!((status|r[0])&AFC_RAIL) && rss>=MinRSSI && !strength[channel]){
    strength[channel]=rss;
    ++found;
  }
  if(channel==Last)restore(Complete);
  else issue(Seek);
}
}
