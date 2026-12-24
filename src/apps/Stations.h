#pragma once
// ===================== STATIONS =====================
// Note: Use direct MP3/AAC stream URLs rather than .m3u8 playlist pages.
struct Station { const char* name; const char* url; };
Station stations[] = {
  {"Hiru FM", "https://radio.lotustechnologieslk.net:2020/stream/hirufmgarden"},
  {"NETH FM", "https://cp11.serverse.com/proxy/nethfm/stream"},
  {"SomaFM Groove Salad", "http://ice1.somafm.com/groovesalad-128-mp3"},
  {"SomaFM Drone Zone", "http://ice1.somafm.com/dronezone-128-mp3"},
  {"SomaFM Secret Agent", "http://ice1.somafm.com/secretagent-128-mp3"},
  {"SomaFM Space Station", "http://ice1.somafm.com/spacestation-128-mp3"},
  {"SomaFM Deep Space", "http://ice1.somafm.com/deepspaceone-128-mp3"},
  {"SomaFM DEF CON", "http://ice1.somafm.com/defcon-128-mp3"},
  {"SomaFM Lush", "http://ice1.somafm.com/lush-128-mp3"},
  {"Radio Paradise", "http://stream.radioparadise.com/mp3-128"},
  {"Sirasa FM", "http://live.trusl.com:1170/;"},
  {"Y FM", "http://live.trusl.com:1180/;"},
  {"Siyatha FM", "https://srv01.onlineradio.voaplus.com/siyathafm"},
  {"Lakhanda", "https://cp12.serverse.com/proxy/itnfm?mp=/stream"},
  {"City FM", "http://220.247.227.20:8000/citystream"},
  {"Swadeshiya Sewaya", "http://220.247.227.6:8000/Snsstream"},
  {"Radio Sri Lanka", "http://220.247.227.20:8000/RSLstream"},
  {"Isira TNL", "http://124.43.10.122:8080/live"},
  {"Rangiri Sri Lanka", "https://rangiri.radioca.st/stream"},
  {"Parani Gee", "http://151.80.42.191:8288/stream"},
  {"Kiss FM", "https://srv02.onlineradio.voaplus.com/kissfm"},
  {"Yes FM", "http://live.trusl.com:1150/;"},
  {"Lite FM", "https://srv02.onlineradio.voaplus.com/lite878"},
  {"Sooriyan FM", "https://radio.lotustechnologieslk.net:8006/"},
  {"Shakthi FM", "https://mbc.thestreamtech.com:8086/stream"},
  {"Thendral FM", "http://220.247.227.20:8000/Threndralstream"},
  {"Lankasri FM", "http://media2.lankasri.fm/;stream.mp3"},
  {"Ran FM", "https://a3.asurahosting.com/listen/ranfm/radio.mp3"}
};
const int NUM_STATIONS = sizeof(stations) / sizeof(stations[0]);
