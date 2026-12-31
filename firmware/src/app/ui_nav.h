// Navigation : quel ecran dessiner, et que faire d'un appui ou d'un balayage
#pragma once

static void sceneWifi(Canvas& g) {
  g.glass(30, 40, 260, 166, 22);
  for (int i = 0; i < 5; i++) {
    const float h = 7 + 12 * (0.5f + 0.5f * sinf(millis() / 260.0f + i * 1.3f));
    g.line(136 + i * 12, 82 - h, 136 + i * 12, 82 + h, 6, accentText);
  }
  g.text(160, 122, "Now Playing", F_H, INK, 256, CENTER);
  if (portalActive) {
    g.text(160, 150, "Configuration du Wi-Fi", F_B, accentText, 256, CENTER);
    g.text(160, 170, "Connecte-toi à " PORTAL_SSID, F_M, INK, DIM, CENTER, 240);
    g.text(160, 188, "puis ouvre 192.168.4.1", F_M, INK, DIM, CENTER);
  } else {
    g.text(160, 150, "Connexion au Wi-Fi...", F_B, accentText, 256, CENTER);
    g.text(160, 170, wifiSsid.length() ? wifiSsid.c_str() : "Aucun réseau", F_M, INK, DIM, CENTER, 240);
    if (wifiError.length()) g.text(160, 188, wifiError.c_str(), F_M, BAD, 256, CENTER, 240);
  }
  g.text(160, 224, "v" FW_VERSION, F_S, INK, FAINT, CENTER);
}

static void sceneDraw(Canvas& g) {
  if (otaScreen) { sceneOta(g); return; }
  switch (cur) {
    case SCR_WAIT:      sceneHome(g); break;
    case SCR_PLAY:      if (fullCover) sceneCover(g); else if (vizMode) sceneViz(g); else if (lyricFull) sceneLyrics(g); else scenePlay(g); break;
    case SCR_IDLE_WX:   sceneWeather(g); break;
    case SCR_IDLE_NEWS: sceneNews(g); break;
    case SCR_RECENT:    sceneRecent(g); break;
    case SCR_APPS:      sceneApps(g); break;
    case SCR_STATS:     sceneStats(g); break;
    case SCR_CALENDAR:  sceneCalendar(g); break;
    case SCR_TIMER:     sceneTimer(g); break;
    case SCR_SKY:       sceneSky(g); break;
    case SCR_SERVER:    sceneServer(g); break;
    case SCR_GALLERY:   sceneGallery(g); break;
    case SCR_CLOCK:     sceneClock(g); break;
    case SCR_CAL:       sceneCal(g); break;
    default:            sceneWifi(g);
  }
}

static bool onSubScreen() { return cur >= SCR_IDLE_WX; }
static void goHome() { leavePage(); forcedIdle = hasTrack; idleDrawn = false; cur = SCR_WAIT; }

// ---- page de veille : choisie dans l'appli, affichee quand rien ne joue et que personne ne touche l'ecran
static Screen standbyScr = SCR_NONE;   // page ouverte par la veille, SCR_NONE sinon
static bool inStandby() { return standbyScr != SCR_NONE && cur == standbyScr; }
static bool musicOn() { return hasTrack && np.state == "playing" && millis() - lastRx < IDLE_TIMEOUT_MS; }
static bool standbyReady() { return cfg.standby && (cfg.standby != 1 || (srv.on && srv.name[0] && !srvStale())); }
static void tickStandby() {
  static uint32_t homeMs = 0;
  if (inStandby()) {
    if (musicOn()) { standbyScr = SCR_NONE; leavePage(); forcedIdle = false; cur = SCR_NONE; }
    else if (standbyNow || !standbyReady()) { standbyScr = SCR_NONE; goHome(); homeMs = millis(); }
    return;
  }
  standbyScr = SCR_NONE;
  if (cur != SCR_WAIT || musicOn()) { homeMs = millis(); if (!standbyReady()) standbyNow = false; return; }
  if (!standbyReady() || !idleDrawn || zonePressed != Z_NONE) return;
  if (!standbyNow && millis() - max(homeMs, (uint32_t)lastTouchMs) < cfg.standbySec * 1000UL) return;
  standbyNow = false;
  srvTab = 0; srvProj = -1;
  if (cfg.standby == 4) { leavePage(); openGallery(); }
  else openPage(cfg.standby == 1 ? SCR_SERVER : cfg.standby == 2 ? SCR_CLOCK : SCR_SKY);
  standbyScr = cur;
}
static bool extraPage() { return cur >= SCR_STATS && cur <= SCR_CLOCK; }
static void goMusic() { if (!hasTrack) return; forcedIdle = false; pausedSince = np.state == "paused" ? millis() : 0; cur = SCR_NONE; }
static void openWeather() { wxDetailDay = -1; go(SCR_IDLE_WX); }
static void openNews() { newsDetailIdx = -1; go(SCR_IDLE_NEWS); }
static void sendCmd(const char* c) { pendingCmd = c; cmdMs = millis(); }
static void showVolume() { volToastUntil = millis() + 4000; volToastDirty = true; }
static void closeOverlay() { if (fullCover) bigRelease(); fullCover = vizMode = lyricFull = false; showPlay(); }

