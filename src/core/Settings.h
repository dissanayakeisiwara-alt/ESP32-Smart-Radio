#pragma once
namespace settings {
enum Item { Bright, Dim, Timeout, Format, Date, Sounds, Preset };
int item,value,initial,light;
const char* const labels[]={"Backlight","Dim level","Standby","Clock","Set date / time","Bluetooth sounds","Sound Presets"};

void preview(int delta){
  auto& d=dialogs::state;
  char text[22];
  const char* hint="Press to save";
  if(item==Date){
    rotateTime(delta);
    const char* fields[]={"Year","Month","Day","Hour","Minute","Save"};
    d.copy(d.title,fields[timeField]);
    int hour=set24h?editHour:(editHour+11)%12+1;
    snprintf(text,sizeof(text),"%04d-%02d-%02d %02d:%02d%s",editYear,editMonth,editDay,
             hour,editMinute,set24h?"":editHour<12?" AM":" PM");
    if(timeField<5)hint="Press for next";
  }else if(item<=Dim){
    value=constrain(value+delta,item==Bright?1:0,10);
    setBacklight(value);
    snprintf(text,sizeof(text),"%d",value);
    d.percent=value*10;
  }else if(item==Preset){
    value=constrain(value+delta,0,EQ_COUNT-1);
    audibleEQ=EQ_VALUES[value];
    publishEQ();
    d.copy(d.message,EQ_PRESETS[value]);
  }else{
    value=constrain(value+delta,0,item==Timeout?4:1);
    d.copy(d.message,item==Sounds?(value?"On":"Off"):item==Timeout?STANDBY_NAMES[value]:value?"24 h":"12 h");
  }
  if(item<=Dim || item==Date)d.copy(d.message,text);
  d.copy(d.detail,hint);
}

void rollback(bool){
  if(item<=Dim)setBacklight(light);
  if(item==Preset){audibleEQ=eqGain;publishEQ();}
}

bool persist(){
  if(item==Date)return saveTimeEdit();
  if(initial==value)return true;
  if(item==Preset){
    const char* keys[]={"eq0","eq1","eq2"};
    for(int i=0;i<3;i++){
      if(eqGain[i]==audibleEQ[i])continue;
      if(!prefs.putChar(keys[i],audibleEQ[i])){
        for(int j=0;j<i;j++)if(eqGain[j]!=audibleEQ[j] && !prefs.putChar(keys[j],eqGain[j]))
          eqGain[j]=prefs.getChar(keys[j],0);
        return false;
      }
    }
    memcpy(eqGain,audibleEQ,sizeof(eqGain));
    eqSel=value;
    return true;
  }
  if(item==Sounds){
    if(!prefs.putBool("btSounds",value))return false;
    btSounds=value;
  }else if(item==Format){
    if(!prefs.putBool("h24",value))return false;
    set24h=value;
  }else{
    uint8_t* targets[]={&setBright,&setDim,&setStandbyIdx};
    const char* keys[]={"br","dim","sb"};
    if(!prefs.putUChar(keys[item],value))return false;
    *targets[item]=value;
  }
  return true;
}

void accept(){
  if(item==Date && timeField<5){++timeField;preview(0);return;}
  bool ok=persist();
  if(ok && item==Bright)light=value;
  dialogs::closeDialog();
  if(!ok)dialogs::showError("Save failed",item==Date?"Check clock range":"Check storage");
  else dialogs::showSuccess("Saved");
}

void begin(int index){
  dialogs::show(index<=Dim?lcd::DialogType::Slider:lcd::DialogType::Choice,labels[index]);
  item=index;light=actualLight;
  int values[]={setBright,setDim,setStandbyIdx,set24h,0,btSounds,activeEQ()};
  initial=value=values[item];
  if(item==Preset)value=eqSel;
  if(item==Date)beginTimeEdit();
  dialogs::turn=preview;dialogs::accept=accept;dialogs::cancel=rollback;
  preview(0);
}

void resetWifi(){
  if((prefs.getBool("usePhone",false) && !prefs.putBool("usePhone",false)) ||
     (prefs.isKey("ssid") && !prefs.remove("ssid")) ||
     (prefs.isKey("pass") && !prefs.remove("pass"))){
    dialogs::showError("Reset failed","Retry WiFi reset");return;
  }
  WiFi.mode(WIFI_STA);WiFi.disconnect(true,true);
  rebootSpecial(clockMode,true);
}
}
