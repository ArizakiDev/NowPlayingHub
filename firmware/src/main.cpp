
#include <Arduino.h>
#include <esp_task_wdt.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include <Update.h>
#include <Preferences.h>
#include <SPI.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include <XPT2046_Touchscreen.h>
#include <SD.h>
#include <WiFiUdp.h>
#include "mbedtls/base64.h"
#include "esp_wifi.h"
#include "esp_system.h"
#if !defined(NPH_RELEASE) && defined(__has_include)
#  if __has_include("config.h")
#    include "config.h"
#  endif
#endif
#include "settings.h"
#include "TextLayout.h"
#include "SysDiag.h"
#include <SPIFFS.h>
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif
#ifndef OTA_TOKEN
#define OTA_TOKEN "nowplaying"
#endif
#include <HTTPClient.h>
#include <algorithm>

static bool otaScreen = false;
static inline bool timeNow(struct tm* t) {
  const time_t n = time(nullptr);
  localtime_r(&n, t);
  return t->tm_year > (2016 - 1900);
}

#include "app/theme.h"
#include "app/settings_store.h"
#include "app/hardware.h"
#include "app/state.h"
#include "app/audio_viz.h"
#include "app/weather_data.h"
#include "app/text_utils.h"
#include "app/canvas.h"
#include "app/image_store.h"
#include "app/covers.h"
#include "app/auto_dim.h"
#include "app/touch_input.h"
#include "app/ui_core.h"
#include "app/ui_common.h"
#include "app/ui_play.h"
#include "app/ui_weather.h"
#include "app/ui_news.h"
#include "app/ui_recent.h"
#include "app/ui_server.h"
#include "app/ui_extra.h"
#include "app/ui_home.h"
#include "app/ui_calib.h"
#include "app/diag_api.h"
#include "app/api.h"
#include "app/web_pages.h"
#include "app/ota.h"
#include "app/ui_nav.h"
#include "app/network.h"

static void reserveStrings() {
  np.title.reserve(96); np.artist.reserve(64); np.album.reserve(64); np.coverId.reserve(24);
  np.app.reserve(24); np.appId.reserve(40);
  np.lyric.reserve(160); np.lyricPrev.reserve(160); np.lyricNext.reserve(160);
  coverIdStored.reserve(24); iconIdStored.reserve(40); bigIdStored.reserve(24);
  newsFullStr.reserve(1024);
  for (int i = 0; i < 8; i++) {
    idleData.news[i].reserve(112);
    idleData.newsMeta[i].desc.reserve(NEWS_DESC_MAX);
    idleData.newsMeta[i].when.reserve(14);
    idleData.newsMeta[i].src.reserve(32);
  }
}

void setup() {
  Serial.begin(115200);
  loadSettings();
  loadIdleConfig();
  loadWifi();
  applyAccent();

  tft.init();
  tft.setRotation(ROTATION);
  tft.setSwapBytes(true);
  tft.fillScreen(TFT_BLACK);
  coverPx = (uint16_t*)malloc(COVER_SZ * COVER_SZ * 2);
  blInit();
  applyBrightness();

  touchSPI.begin(25, 39, 32, 33);
  ts.begin(touchSPI);
  ts.setRotation(ROTATION);
  // Si la boucle reste figee 30 s, la carte redemarre seule au lieu de rester bloquee.
  const esp_task_wdt_config_t wdt = { 30000, 0, true };
  if (esp_task_wdt_reconfigure(&wdt) == ESP_OK) enableLoopWDT();
  touchStart();
  pinMode(LDR_PIN, INPUT);
  ledInit();
  ledPwm(0, 0, 0);
  if (cfg.sdCache) { sdMount(); touchBus(); }

  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(tftOutput);

  reserveStrings();
  newsLoad();
  touchBus();
  coverBuf = (uint8_t*)malloc(COVER_MAX_BYTES);
  iconBuf  = (uint8_t*)malloc(ICON_MAX_BYTES);
  Serial.printf("[ui] heap libre : %u (max bloc %u)\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/nowplaying", HTTP_POST, handleNowPlaying);
  server.on("/api/cover", HTTP_POST, handleCover, uploadCover);
  server.on("/api/icon", HTTP_POST, handleIcon, uploadIcon);
  server.on("/api/coverbig", HTTP_POST, handleBigCover, uploadBig);
  server.on("/api/sdclear", HTTP_POST, handleSdClear);
  server.on("/api/config", HTTP_GET, sendConfig);
  server.on("/api/config", HTTP_POST, handleConfigPost);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/diag", HTTP_GET, handleDiag);
  server.on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.on("/api/idle", HTTP_POST, handleIdle);
  server.on("/api/server", HTTP_POST, handleServer);
  server.on("/api/idleconfig", HTTP_GET,  handleGetIdleConfig);
  server.on("/api/idleconfig", HTTP_POST, handlePostIdleConfig);
  server.on("/wifi", HTTP_POST, handlePortalSave);
  server.on("/api/calibrate", HTTP_POST, handleCalibrate);
  server.on("/api/reboot", HTTP_POST, handleReboot);
  server.on("/api/wifireset", HTTP_POST, handleWifiReset);
#ifdef NPH_DEBUG
  server.on("/api/view", HTTP_GET, []() { const String v = server.arg("v"); lyricFull = v == "lyrics"; vizMode = v == "viz"; srvTab = server.arg("t").toInt() % 3; srvProj = server.hasArg("p") ? server.arg("p").toInt() : -1; leavePage(); go(v == "server" ? SCR_SERVER : v == "pages" ? SCR_APPS : v == "home" ? SCR_NONE : SCR_PLAY); server.send(200, "text/plain", "ok"); });
  server.on("/api/hang", HTTP_GET, []() { for (;;) delay(10); });
  server.on("/api/hist", HTTP_GET, handleDbgHist);
  server.on("/api/shot", HTTP_GET, handleShot);
  server.on("/api/tap", HTTP_GET, handleInject);
#endif
  server.onNotFound(handleNotFound);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);

  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);

  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      wifiReason = info.wifi_sta_disconnected.reason;
      Serial.printf("[wifi] deconnecte, raison=%d\n", (int)info.wifi_sta_disconnected.reason);
    }
  });

  if (wifiSsid.length() == 0) {
    startPortal();
  } else {
    uint8_t bssid[6]; int ch = 0;
    if (wifiFastLoad(bssid, &ch)) Serial.printf("[wifi] connexion rapide (AP memorise) ch%d\n", ch);
    else                          ch = scanFor24GHz(bssid);
    if (ch > 0) {
      Serial.printf("[wifi] demarrage sur BSSID 2.4 GHz ch%d\n", ch);
      WiFi.begin(wifiSsid.c_str(), wifiPass.c_str(), ch, bssid);
    } else {
      Serial.println("[wifi] demarrage sans BSSID specifique");
      WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
    }
  }
  sketchSize();   // la connexion se fait en parallele : ce calcul ne retarde rien
}

