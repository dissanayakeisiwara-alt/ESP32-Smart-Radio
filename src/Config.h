#pragma once
// ===================== USER SETTINGS =====================
#define RADIO_VERSION "1.0"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID ""
#define WIFI_PASS ""
#endif
#define BT_NAME "Audio Receiver"
#include "ui/SetupCode.h"
#define WIFI_AP_NAME RADIO_AP_NAME
#define WIFI_PAGE_TITLE "Audio Setup"
#define VOL_PIN 34
#define FM_RST 14
#define FM_SDA 21
#define FM_SCL 16
#define TZ_OFFSET_SEC  19800          // seconds from UTC (19800 = UTC+5:30)
#define DST_OFFSET_SEC 0
#define NTP_SERVER     "pool.ntp.org"

// ===================== PINS =====================
#define LCD_CS    5
#define LCD_RST   17
// VSPI: SCLK = GPIO 18, SID = GPIO 23
#define LCD_BL    15 // optional MOSFET backlight driver; never drive LED directly

#define I2S_DOUT  22
#define I2S_BCLK  26
#define I2S_LRC   25

#define ENC_CLK   32
#define ENC_DT    33
#define ENC_SW    27

#define BTN_PREV  13
#define BTN_PLAY  4
#define BTN_NEXT   19
#define BTN_MENU  35 // external 10k pull-up

#define USE_BIGBUF       1
#define AUDIO_BUF_BYTES  12288        // leaves heap room for TLS / A2DP / UI
#define USE_LONG_TIMEOUT 1
#define STEPS_PER_DETENT 4
#define LONG_PRESS_MS    700
#define USE_BT_PLAYPOS   1
