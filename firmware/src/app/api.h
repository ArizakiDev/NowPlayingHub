// API HTTP appelee par l'appli PC
#pragma once

void sendReply(bool needCover, bool needIcon, bool needBig = false) {
  const auto b = [](bool v) { return v ? "true" : "false"; };
  char out[176];
  int n = snprintf(out, sizeof(out), "{\"ok\":true,\"needCover\":%s,\"needIcon\":%s,\"needBig\":%s,\"viz\":%s",
                   b(needCover), b(needIcon), b(needBig), b(wantViz()));
  if (pendingCmd.length()) {   // commandes internes uniquement (prev, toggle, seek:12.3...) : rien a echapper
    if (millis() - cmdMs < 4000) n += snprintf(out + n, sizeof(out) - n, ",\"cmd\":\"%s\"", pendingCmd.c_str());
    pendingCmd = "";
  }
  snprintf(out + n, sizeof(out) - n, "}");
  server.send(200, "application/json", out);
}

void handleNowPlaying() {
  JsonDocument d;
  if (!server.hasArg("plain") || deserializeJson(d, server.arg("plain"))) {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  lastRx = millis();
  const char* st = d["state"] | "stopped";
  if (!strcmp(st, "stopped")) {
    np.state = "stopped";
    hasTrack = false;
    if (dynAccent) { dynAccent = 0; applyAccent(); }
    np.lyric = ""; np.lyricPrev = ""; np.lyricNext = "";
    sendReply(false, false);
    return;
  }

  static char title[192], artist[128], album[128];
  cleanUTF8Into(d["title"]  | "", title,  sizeof(title));
  cleanUTF8Into(d["artist"] | "", artist, sizeof(artist));
  cleanUTF8Into(d["album"]  | "", album,  sizeof(album));
  const char *cid = d["coverId"] | "", *app = d["app"] | "", *appId = d["appId"] | "";
  bool changed = !hasTrack || np.title != title || np.artist != artist || np.album != album;
  if (changed) {
    np.title = title; np.artist = artist; np.album = album; np.coverId = cid;
    np.lyric = ""; np.lyricPrev = ""; np.lyricNext = ""; lyricDirty = true;
    trackDirty = true;
    coverDirty = true;
    if (fullCover) bigDirty = true;
    coverFails = 0; coverFailId = "";
    lyricSeen = false; lyricPage = 0;
  }
  if (np.app != app || np.appId != appId) { np.app = app; np.appId = appId; headerDirty = true; }
  if (np.state != st) {
    np.state = st;
    stateDirty = true;
    if (!strcmp(st, "paused") && pausedSince == 0) pausedSince = millis();
    else if (!strcmp(st, "playing"))               { pausedSince = 0; forcedIdle = false; }
  }
  {
    const char* ac = d["accent"] | "";
    const uint32_t na = (ac[0] == '#' && strlen(ac) == 7) ? ((uint32_t)strtoul(ac + 1, nullptr, 16) & 0xFFFFFF) : 0;
    if (na != dynAccent) { dynAccent = na; applyAccent(); stateDirty = true; headerDirty = true; }
  }
  {
    const char *ly = d["lyric"] | "", *lp = d["lyricPrev"] | "", *ln = d["lyricNext"] | "";
    const int lin = d["lyricIn"] | 0;
    lyricSwapAt = (lin > 0 && lin < 30000 && ln[0]) ? millis() + (uint32_t)lin : 0;
    if (np.lyric != ly || np.lyricPrev != lp || np.lyricNext != ln) {
      np.lyric = ly; np.lyricPrev = lp; np.lyricNext = ln; lyricDirty = true;
      lyricPage = 0; lyricPageMs = millis();
      if (ly[0] || lp[0] || ln[0]) lyricSeen = true;
    }
  }
  np.duration = d["duration"] | 0.0f;
  {
    const int v = d["vol"] | -1; const bool m = d["mute"] | false;
    if (v != pcVol || m != pcMute) { pcVol = v; pcMute = m; if (volToastUntil && millis() < volToastUntil) volToastDirty = true; }
  }
  basePos = d["position"] | 0.0f;
  baseMs = millis();
  hasTrack = true;

  bool needCover = cid[0] && coverIdStored != cid;
  if (needCover && sdLoad(SD_DIR_S, cid, coverBuf, COVER_MAX_BYTES, coverLen)) {
    coverIdStored = cid; coverDirty = true; needCover = false;
  }
  if (needCover && coverFailId == cid && coverFails >= COVER_MAX_FAILS && millis() - coverFailMs < 30000UL) needCover = false;
  bool needBig = false;
  if (fullCover && cid[0] && bigIdStored != cid && bigEnsure()) {
    if (sdLoad(SD_DIR_B, cid, bigBuf, BIG_MAX_BYTES, bigLen)) { bigIdStored = cid; bigDirty = true; }
    else needBig = true;
  }
  sendReply(needCover, cfg.showApp && appId[0] && iconIdStored != appId, needBig);
}

enum ImgKind : uint8_t { IMG_COVER, IMG_ICON, IMG_BIG };
struct ImgRx { uint8_t* buf; size_t cap; size_t len; bool ok; bool streamed; };
static ImgRx imgRx = { nullptr, 0, 0, false, false };

static void imgUpload(ImgKind kind) {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    imgRx.streamed = true; imgRx.len = 0; imgRx.ok = true;
    if      (kind == IMG_COVER) { imgRx.buf = coverBuf; imgRx.cap = COVER_MAX_BYTES; coverLen = 0; }
    else if (kind == IMG_ICON)  { imgRx.buf = iconBuf;  imgRx.cap = ICON_MAX_BYTES;  iconLen  = 0; }
    else                        { bigLen = 0; imgRx.buf = bigEnsure() ? bigBuf : nullptr; imgRx.cap = BIG_MAX_BYTES; }
    if (!imgRx.buf) imgRx.ok = false;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!imgRx.ok) return;
    if (imgRx.len + up.currentSize > imgRx.cap) { imgRx.ok = false; Serial.printf("[img] trop gros (> %u o)\n", (unsigned)imgRx.cap); return; }
    memcpy(imgRx.buf + imgRx.len, up.buf, up.currentSize);
    imgRx.len += up.currentSize;
  } else if (up.status == UPLOAD_FILE_END) {
    bool eoi = false;
    if (imgRx.ok && imgRx.len >= 4 && imgRx.buf[0] == 0xFF && imgRx.buf[1] == 0xD8)
      for (size_t i = imgRx.len >= 8 ? imgRx.len - 8 : 0; i + 1 < imgRx.len; i++)
        if (imgRx.buf[i] == 0xFF && imgRx.buf[i + 1] == 0xD9) { eoi = true; break; }
    if (!eoi) { Serial.printf("[img] JPEG invalide/tronque (%u o)\n", (unsigned)imgRx.len); imgRx.ok = false; }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    imgRx.ok = false;
  }
}
static void uploadCover() { imgUpload(IMG_COVER); }
static void uploadIcon()  { imgUpload(IMG_ICON); }
static void uploadBig()   { imgUpload(IMG_BIG); }