static inline void slowLog(const char* what, uint32_t t0) {
  const uint32_t d = millis() - t0;
  if (d >= 100) Serial.printf("[loop] %s a bloque %u ms (le tactile n'a pas ete lu pendant ce temps)\n", what, (unsigned)d);
}

static void loopBody() {
  uint32_t t0 = millis();
  wifiTask();                      slowLog("wifiTask", t0);
  if (portalActive) dnsServer.processNextRequest();
  t0 = millis(); tickNetFetch();   slowLog("meteo (fetch)", t0);
  t0 = millis(); if (serverStarted) server.handleClient(); slowLog("serveur HTTP", t0);
  pollViz();
  tickLdr();
  tickLed();
  diag::tick();

  Screen want;
  if (WiFi.status() != WL_CONNECTED) {
    want = SCR_WIFI;
  } else {
    bool timedOut = !hasTrack || millis() - lastRx >= IDLE_TIMEOUT_MS;
    bool pauseIdle = hasTrack && np.state == "paused" && pausedSince > 0
                     && millis() - pausedSince >= PAUSE_TO_IDLE_MS;
    if (pauseIdle) forcedIdle = true;
    if      (timedOut || forcedIdle) want = SCR_WAIT;
    else                             want = SCR_PLAY;
  }

  if (!onSubScreen() && want != cur) {
    cur = want;
    fullCover = vizMode = lyricFull = false;
    bigRelease();
    idleDrawn = false;
    lastClockMin = -1;
    if (cur == SCR_PLAY) showPlay();
    else if (cur == SCR_WIFI) { coverRefresh(); paintAll(); }
  }

  if (cur == SCR_PLAY) {
    struct tm tm;
    if (timeNow(&tm) && tm.tm_min != lastClockMin) { lastClockMin = tm.tm_min; clockDirty = true; }
  }

  tickAutoDim();

  if (lyricSwapAt && (int32_t)(millis() - lyricSwapAt) >= 0) {
    lyricSwapAt = 0;
    if (np.state == "playing" && np.lyricNext.length()) {
      np.lyricPrev = np.lyric; np.lyric = np.lyricNext; np.lyricNext = "";
      lyricDirty = true; lyricPage = 0; lyricPageMs = millis(); lyricSeen = true;
    }
  }

  handleTouch();
  tickScreen();
  tickHistory();
  touchBus();   // rend le bus au tactile apres un acces a la carte SD
}

void loop() {
#ifdef NPH_DEBUG
  static uint32_t beat = 0;
  if (millis() - beat > 3000) { beat = millis(); Serial.printf("[vie] %lus ecran=%d wifi=%d rssi=%d ip=%s tas=%u bloc=%u\n", millis() / 1000, (int)cur, (int)WiFi.status(), (int)WiFi.RSSI(), WiFi.localIP().toString().c_str(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap()); }
#endif
  const uint32_t t = micros();
  loopBody();
  loopStatRecord(micros() - t);
}
