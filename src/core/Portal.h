#pragma once
#include "../ui/SetupScreen.h"
void showMsg(const char* a, const char* b) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_profont10_mf);
  u8g2.drawStr((128 - u8g2.getStrWidth(a)) / 2, 30, a);
  u8g2.drawStr((128 - u8g2.getStrWidth(b)) / 2, 44, b);
  u8g2.sendBuffer();
}

// Setup-only portal. Existing credentials are replaced only after a successful connection.
void runWifiPortal() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  if(!WiFi.softAP(WIFI_AP_NAME,RADIO_AP_KEY,1,false,1)){
    showMsg("Setup failed","Check AP settings");delay(2000);
    prefs.putUChar("source",2);prefs.putBool("clock",false);ESP.restart();return;
  }
  WebServer server(80); DNSServer dns;
  dns.start(53,"*",WiFi.softAPIP());
  bool zoom=false;
  auto redraw=[&](){lcd::setupScreen({u8g2.getBufferPtr()},zoom);u8g2.sendBuffer();};
  redraw();
  server.on("/", HTTP_GET, [&](){
    server.send(200,"text/html", "<meta name='viewport' content='width=device-width,initial-scale=1'><h2>" WIFI_PAGE_TITLE "</h2><form method='POST' action='/save'>Network name<br><input name='ssid' maxlength='32' required><br>Password<br><input name='pass' type='password' maxlength='64'><br><button>Save and connect</button></form><p>Use your phone WiFi list to find the network name.</p>");
  });
  bool saved=false;
  server.on("/save", HTTP_POST, [&](){
    String ssid=server.arg("ssid"), pass=server.arg("pass");
    if(!ssid.length() || ssid.length()>32 || pass.length()>64){server.send(400,"text/plain","Invalid credentials");return;}
    WiFi.begin(ssid.c_str(),pass.c_str());
    uint32_t start=millis();
    while(WiFi.status()!=WL_CONNECTED && millis()-start<15000) delay(100);
    if(WiFi.status()!=WL_CONNECTED){server.send(200,"text/html","Connection failed. <a href='/'>Try again</a>");return;}
    prefs.putString("ssid",ssid); prefs.putString("pass",pass);
    prefs.putBool("usePhone",true);
    prefs.putUChar("source",0);prefs.putBool("clock",false);
    server.send(200,"text/plain","Connected. Radio restarting."); saved=true;
  });
  server.onNotFound([&](){server.sendHeader("Location","http://192.168.4.1/");server.send(302,"text/plain","");});
  server.begin(); uint32_t start=millis();
  while(!saved && millis()-start<300000UL){
    dns.processNextRequest();server.handleClient();
    noInterrupts();int16_t d=encSteps;encSteps=0;interrupts();
    if(d){ zoom=!zoom;redraw(); }
    if(digitalRead(ENC_SW)==LOW && millis()-start>1500)break;
    delay(5);
  }
  if(!saved && !radioSSID().length())prefs.putUChar("source",2);
  delay(500); server.stop(); dns.stop(); WiFi.softAPdisconnect(true); ESP.restart();
}