static void goBack() {
  if (cur == SCR_SERVER && srvProj >= 0) { srvProj = -1; paintAll(); return; }
  if (inStandby()) { goHome(); return; }
  if (cur == SCR_IDLE_WX && wxDetailDay >= 0)          { wxDetailDay = -1; paintAll(); }
  else if (cur == SCR_IDLE_NEWS && newsDetailIdx >= 0) { newsDetailIdx = -1; paintAll(); }
  else if (extraPage())                                openPage(SCR_APPS);
  else                                                 goHome();
}

static void onTap(int z) {
  const int item = z - Z_ITEM0;
  if (z == Z_BACK) { goBack(); return; }
  switch (cur) {
    case SCR_WAIT:
      if (z == Z_TICKER || z == Z_DOCK2) openNews();
      else if (z == Z_DOCK0 || (z == Z_MINI && hasTrack)) goMusic();
      else if (z == Z_WX || z == Z_DOCK1 || z == Z_MINI) openWeather();
      else if (z == Z_DOCK3) openRecent();
      else if (z == Z_DOCK4) go(SCR_APPS);
      else if (z == Z_CLOCK) go(SCR_CLOCK);
      break;
    case SCR_PLAY:
      if (fullCover || vizMode || lyricFull) { closeOverlay(); break; }
      if (z == Z_PREV) sendCmd("prev");
      else if (z == Z_PLAY) sendCmd("toggle");
      else if (z == Z_NEXT) sendCmd("next");
      else if (z == Z_COVER)  { fullCover = true; showCover(); }
      else if (z == Z_VIZ)    { vizMode = true; memset(vzH, 0, sizeof(vzH)); memset(vzPeak, 0, sizeof(vzPeak)); vzIdle = false; paintAll(); }
      else if (z == Z_LYRICS) { lyricFull = true; lyricPage = 0; lyricPageMs = millis(); paintAll(); }
      else if (z == Z_HOME) goHome();
      else if (z == Z_VOL)  { if (volToastUntil) volToastUntil = 1; else showVolume(); }
      else if (z == Z_VDOWN) { sendCmd("voldown"); showVolume(); }
      else if (z == Z_VUP)   { sendCmd("volup"); showVolume(); }
      else if (z == Z_VMUTE) { sendCmd("mute"); showVolume(); }
      break;
    case SCR_IDLE_WX:
      if (z == Z_ANY) goBack();
      else if (z >= Z_TAB0 && z <= Z_TAB2) { if (wxTab != z - Z_TAB0) { wxTab = z - Z_TAB0; paintBand(112, 128); } }
      else if (item >= 0) { wxDetailDay = item; paintAll(); }
      break;
    case SCR_IDLE_NEWS:
      if (z == Z_ANY) goBack(); else if (item >= 0 && item < idleData.newsCount) openArticle(item);
      break;
    case SCR_APPS:
      if (item == 0) openStats();
      else if (item == 1) { calOff = 0; go(SCR_CALENDAR); }
      else if (item == 2) go(SCR_TIMER);
      else if (item == 3) go(SCR_SKY);
      else if (item == 4) openGallery();
      else if (item == 5) go(SCR_CLOCK);
      else if (item == 6) { srvProj = -1; go(SCR_SERVER); }
      break;
    case SCR_SERVER:
      if (srvProj < 0 && srvTab == 1 && item >= 0 && item < srv.nProj) { srvProj = item; paintAll(); }
      else if (z >= Z_TAB0 && z <= Z_TAB2 && srvTab != z - Z_TAB0) { srvTab = z - Z_TAB0; paintBand(38, 202); } break;
    case SCR_CALENDAR: if (item == 0 || item == 1) { calOff += item ? 1 : -1; paintAll(); } break;
    case SCR_TIMER:
      if (item >= 0) timerTap(item);
      else if (z >= Z_TAB0 && z <= Z_TAB2 && tmTab != z - Z_TAB0) { tmTab = z - Z_TAB0; alarmMs = 0; paintAll(); }
      break;
    case SCR_GALLERY: case SCR_CLOCK: goBack(); break;
    default: break;
  }
}

