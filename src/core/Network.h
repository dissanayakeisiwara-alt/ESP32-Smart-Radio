#pragma once
// ===================== WIFI + TIME =====================
// Resolve the pair together. A stored empty string must not override the sketch.
bool phoneSelected(){
  return prefs.getBool("usePhone",false) && prefs.getString("ssid","").length()>0;
}
String radioSSID() {
  return WIFI_SSID[0] && !phoneSelected() ? String(WIFI_SSID) : prefs.getString("ssid", "");
}
String radioPassword() {
  return WIFI_SSID[0] && !phoneSelected() ? String(WIFI_PASS) : prefs.getString("pass", "");
}
void beginWifiJoin(){
  wifiOk=false;
  wifiBars=0;
  wifiJoining=false;
  String ssid=radioSSID(), pass=radioPassword();
  if(!ssid.length())return;
  wifiJoining=true;
  wifiAttemptMs=millis();
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid.c_str(),pass.c_str());
  WiFi.setSleep(false);
}
