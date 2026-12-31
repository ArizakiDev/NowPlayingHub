// Etat global : ecran, morceau, Wi-Fi, mesures de boucle
#pragma once

TFT_eSPI    tft;
#include "Utf8Ascii.h"
WebServer   server(80);
SPIClass    touchSPI(VSPI);
XPT2046_Touchscreen ts(33, 36);

struct Track {
  String title, artist, album, state = "stopped", coverId, app, appId;
  float  duration = 0;
  String lyric, lyricPrev, lyricNext;
} np;
bool lyricDirty = false;
static uint32_t lyricSwapAt = 0;
float    basePos = 0;
uint32_t baseMs = 0, lastRx = 0;
bool     hasTrack = false;

uint8_t *coverBuf = nullptr, *iconBuf = nullptr;
size_t   coverLen = 0, iconLen = 0;
String   coverIdStored, iconIdStored;

static String   coverFailId;
static uint8_t  coverFails = 0;
static uint32_t coverFailMs = 0;
static const uint8_t COVER_MAX_FAILS = 3;

String   pendingCmd;
uint32_t cmdMs = 0;
static int      pcVol = -1;
static bool     pcMute = false;
static uint32_t volToastUntil = 0;
static bool     volToastDirty = false;

enum Screen { SCR_NONE, SCR_WIFI, SCR_WAIT, SCR_PLAY, SCR_IDLE_WX, SCR_IDLE_NEWS, SCR_RECENT, SCR_APPS, SCR_STATS, SCR_CALENDAR, SCR_TIMER, SCR_SKY, SCR_SERVER, SCR_GALLERY, SCR_CLOCK, SCR_CAL };
Screen cur = SCR_NONE;

bool trackDirty = false, coverDirty = false, stateDirty = false, headerDirty = false, clockDirty = false;
static String wifiError = "";
static volatile uint8_t wifiReason = 0;   // ecrit par la tache Wi-Fi, lu par la boucle

#define PORTAL_SSID "NowPlaying-Setup"
String   wifiSsid, wifiPass;
bool     portalActive  = false;
bool     everConnected = false;
String   portalNets;
DNSServer dnsServer;

static bool wifiFastLoad(uint8_t* bssid, int* ch) {
  prefs.begin("wifi", true);
  bool ok = prefs.getString("fcSsid", "") == wifiSsid && prefs.getUChar("fcCh", 0) > 0 &&
            prefs.getBytes("fcBssid", bssid, 6) == 6;
  if (ok) *ch = prefs.getUChar("fcCh", 0);
  prefs.end();
  return ok;
}
static void wifiFastSave(int ch, const uint8_t* bssid) {
  uint8_t old[6] = {0};
  prefs.begin("wifi", false);
  bool same = prefs.getString("fcSsid", "") == wifiSsid && prefs.getUChar("fcCh", 0) == ch &&
              prefs.getBytes("fcBssid", old, 6) == 6 && memcmp(old, bssid, 6) == 0;
  if (!same) {
    prefs.putString("fcSsid", wifiSsid); prefs.putUChar("fcCh", (uint8_t)ch); prefs.putBytes("fcBssid", bssid, 6);
  }
  prefs.end();
}

String otaToken;
void loadWifi() {
  prefs.begin("wifi", true);
  wifiSsid = prefs.getString("ssid", WIFI_SSID);
  wifiPass = prefs.getString("pass", WIFI_PASS);
  otaToken = prefs.getString("otk", OTA_TOKEN);
  prefs.end();
}
static bool tokenOk(const String& t) {
  if (t.length() != otaToken.length()) return false;
  uint8_t d = 0;
  for (size_t i = 0; i < t.length(); i++) d |= (uint8_t)(t[i] ^ otaToken[i]);
  return d == 0;
}
static String lastShownWifiErr = "\x01";

static int      wxDetailDay   = -1;
static int      newsDetailIdx = -1;
static String   newsDetailTitle;
int      lastClockMin = -1;

bool fullCover = false;

bool     vizMode   = false;
bool     lyricFull = false;
static bool     lyricSeen = false;
static uint8_t  lyricPage = 0;
static uint32_t lyricPageMs = 0;
bool     bigDirty  = false;
uint8_t* bigBuf    = nullptr;
size_t   bigLen    = 0;
String   bigIdStored;

static void bigRelease() { if (bigBuf) { free(bigBuf); bigBuf = nullptr; } bigLen = 0; bigIdStored = ""; }
static bool bigEnsure() {
  if (bigBuf) return true;
  if (ESP.getMaxAllocHeap() < (uint32_t)BIG_MAX_BYTES + 10000UL) return false;
  bigBuf = (uint8_t*)malloc(BIG_MAX_BYTES);
  return bigBuf != nullptr;
}
static bool gNight = false;
extern bool autoDimReset;
void applyBrightness() {
  autoDimReset = true;
  if (!gNight) blWrite(pctToPwm(cfg.briPct));
}

struct LoopStat {
  uint32_t winStart = 0, n = 0, sumUs = 0, maxUs = 0, slow = 0;
  uint32_t avgUs = 0, worstUs = 0, hz = 0, slowLast = 0;
  uint32_t slowTotal = 0;
};
static LoopStat loopStat;
static void loopStatRecord(uint32_t us) {
  loopStat.n++; loopStat.sumUs += us;
  if (us > loopStat.maxUs) loopStat.maxUs = us;
  if (us >= 100000UL) { loopStat.slow++; loopStat.slowTotal++; }
  const uint32_t now = millis(), win = now - loopStat.winStart;
  if (win >= 5000) {
    loopStat.avgUs = loopStat.n ? loopStat.sumUs / loopStat.n : 0;
    loopStat.worstUs = loopStat.maxUs;
    loopStat.hz = (uint32_t)((uint64_t)loopStat.n * 1000ULL / win);
    loopStat.slowLast = loopStat.slow;
    loopStat.winStart = now; loopStat.n = 0; loopStat.sumUs = 0; loopStat.maxUs = 0; loopStat.slow = 0;
  }
}

// ESP.getSketchSize() relit et verifie tout le firmware (~500 ms) : une seule fois, au demarrage.
static uint32_t sketchSize() {
  static const uint32_t n = ESP.getSketchSize();
  return n;
}

static const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "Mise sous tension";
    case ESP_RST_EXT:       return "Reset externe";
    case ESP_RST_SW:        return "Redemarrage logiciel";
    case ESP_RST_PANIC:     return "Plantage (panic)";
    case ESP_RST_INT_WDT:   return "Watchdog (interruption)";
    case ESP_RST_TASK_WDT:  return "Watchdog (tache)";
    case ESP_RST_WDT:       return "Watchdog";
    case ESP_RST_DEEPSLEEP: return "Reveil de veille profonde";
    case ESP_RST_BROWNOUT:  return "Chute de tension";
    default:                return "Inconnue";
  }
}
