/* Radio v1.0 | No External RTC | Classic ESP32 WROOM, Arduino core 2.0.17, Huge APP
   ST7920 serial LCD, Si4703, MAX98357A (I2S speaker A).
   Si4703 jack L/R via separate 10k resistors to PAM8403 IN L (FM speaker B).
   Each speaker has its own floating output pair. No amplifier switching GPIO.
   Board connections are defined in Config.h. */
#include <Arduino.h>
#include <Wire.h>
#include <esp_sntp.h>
#include <SI470X.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <esp_bt.h>
#include <time.h>
#include <sys/time.h>
#include <Preferences.h>
#include <SPI.h>
#include <U8g2lib.h>
#include <math.h>
#include "Audio.h"
#include "BluetoothA2DPSink.h"

#include "Config.h"
#include "apps/Stations.h"
#include "core/State.h"
#include "core/Dialogs.h"
#include "core/Controls.h"
void applyVolume();
void printHeapStats();
#include "apps/FM.h"
#include "apps/Bluetooth.h"
#include "core/Network.h"
#include "core/Clock.h"
#include "apps/InternetRadio.h"
#include "core/Playback.h"
#include "core/Portal.h"
#include "PlayerUI.h"

#include "core/Menus.h"
#include "core/SerialCommands.h"

// Shared by a cold boot and a direct switch from the analog tuner.
void startDigitalSource(bool fromFM){
  screen=clockMode ? SCR_HOME : SCR_PLAYER;
  wake();
  if(btMode){
    WiFi.mode(WIFI_OFF);
    wifiOk=false;
    render();
    startBluetooth();
  }else{
    // Releasing BT memory is irreversible until reboot.
    esp_err_t released=esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);
    Serial.printf("BT memory release: %d; heap: %u\n",(int)released,ESP.getFreeHeap());
    if(fromFM && released!=ESP_OK){ESP.restart();return;}
    if(clockMode)beginWifiJoin();
    else netRadio::begin();
    render();
  }
  lastInput=millis();
}

// Startup and the nonblocking application loop.
void setup() {
  Serial.begin(115200);
  Serial.println("Radio v" RADIO_VERSION);

  prefs.begin("player", false);
  for(int i=0;i<3;i++) eqGain[i]=constrain((int)prefs.getChar(i==0?"eq0":i==1?"eq1":"eq2",0),-6,6);
  publishEQ();
  clockMode=prefs.getBool("clock",false);
  setupMode=prefs.getBool("portal",false);
  if(setupMode) prefs.putBool("portal",false);
  int src=prefs.getUChar("source",2);
  fmMode=!clockMode && !setupMode && src==2;
  btMode=!clockMode && !setupMode && src==1;
  pinMode(FM_RST,OUTPUT);digitalWrite(FM_RST,LOW);
  initSystemClock();
  Wire.setPins(FM_SDA,FM_SCL);
  pinMode(VOL_PIN,INPUT); analogReadResolution(12);pollPot();
  screen=clockMode?SCR_HOME:SCR_PLAYER;
  stationIdx = prefs.getInt("st", 0);
  
  btSounds=prefs.getBool("btSounds",true);
  setBright     = prefs.getUChar("br", 8);
  setDim        = prefs.getUChar("dim", 1);
  setStandbyIdx = prefs.getUChar("sb", 2);
  set24h        = prefs.getBool("h24", false);

  if (stationIdx < 0 || stationIdx >= NUM_STATIONS) stationIdx = 0;
  if (setStandbyIdx > 4) setStandbyIdx = 2;

  ledcSetup(0, 5000, 8);
  ledcAttachPin(LCD_BL, 0);
  setBacklight(setBright);

  SPI.begin(18,-1,23,LCD_CS);
  u8g2.begin();

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT,  INPUT_PULLUP);
  encPrev = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_DT),  encoderISR, CHANGE);
  initBtn(btns[0], ENC_SW,   EV_ENC_SHORT, EV_ENC_LONG);
  initBtn(btns[1], BTN_PREV, EV_PREV, EV_NONE);
  initBtn(btns[2], BTN_PLAY, EV_PLAY, EV_PLAY_LONG);
  initBtn(btns[3], BTN_NEXT, EV_NEXT, EV_NONE);
  initBtn(btns[4], BTN_MENU, EV_MENU, EV_MENU_LONG);
  // Ignore buttons held through a reboot until released.
  for (auto &b : btns) {
    if (digitalRead(b.pin) == LOW) { b.down = true; b.longFired = true; b.lastChange = millis(); }
  }

  for (int i = 0; i < FFT_N; i++) hann[i] = 0.5f * (1.0f - cosf(2.0f * PI * i / (FFT_N - 1)));

  if(setupMode){esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);runWifiPortal();return;}
  if(fmMode){
    startFM();render();lastInput=millis();return;
  }
  if(!btMode && !clockMode && !radioSSID().length()){
    esp_bt_controller_mem_release(ESP_BT_MODE_BTDM);runWifiPortal();return;
  }
  startDigitalSource(false);
  Serial.println(F("\nReady. Type help for commands."));
}

void loop() {
  netRadio::poll();
  uint32_t now = millis();

  dialogs::tick();
  for (auto &b : btns) pollBtn(b);
  serialPoll();
  static uint32_t lastHeapReport = 0;
  if (heapMonitor && millis()-lastHeapReport >= 5000UL) {
    lastHeapReport = millis();
    printHeapStats();
  }

  int16_t steps;
  noInterrupts(); steps = encSteps; encSteps = 0; interrupts();
  if(steps){if(dimmed)screen=clockMode?SCR_HOME:SCR_PLAYER;wake();handleRotate(steps);}

  Ev e;
  while ((e = popEv()) != EV_NONE) { lastInput = now; handleEvent(e); }

  if(!fmScan::active()){
    if(sleepDuration && millis()-sleepStart>=sleepDuration) {sleepDuration=0;if(!clockMode) rebootSpecial(true);}
  }else lastInput=millis();
  pollPot();
  if(fmMode)serviceFM();else trackClockTick();
  if (btMode) updateViz();

  uint16_t sb = STANDBY_SECS[setStandbyIdx];
  if (!dialogs::state.active() && sb > 0 && !dimmed && millis() - lastInput > (uint32_t)sb * 1000UL) {
    enterStandby(true);
  }

  

  // A switch during input handling may have set wifiAttemptMs after loop entry.
  now=millis();
  static uint32_t lastHk=0;
  if(clockMode && (wifiJoining || wifiOk) &&
     now-lastHk >= (wifiJoining ? 100UL : 2000UL)){
    lastHk=now;
    bool wasOnline=wifiOk;
    wifiOk=WiFi.status()==WL_CONNECTED;
    if(wifiOk){
      wifiJoining=false;
      wifiBars=rssiToBars(WiFi.RSSI());
      if(!wasOnline){
        syncTime();
        render();
      }
    }else{
      wifiBars=0;
      if(wasOnline){
        wifiJoining=true;
        wifiAttemptMs=now;
      }
      if(now-wifiAttemptMs>=12000UL){
        wifiAttemptMs=now;
        WiFi.reconnect();
      }
    }
  }

  static uint32_t lastDraw = 0;
  uint32_t interval = fmMode ? 70 : !btMode ? 250 : (screen == SCR_PLAYER) ? 40 : (screen == SCR_HOME ? (dimmed ? 250 : 60) : 80);
  // Sample the marquee more often only while long text is on the player.
  if(screen==SCR_PLAYER && !btMode && playerScrolling)interval=33;
  if (now - lastDraw >= interval) {
    lastDraw = now;
    render();
  }
  delay(2);
}