static bool imgStreamResult(bool& ok, size_t& len) {
  if (!imgRx.streamed) return false;
  imgRx.streamed = false; ok = imgRx.ok; len = imgRx.len;
  return true;
}

void handleCover() {
  diag::HeapScope hs("cover-rx");
  const String id = server.arg("id");
  size_t n = 0; bool ok = false;
  if (!imgStreamResult(ok, n)) { coverLen = 0; ok = decodeJpegBody(coverBuf, COVER_MAX_BYTES, n, "cover"); }
  if (!ok) {
    coverLen = 0; coverIdStored = "";
    registerCoverFail(id, "reception");
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  coverLen = n; coverIdStored = id;
  coverFails = 0; coverFailId = "";
  coverDirty = true;
  server.send(200, "application/json", "{\"ok\":true}");
  sdSave(SD_DIR_S, coverIdStored, coverBuf, coverLen);
}

void handleBigCover() {
  diag::HeapScope hs("coverbig-rx");
  const String id = server.arg("id");
  size_t n = 0; bool ok = false;
  if (!imgStreamResult(ok, n)) { bigLen = 0; ok = bigEnsure() && decodeJpegBody(bigBuf, BIG_MAX_BYTES, n, "big"); }
  if (!ok) {
    bigLen = 0; bigIdStored = "";
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  bigLen = n; bigIdStored = id; bigDirty = true;
  server.send(200, "application/json", "{\"ok\":true}");
  sdSave(SD_DIR_B, bigIdStored, bigBuf, bigLen);
}

void handleIcon() {
  size_t n = 0; bool ok = false;
  if (!imgStreamResult(ok, n)) { iconLen = 0; ok = decodeJpegBody(iconBuf, ICON_MAX_BYTES, n); }
  if (!ok) { iconLen = 0; server.send(400, "application/json", "{\"ok\":false}"); return; }
  iconLen = n;
  iconIdStored = server.arg("id");
  headerDirty = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

void sendConfig() {
  JsonDocument d;
  char hex[8];
  snprintf(hex, sizeof(hex), "#%06X", (unsigned)(cfg.accent & 0xFFFFFF));
  d["brightness"] = cfg.briPct;
  d["autoBri"] = cfg.autoBri;
  d["ledMode"] = cfg.ledMode;
  d["ledBri"] = cfg.ledBri;
  d["ledNightOff"] = cfg.ledNightOff;
  d["sdCache"] = cfg.sdCache;
  d["sdMax"] = cfg.sdMax;
  d["accent"] = hex;
  d["scrollSpeed"] = cfg.scroll;
  d["showApp"] = cfg.showApp;
  d["nightOn"] = cfg.nightOn;
  d["nightStart"] = cfg.nightStart;
  d["nightEnd"] = cfg.nightEnd;
  d["nightBri"] = cfg.nightBri;
  d["dimMin"] = cfg.dimMin;
  d["dimBri"] = cfg.dimBri;
  d["standby"] = cfg.standby;
  d["standbySec"] = cfg.standbySec;
  d["version"] = FW_VERSION;
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

void handleConfigPost() {
  JsonDocument d;
  if (!server.hasArg("plain") || deserializeJson(d, server.arg("plain"))) {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }
  const uint32_t oldAccent = cfg.accent;
  const uint16_t oldScroll = cfg.scroll;
  const bool     oldShowApp = cfg.showApp;
  if (!d["brightness"].isNull()) cfg.briPct = (uint8_t)constrain(d["brightness"].as<int>(), 5, 100);
  if (!d["autoBri"].isNull())    cfg.autoBri    = d["autoBri"].as<bool>();
  if (!d["ledMode"].isNull())    cfg.ledMode    = (uint8_t)constrain(d["ledMode"].as<int>(), 0, 3);
  if (!d["ledBri"].isNull())     cfg.ledBri     = (uint8_t)constrain(d["ledBri"].as<int>(), 5, 100);
  if (!d["ledNightOff"].isNull()) cfg.ledNightOff = d["ledNightOff"].as<bool>();
  if (!d["sdCache"].isNull())    cfg.sdCache    = d["sdCache"].as<bool>();
  if (!d["sdMax"].isNull())      cfg.sdMax      = (uint16_t)constrain(d["sdMax"].as<int>(), 20, 1000);
  bool calOnly = false;
  if (!d["ldrCal"].isNull()) {
    String w = d["ldrCal"].as<String>();
    if (ldrAvg >= 0 && w == "dark")   cfg.ldrDark   = (int16_t)ldrAvg;
    if (ldrAvg >= 0 && w == "bright") cfg.ldrBright = (int16_t)ldrAvg;
    calOnly = true;
  }
  if (!d["scrollSpeed"].isNull()) cfg.scroll = (uint16_t)constrain(d["scrollSpeed"].as<int>(), 10, 150);
  if (!d["showApp"].isNull()) cfg.showApp = d["showApp"].as<bool>();
  if (!d["nightOn"].isNull())    cfg.nightOn    = d["nightOn"].as<bool>();
  if (!d["nightStart"].isNull()) cfg.nightStart = (uint8_t)constrain(d["nightStart"].as<int>(), 0, 23);
  if (!d["nightEnd"].isNull())   cfg.nightEnd   = (uint8_t)constrain(d["nightEnd"].as<int>(), 0, 23);
  if (!d["nightBri"].isNull())   cfg.nightBri   = (uint8_t)constrain(d["nightBri"].as<int>(), 1, 100);
  if (!d["dimMin"].isNull())     cfg.dimMin     = (uint8_t)constrain(d["dimMin"].as<int>(), 1, 60);
  if (!d["dimBri"].isNull())     cfg.dimBri     = (uint8_t)constrain(d["dimBri"].as<int>(), 1, 100);
  if (!d["standbySec"].isNull()) cfg.standbySec = (uint16_t)constrain(d["standbySec"].as<int>(), 5, 600);
  if (!d["standby"].isNull()) {
    const uint8_t p = (uint8_t)constrain(d["standby"].as<int>(), 0, 4);
    if (p != cfg.standby) { cfg.standby = p; standbyNow = true; }
  }
  if (!d["accent"].isNull()) {
    String a = d["accent"].as<String>();
    if (a.length() == 7 && a[0] == '#') cfg.accent = (uint32_t)strtoul(a.c_str() + 1, nullptr, 16) & 0xFFFFFF;
  }
  saveSettings();
  applyBrightness();
  applyAccent();
  autoDimReset = true;
  if (cfg.sdCache && !sdOk) sdMount();
  if (!calOnly && (cfg.accent != oldAccent || cfg.scroll != oldScroll || cfg.showApp != oldShowApp)) cur = SCR_NONE;
  sendConfig();
}

void handleStatus() {
  JsonDocument d;
  d["version"] = FW_VERSION;
  d["ip"] = WiFi.localIP().toString();
  d["state"] = np.state;
  d["heap"] = ESP.getFreeHeap();
  d["rssi"] = WiFi.RSSI();
  d["uptime"] = millis() / 1000;
  d["maxAlloc"] = ESP.getMaxAllocHeap();
  d["cpuMhz"] = ESP.getCpuFreqMHz();
  d["chipTemp"] = temperatureRead();
  static const char* const SCREENS[] = { "wifi", "wifi", "idle", "play", "weather", "news", "recent", "pages", "stats", "calendar", "timer", "sky", "server", "gallery", "clock", "calibration" };
  d["screen"] = cur != SCR_PLAY ? SCREENS[cur] : fullCover ? "cover" : vizMode ? "viz" : lyricFull ? "lyrics" : "play";
  d["title"] = hasTrack ? np.title : "";
  d["artist"] = hasTrack ? np.artist : "";
  d["brightnessPct"] = cfg.briPct;
  d["ldrRaw"] = ldrRaw;
  d["ldrLight"] = (int)(ldrLight() * 100);
  d["ldrDark"] = cfg.ldrDark;
  d["ldrBright"] = cfg.ldrBright;
  d["autoBri"] = cfg.autoBri;
  d["night"] = gNight;
  d["ledMode"] = cfg.ledMode;
  d["viz"] = (vizN > 0 && millis() - vizRxMs < 1500);
  d["vizPackets"] = vizPkts;
  d["sd"]["enabled"] = cfg.sdCache;
  d["sd"]["ok"] = sdOk;
  d["sd"]["sizeMB"] = sdSizeMB;
  d["sd"]["files"] = sdCount;
  d["bigCover"] = (bigLen > 0 && bigIdStored == np.coverId);
  d["chip"]["model"] = ESP.getChipModel();
  d["chip"]["rev"]   = ESP.getChipRevision();
  d["chip"]["cores"] = ESP.getChipCores();
  d["chip"]["sdk"]   = ESP.getSdkVersion();
  d["reset"]         = resetReasonText();
  const diag::Heap hp = diag::snap();
  d["heapInfo"]["total"]   = ESP.getHeapSize();
  d["heapInfo"]["minFree"] = ESP.getMinFreeHeap();
  d["heapInfo"]["fragPct"] = diag::fragPct(hp);
  d["flash"]["size"]       = ESP.getFlashChipSize();
  d["flash"]["mhz"]        = ESP.getFlashChipSpeed() / 1000000UL;
  d["flash"]["sketch"]     = sketchSize();
  d["flash"]["freeSketch"] = ESP.getFreeSketchSpace();
  d["wifi"]["ssid"]        = WiFi.SSID();
  d["wifi"]["channel"]     = WiFi.channel();
  d["loop"]["avgUs"]       = loopStat.avgUs;
  d["loop"]["worstUs"]     = loopStat.worstUs;
  d["loop"]["hz"]          = loopStat.hz;
  d["loop"]["slow"]        = loopStat.slowLast;
  d["loop"]["slowTotal"]   = loopStat.slowTotal;
  d["stackFree"]           = (uint32_t)uxTaskGetStackHighWaterMark(nullptr);
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

void handleSdClear() {
  sdClear();
  server.send(200, "application/json", "{\"ok\":true}");
}

static void applyNews(JsonDocument& d) {
  idleData.newsCount = 0;
  for (int i = 0; i < 10; i++) { idleData.newsMeta[i].desc = ""; idleData.newsMeta[i].when = ""; idleData.newsMeta[i].src = ""; }
  JsonArray items = d["newsItems"].as<JsonArray>();
  if (!items.isNull() && items.size() > 0) {
    for (JsonObject it : items) {
      if (idleData.newsCount >= 10) break;
      String t = cleanUTF8(String((const char*)(it["t"] | "")));
      if (!t.length()) continue;
      const int k = idleData.newsCount++;
      idleData.news[k] = t;
      String desc = cleanUTF8(String((const char*)(it["d"] | "")));
      if (desc.length() > NEWS_DESC_MAX) { size_t n = NEWS_DESC_MAX; while (n && ((uint8_t)desc[n] & 0xC0) == 0x80) n--; desc.remove(n); }
      idleData.newsMeta[k].desc = desc;
      idleData.newsMeta[k].when = cleanUTF8(String((const char*)(it["p"] | "")));
      idleData.newsMeta[k].src  = cleanUTF8(String((const char*)(it["s"] | "")));
    }
  } else {
    JsonArray arr = d["news"].as<JsonArray>();
    for (JsonVariant v : arr) {
      if (idleData.newsCount >= 10) break;
      idleData.news[idleData.newsCount++] = cleanUTF8(v.as<String>());
    }
  }
}

// Copie du dernier envoi sur la carte SD : les actualites sont la des le demarrage.
static const char* NEWS_FILE = "/np_news.json";
static void newsSave(const String& body) {
  if (!sdOk || !cfg.sdCache || !idleData.newsCount) return;
  sdBus();
  if (File f = SD.open(NEWS_FILE, FILE_WRITE)) { f.print(body); f.close(); }
}
static void newsLoad() {
  if (!sdOk || !cfg.sdCache) return;
  sdBus();
  if (File f = SD.open(NEWS_FILE, FILE_READ)) {
    JsonDocument d;
    if (f.size() < 24000 && !deserializeJson(d, f)) { applyNews(d); buildNewsTicker(); }
    f.close();
  }
}

void handleIdle() {
  diag::HeapScope hs("rss-parse");
  JsonDocument d;
  if (!server.hasArg("plain") || deserializeJson(d, server.arg("plain"))) {
    server.send(400, "application/json", "{\"ok\":false}");
    return;
  }

  idleData.temp        = d["temp"]        | 0.0f;
  idleData.feelsLike   = d["feelsLike"]   | 0.0f;
  idleData.humidity    = d["humidity"]    | 0.0f;
  idleData.uvIndex     = d["uvIndex"]     | -1.0f;
  idleData.weatherCode = d["weatherCode"] | -1;
  idleData.description = cleanUTF8((const char*)(d["description"] | ""));
  idleData.windSpeed   = d["windSpeed"]   | 0.0f;
  idleData.location    = cleanUTF8((const char*)(d["location"]    | ""));
  idleData.sunrise     = (const char*)(d["sunrise"]     | "");
  idleData.sunset      = (const char*)(d["sunset"]      | "");
  bool hwField = d["hasWeather"] | false;
  idleData.hasData     = hwField || idleData.weatherCode >= 0;

  applyNews(d);
  newsSave(server.arg("plain"));

  Serial.printf("[idle] temp=%.1f code=%d hasData=%d loc=%s news=%d\n",
    idleData.temp, idleData.weatherCode, (int)idleData.hasData,
    idleData.location.c_str(), idleData.newsCount);

  buildNewsTicker();
  if (cur == SCR_WAIT) idleDrawn = false;
  else if (cur == SCR_IDLE_WX && wxDetailDay < 0) paintAll();
  else if (cur == SCR_IDLE_NEWS) {
    if (newsDetailIdx < 0) paintAll();
    else if (newsDetailIdx >= idleData.newsCount || idleData.news[newsDetailIdx] != newsDetailTitle) { newsDetailIdx = -1; paintAll(); }
  }

  server.send(200, "application/json", "{\"ok\":true}");
}
