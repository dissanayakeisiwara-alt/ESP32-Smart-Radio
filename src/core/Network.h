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
bool connectWifi(uint32_t timeoutMs) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  String ssid=radioSSID(), pass=radioPassword();
  if(!ssid.length()) return false;
  WiFi.begin(ssid.c_str(),pass.c_str());
  WiFi.setSleep(false);
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < timeoutMs) delay(200);
  WiFi.setSleep(false);
  return WiFi.status() == WL_CONNECTED;
}