static void onSwipe(int dx, int dy) {
  const bool horiz = abs(dx) > abs(dy);
  const int d = dx < 0 ? 1 : -1;   // vers la gauche : page suivante
  if (cur == SCR_PLAY) {
    if (fullCover || vizMode || lyricFull) closeOverlay();
    else if (horiz) sendCmd(d > 0 ? "next" : "prev");
    else { sendCmd(dy < 0 ? "volup" : "voldown"); showVolume(); }
    return;
  }
  if (!horiz) return;
  if (cur == SCR_WAIT) { if (d > 0) openWeather(); else goMusic(); }
  else if (cur == SCR_IDLE_WX && wxDetailDay >= 0) { const int n = wxDetailDay + d; if (n < 0 || n >= dayCount()) goBack(); else { wxDetailDay = n; paintAll(); } }
  else if (cur == SCR_IDLE_WX)  { if (d < 0 && wxTab == 0) goHome(); else if (wxTab + d <= 2) { wxTab += d; paintBand(112, 128); } }
  else if (cur == SCR_IDLE_NEWS && newsDetailIdx >= 0) { const int n = newsDetailIdx + d; if (n < 0 || n >= min(idleData.newsCount, 5)) goBack(); else openArticle(n); }
  else if (cur == SCR_RECENT)   { if (d < 0 && histPage == 0) goHome(); else recentPage(d); }
  else if (cur == SCR_CALENDAR) { calOff += d; paintAll(); }
  else if (cur == SCR_SERVER && srvProj >= 0) { if (srvProj + d < 0) goBack(); else if (srvProj + d < srv.nProj) { srvProj += d; paintAll(); } }
  else if (cur == SCR_SERVER)   { if (d < 0 && !srvTab) goBack(); else if (srvTab + d <= 2) { srvTab += d; paintBand(38, 202); } }
  else if (cur == SCR_GALLERY)  galStep(d);
  else if (cur == SCR_TIMER)    { if (d < 0 && tmTab == 0) goBack(); else if (tmTab + d <= 2) { tmTab += d; alarmMs = 0; paintAll(); } }
  else if (cur != SCR_CAL && d < 0) goBack();
}

static void handleCalibrate() { leavePage(); fullCover = vizMode = lyricFull = false; server.send(200, "application/json", "{\"ok\":true}"); openCalib(); }

static void seekTo(int x, bool send) {
  if (np.duration <= 0) return;
  basePos = constrain((x - 24) / 272.0f, 0.0f, 1.0f) * np.duration; baseMs = millis();
  paint(14, seekY() + 4, 292, 31);
  if (send) { char b[20]; snprintf(b, sizeof(b), "seek:%.1f", basePos); sendCmd(b); }
}

