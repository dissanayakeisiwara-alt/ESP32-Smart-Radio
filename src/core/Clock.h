#pragma once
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
  editYear=2026;editMonth=editDay=1;
  time_t n=time(nullptr); struct tm t={};
  if(timeValid()){localtime_r(&n,&t);if(hasCalendarDate()){editYear=t.tm_year+1900;editMonth=t.tm_mon+1;editDay=t.tm_mday;}editHour=t.tm_hour;editMinute=t.tm_min;}
  timeField=0;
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
bool saveTimeEdit(){
  struct tm local={};
  local.tm_year=editYear-1900; local.tm_mon=editMonth-1;
  local.tm_mday=editDay; local.tm_hour=editHour; local.tm_min=editMinute;
  local.tm_isdst=0;
  time_t utc=mktime(&local);
  if(utc!=(time_t)-1 && local.tm_year==editYear-1900){
    struct timeval tv={utc,0}; if(settimeofday(&tv,nullptr))return false;
    savedEpoch=utc;return true;
  }
  return false;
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
  // SNTP updates the system clock asynchronously.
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