static void handleTouch() {
  static int  zDown = Z_NONE;
  static bool ignore = false, stepped = false;
  static uint32_t downAt = 0, repeatAt = 0;
  static Screen scr = SCR_NONE;
  auto press = [](int z) { if (z == zonePressed) return; const int old = zonePressed; zonePressed = z; paintZone(old); paintZone(z); };
  const auto repeats = [](int z) { return cur == SCR_TIMER && tmTab == 0 && !alarmMs && (z == Z_ITEM0 || z == Z_ITEM2); };
  TouchEv e;
  while (xQueueReceive(touchQ, &e, 0)) {
    if (e.kind == T_DOWN) {
      ignore = (int32_t)(e.downMs - uiShownMs) < 0;   // appui commence avant que cette page soit visible
      if (ignore) continue;
      zDown = zoneAt(e.x, e.y); scr = cur; downAt = repeatAt = millis(); stepped = false;
      if (zDown == Z_SEEK) seekTo(e.x, false);
      else if (zDown != Z_ANY && zDown != Z_NONE) press(zDown);
    } else if (ignore || scr != cur) {
      if (e.kind == T_UP) { ignore = false; zDown = Z_NONE; }
    } else if (e.kind == T_MOVE) {
      if (zDown == Z_SEEK) seekTo(e.x, false);
      else if (abs(e.x - e.sx) > 24 || abs(e.y - e.sy) > 24) press(Z_NONE);
    } else {
      const int dx = e.x - e.sx, dy = e.y - e.sy, z = zDown;
      zDown = Z_NONE;
      press(Z_NONE);
      if (cur == SCR_CAL) { if (abs(dx) + abs(dy) < 40) calTap(e.rx, e.ry); }
      else if (z == Z_SEEK) seekTo(e.x, true);
      else if (stepped) {}   // deja pris en compte par l'appui long
      else if (abs(dx) >= 45 || abs(dy) >= 45) onSwipe(dx, dy);
      else if (z != Z_NONE) onTap(z);
    }
  }
  if (zDown == Z_NONE || zonePressed != zDown || scr != cur) return;
  if (repeats(zDown) && millis() - downAt > 450 && millis() - repeatAt > 130) { repeatAt = millis(); stepped = true; const int z = zDown; timerTap(z - Z_ITEM0); zonePressed = z; }
  else if (zDown == Z_CLOCK && cur == SCR_WAIT && millis() - downAt > 2000) { zDown = Z_NONE; openCalib(); }
}

static void tickScreen() {
  switch (cur) {
    case SCR_PLAY: tickPlay(); break;
    case SCR_WAIT:
      if (trackDirty || coverDirty || stateDirty) { trackDirty = coverDirty = stateDirty = false; idleDrawn = false; }
      if (!idleDrawn) coverRefresh();
      tickHome();
      break;
    case SCR_NONE: case SCR_WIFI: { static uint32_t t = 0; if (millis() - t >= 60) { t = millis(); paint(128, 58, 64, 48); } } break;
    default: tickExtra();
  }
  tickCountdowns();
  tickStandby();
  // Une page de lecture oubliee revient a l'accueil ; horloge, galerie et minuteur sont faits pour rester.
  const bool stays = cur == SCR_SERVER || cur == SCR_CLOCK || cur == SCR_GALLERY || cur == SCR_TIMER;
  if (onSubScreen() && !stays && !inStandby() && millis() - max((uint32_t)lastTouchMs, uiShownMs) > 120000UL) goHome();
}

#ifdef NPH_DEBUG
static void handleDbgHist() {   // ?add=titre : ajoute une ligne de test ; ?del=1 : efface le journal
  sdBus();
  if (server.hasArg("del")) SD.remove(HIST_FILE);
  else if (File f = SD.open(HIST_FILE, FILE_APPEND)) { f.printf("%u\t%s\t%s\tArtiste\n", (unsigned)time(nullptr), np.coverId.c_str(), server.arg("add").c_str()); f.close(); }
  server.send(200, "text/plain", SD.exists(HIST_FILE) ? "present" : "absent");
}
// Build de mise au point : capture d'ecran et doigt simule, pour verifier l'interface sans camera.
static void handleShot() {
  WiFiClient c = server.client();
  server.setContentLength(SCR_W * SCR_H * 2);
  server.send(200, "application/octet-stream", "");
  compose(0, 0, SCR_W, SCR_H, sceneDraw, [&](const uint16_t* l, int) { c.write((const uint8_t*)l, SCR_W * 2); });
}
static void handleInject() {
  injX = server.arg("x").toInt(); injY = server.arg("y").toInt();
  injX2 = server.hasArg("x2") ? server.arg("x2").toInt() : (int)injX; injY2 = server.hasArg("y2") ? server.arg("y2").toInt() : (int)injY;
  injT0 = millis(); injDur = server.hasArg("ms") ? server.arg("ms").toInt() : 60;
  server.send(200, "text/plain", "ok");
}
#endif
