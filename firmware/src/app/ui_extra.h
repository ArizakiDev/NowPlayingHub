// Pages supplementaires : lanceur, statistiques, calendrier, minuteur, ciel, galerie, horloge
#pragma once

static void leavePage();
static uint32_t extraSec = 0;   // derniere seconde affichee, pour les pages qui vivent

// ---- lanceur
static void appIcon(Canvas& g, int i, float x, float y) {
  switch (i) {
    case 0: for (int k = 0; k < 4; k++) { static const uint8_t H[4] = { 10, 18, 13, 24 }; g.fill(x - 15 + k * 8, y + 12 - H[k], 6, H[k], 2, k == 3 ? accentText : INK); } break;
    case 1: g.fill(x - 14, y - 11, 28, 25, 5, INK); g.fill(x - 14, y - 11, 28, 8, 4, accentText); for (int k = 0; k < 6; k++) g.fill(x - 9 + (k % 3) * 7, y + 1 + (k / 3) * 6, 4, 4, 1, NIGHT, 190); break;
    case 2: g.ring(x, y + 2, 13, 3, INK); g.line(x, y + 2, x + 5, y - 3, 2.6f, accentText); g.line(x - 3, y - 14, x + 3, y - 14, 3, INK); break;
    case 3: g.circle(x - 4, y + 2, 9, AMBER); g.moon(x + 9, y - 4, 9, INK); break;
    case 4: g.fill(x - 15, y - 11, 30, 24, 5, INK); g.circle(x - 7, y - 4, 3, accentText); g.tri(x - 12, y + 10, x - 3, y, x + 6, y + 10, NIGHT, 200); g.tri(x, y + 10, x + 6, y + 3, x + 12, y + 10, NIGHT, 160); break;
    default: g.ring(x, y, 14, 3, INK); g.line(x, y - 7, x, y, 2.8f, INK); g.line(x, y, x + 5, y + 4, 2.8f, accentText);
  }
}
static void sceneApps(Canvas& g) {
  static const char* const N[6] = { "Statistiques", "Calendrier", "Minuteur", "Ciel", "Galerie", "Horloge" };
  header(g, "Pages");
  const bool sv = srv.on;   // tuile large du serveur, seulement s'il est renseigne dans l'appli
  if (sv) {
    char b[48], c[16];
    RGB col; const char* st = srvState(col);
    g.glass(10, 41, 300, 54, 18);
    g.fill(26, 54, 26, 12, 4, INK); g.fill(26, 69, 26, 12, 4, INK);
    g.circle(46, 60, 2.2f, col); g.circle(46, 75, 2.2f, col);
    g.text(64, 60, srv.name[0] ? srv.name : "Serveur", F_B, INK, 256, LEFT, 130);
    g.text(64, 78, st, F_S, INK, DIM);
    if (srv.name[0]) {
      sprintf(b, "%d %%", (int)lroundf(srv.cpu)); g.text(222, 60, b, F_B, INK, 256, CENTER); g.text(222, 78, "Proc.", F_S, INK, DIM, CENTER);
      sprintf(c, "%d %%", srv.ramT > 0 ? (int)lroundf(srv.ramU * 100 / srv.ramT) : 0); g.text(276, 60, c, F_B, INK, 256, CENTER); g.text(276, 78, "Mém.", F_S, INK, DIM, CENTER);
    }
    zone(g, Z_ITEM0 + 6, 10, 41, 300, 54, 18);
  }
  for (int i = 0; i < 6; i++) {
    const int h = sv ? 64 : 92, x = 10 + (i % 3) * 102, y = sv ? 101 + (i / 3) * 70 : 42 + (i / 3) * 98;
    g.glass(x, y, 96, h, 18);
    appIcon(g, i, x + 48, y + (sv ? 24 : 38));
    g.text(x + 48, y + h - (sv ? 14 : 18), N[i], F_B, INK, 256, CENTER, 90);
    zone(g, Z_ITEM0 + i, x, y, 96, h, 18);
  }
}

// ---- statistiques d'ecoute (journal de la carte SD)
struct ArtistCount { char name[34]; uint16_t n; };
static const int ART_N = 48;
static struct { uint16_t day[7], total; ArtistCount top[4]; uint8_t nTop; } stats;
static int dayNumber(time_t t) { struct tm m; localtime_r(&t, &m); m.tm_hour = 12; m.tm_min = m.tm_sec = 0; m.tm_isdst = -1; return (int)(mktime(&m) / 86400); }

static void statsLoad() {
  memset(&stats, 0, sizeof(stats));
  if (!sdOk || !cfg.sdCache) return;
  ArtistCount* tab = (ArtistCount*)calloc(ART_N, sizeof(ArtistCount));
  if (!tab) return;
  int n = 0;
  const int today = dayNumber(time(nullptr));
  sdBus();
  if (File f = SD.open(HIST_FILE, FILE_READ)) {
    if (f.size() > 60000) { f.seek(f.size() - 60000); f.readStringUntil('\n'); }   // environ les 700 dernieres ecoutes
    char line[320];
    while (f.available()) {
      const int len = f.readBytesUntil('\n', line, sizeof(line) - 1);
      line[len] = 0;
      const char* art = strrchr(line, '\t');
      const int ago = today - dayNumber(strtoul(line, nullptr, 10));
      if (!art || ago < 0) continue;
      stats.total++;
      if (ago < 7) stats.day[6 - ago]++;
      char name[34]; strlcpy(name, art + 1, sizeof(name));
      for (int k = strlen(name); k && ((uint8_t)name[k - 1] & 0xC0) == 0x80 && k == (int)sizeof(name) - 1; ) name[--k] = 0;
      int i = 0;
      while (i < n && strcmp(tab[i].name, name)) i++;
      if (i == n) { if (n == ART_N) continue; strcpy(tab[n++].name, name); }
      tab[i].n++;
    }
    f.close();
  }
  touchBus();
  std::sort(tab, tab + n, [](const ArtistCount& a, const ArtistCount& b) { return a.n > b.n; });
  stats.nTop = min(n, 4);
  memcpy(stats.top, tab, stats.nTop * sizeof(*tab));
  free(tab);
}
static void sceneStats(Canvas& g) {
  char b[40];
  header(g, "Statistiques");
  if (!stats.total) {
    g.glass(10, 84, 300, 72, 18);
    g.text(160, 110, sdOk && cfg.sdCache ? "Pas encore d'écoute" : "Carte SD absente ou désactivée", F_B, INK, 256, CENTER, 280);
    g.text(160, 131, sdOk && cfg.sdCache ? "Compte dès 15 s d'écoute" : "Active le cache SD dans l'appli PC", F_M, INK, DIM, CENTER, 280);
    return;
  }
  sprintf(b, "%u titres", (unsigned)stats.total);
  g.text(306, 20, b, F_B, INK, DIM, RIGHT);
  g.glass(10, 41, 300, 92, 18);
  int top = 1; for (int v : stats.day) top = max(top, v);
  struct tm t; timeNow(&t);
  for (int i = 0; i < 7; i++) {
    const int x = 22 + i * 41, h = max(3, stats.day[i] * 44 / top);
    g.fill(x, 114 - h, 30, h, 6, i == 6 ? accentText : INK, i == 6 ? 256 : 110);
    sprintf(b, "%u", (unsigned)stats.day[i]);
    if (stats.day[i]) g.text(x + 15, 106 - h, b, F_S, INK, 256, CENTER);
    g.text(x + 15, 124, i == 6 ? "Auj." : DAY_S[(t.tm_wday + 1 + i) % 7], F_S, INK, i == 6 ? 256 : DIM, CENTER);
  }
  g.glass(10, 139, 300, 95, 18);
  for (int i = 0; i < stats.nTop; i++) {
    const int y = 152 + i * 22;
    g.text(24, y, stats.top[i].name, i ? F_M : F_B, INK, i ? 220 : 256, LEFT, 146);
    bar(g, 180, y - 3, 88, 6, (float)stats.top[i].n / stats.top[0].n, accentText);
    sprintf(b, "%u", (unsigned)stats.top[i].n);
    g.text(298, y, b, F_B, INK, 256, RIGHT);
  }
}

// ---- calendrier
static int calOff = 0;
static void sceneCalendar(Canvas& g) {
  struct tm now, m; timeNow(&now);
  m = now; m.tm_mday = 1; m.tm_mon += calOff; m.tm_hour = 12; m.tm_isdst = -1; mktime(&m);
  char b[32];
  sprintf(b, "%s %d", MONTHS[m.tm_mon], m.tm_year + 1900);
  if ((uint8_t)b[0] < 0x80) b[0] = toupper(b[0]); else if ((uint8_t)b[1] == 0xA9) b[1] = (char)0x89;   // d'abord sans accent
  header(g, b, 170);
  for (int k = 0; k < 2; k++) {
    const int x = 236 + k * 38, s = k ? 1 : -1;
    g.glass(x, 5, 34, 30, 15);
    g.line(x + 17 - 3 * s, 14, x + 17 + 3 * s, 20, 2.4f, INK); g.line(x + 17 + 3 * s, 20, x + 17 - 3 * s, 26, 2.4f, INK);
    zone(g, Z_ITEM0 + k, x, 5, 34, 30, 15);
  }
  g.glass(10, 41, 300, 193, 18);
  const int first = (m.tm_wday + 6) % 7;   // lundi en premier
  struct tm e = m; e.tm_mon++; e.tm_mday = 0; mktime(&e);
  const int days = e.tm_mday, rows = (first + days + 6) / 7, pitch = rows > 5 ? 27 : 32;
  for (int i = 0; i < 7; i++) g.text(37 + i * 41, 55, DAY_S[(i + 1) % 7], F_S, INK, i > 4 ? FAINT : DIM, CENTER);
  for (int d = 1; d <= days; d++) {
    const int k = first + d - 1, cx = 37 + (k % 7) * 41, cy = 80 + (k / 7) * pitch;
    const bool today = calOff == 0 && d == now.tm_mday;
    if (today) g.tinted(cx - 16, cy - 12, 32, 24, 12, accent, 235);
    sprintf(b, "%d", d);
    g.text(cx, cy, b, today ? F_B : F_M, today ? accentInk : INK, today ? 256 : k % 7 > 4 ? FAINT + 20 : 236, CENTER);
  }
}

// ---- minuteur, chronometre, focus (25 min de travail, 5 min de pause)
struct Countdown { uint32_t total, left, end; bool run; };
static Countdown cdTimer = { 300000, 300000, 0, false }, cdFocus = { 1500000, 1500000, 0, false };
static uint32_t swAcc = 0, swStart = 0;
static bool     swRun = false, focusBreak = false;
static uint8_t  tmTab = 0;

static uint32_t cdLeft(const Countdown& c) { return c.run ? ((int32_t)(c.end - millis()) > 0 ? c.end - millis() : 0) : c.left; }
static void cdToggle(Countdown& c) {
  if (c.run) { c.left = cdLeft(c); c.run = false; }
  else { if (!c.left) c.left = c.total; c.end = millis() + c.left; c.run = true; }
}
static uint32_t swNow() { return swAcc + (swRun ? millis() - swStart : 0); }
static const char* leftTxt(char* b, uint32_t ms) { const uint32_t s = (ms + 999) / 1000; sprintf(b, "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60)); return b; }

static void sceneTimer(Canvas& g) {
  static const char* const T[3] = { "Minuteur", "Chrono", "Focus" };
  char b[16];
  header(g, T[tmTab]);
  tabs(g, T, tmTab);
  g.glass(10, 41, 300, 104, 20);
  const char* L[3] = { "– 1 min", "Démarrer", "+ 1 min" };
  bool run = false;
  if (tmTab == 1) {
    const uint32_t ms = swNow(), s = ms / 1000;
    sprintf(b, "%02u:%02u", (unsigned)(s / 60 % 100), (unsigned)(s % 60));
    g.text(148, 84, b, F_C, INK, 256, CENTER);
    sprintf(b, ",%u", (unsigned)(ms / 100 % 10));
    g.text(228, 95, b, F_H, INK, DIM);
    bar(g, 40, 126, 240, 5, s % 60 / 60.0f, accentText);
    run = swRun; L[0] = "À zéro"; L[2] = nullptr;
  } else {
    const Countdown& c = tmTab ? cdFocus : cdTimer;
    const uint32_t l = cdLeft(c);
    if (alarmMs) g.fill(10, 41, 300, 104, 20, accent, 150);
    g.text(160, tmTab ? 78 : 84, leftTxt(b, alarmMs ? 0 : l), F_C, alarmMs ? accentInk : INK, 256, CENTER);
    if (tmTab == 2) g.text(160, 112, focusBreak ? "Pause" : "Concentration", F_B, accentText, 256, CENTER);
    bar(g, 40, 126, 240, 5, alarmMs ? 1 : c.total ? 1 - (float)l / c.total : 0, accentText);
    run = c.run;
    if (tmTab == 2) { L[0] = "À zéro"; L[2] = "Passer"; }
  }
  if (alarmMs) { L[0] = L[2] = nullptr; L[1] = "Arrêter"; } else if (run) L[1] = "Pause";
  for (int i = 0; i < 3; i++) {
    if (!L[i]) continue;
    const int x = 10 + i * 102;
    if (i == 1) g.tinted(x, 153, 96, 44, 22, INK, 232); else g.glass(x, 153, 96, 44, 22);
    g.text(x + 48, 175, L[i], F_B, i == 1 ? NIGHT : INK, 256, CENTER);
    zone(g, Z_ITEM0 + i, x, 153, 96, 44, 22);
  }
}
static void timerTap(int i) {
  if (alarmMs) { alarmMs = 0; paintAll(); return; }
  Countdown& c = tmTab == 2 ? cdFocus : cdTimer;
  if (tmTab == 1) {
    if (i == 0) { swAcc = 0; swStart = millis(); }
    else if (swRun) { swAcc = swNow(); swRun = false; } else { swStart = millis(); swRun = true; }
  } else if (i == 1) cdToggle(c);
  else if (tmTab == 2) {
    if (i == 2) focusBreak = !focusBreak; else focusBreak = false;
    c = { focusBreak ? 300000u : 1500000u, focusBreak ? 300000u : 1500000u, 0, false };
  } else {
    int32_t l = (int32_t)((cdLeft(c) + 999) / 60000 * 60000) + (i ? 60000 : -60000);
    l = constrain(l, 60000, 99 * 60000);
    c.total = c.left = l; if (c.run) c.end = millis() + l;
  }
  paintBand(38, 164);
}
// Tourne meme quand la page est fermee : a la fin, le minuteur s'affiche et la LED clignote.
static void tickCountdowns() {
  for (int k = 0; k < 2; k++) {
    Countdown& c = k ? cdFocus : cdTimer;
    if (!c.run || cdLeft(c)) continue;
    c.run = false;
    if (k) { focusBreak = !focusBreak; c = { focusBreak ? 300000u : 1500000u, focusBreak ? 300000u : 1500000u, 0, false }; } else c.left = c.total;
    alarmMs = millis(); if (!alarmMs) alarmMs = 1;
    lastTouchMs = millis();   // rallume l'ecran s'il etait attenue
    tmTab = k ? 2 : 0;
    fullCover = vizMode = lyricFull = false;
    leavePage(); go(SCR_TIMER);
  }
  if (alarmMs && millis() - alarmMs > 60000) { alarmMs = 0; if (cur == SCR_TIMER) paintAll(); }
}
static bool anyCountdown() { return cdTimer.run || cdFocus.run; }

// ---- soleil et lune
static float moonPhase(time_t t) {   // 0 nouvelle, 0,5 pleine
  const double d = (t - 947182440.0) / 86400.0 / 29.530588853;   // nouvelle lune du 6 janvier 2000, 18:14 UTC
  return (float)(d - floor(d));
}
static int hm(const String& s) { return s.length() >= 5 ? s.substring(0, 2).toInt() * 60 + s.substring(3, 5).toInt() : -1; }
static void sceneSky(Canvas& g) {
  struct tm t; timeNow(&t);
  char b[48];
  header(g, "Ciel");
  g.glass(10, 41, 300, 108, 18);
  const int sr = hm(idleData.sunrise), ss = hm(idleData.sunset), now = t.tm_hour * 60 + t.tm_min;
  if (sr >= 0 && ss > sr) {
    const float f = constrain((float)(now - sr) / (ss - sr), 0.0f, 1.0f);
    float px = 0, py = 0;
    for (int i = 0; i <= 28; i++) {
      const float u = i / 28.0f, x = 50 + u * 220, y = 122 - sinf(u * PI) * 62;
      if (i) g.line(px, py, x, y, 2.2f, u <= f ? AMBER : INK, u <= f ? 256 : 70);
      px = x; py = y;
    }
    g.fill(28, 122, 264, 1, 0, INK, 70);
    const bool day = now >= sr && now <= ss;
    if (day) { const float x = 50 + f * 220, y = 122 - sinf(f * PI) * 62; g.circle(x, y, 13, AMBER, 70); g.circle(x, y, 8, AMBER); }
    const int left = day ? ss - now : (sr - now + 1440) % 1440;
    sprintf(b, day ? "Coucher dans %dh%02d" : "Lever dans %dh%02d", left / 60, left % 60);
    g.text(160, 94, b, F_B, INK, 256, CENTER);
    sprintf(b, "%dh%02d de jour", (ss - sr) / 60, (ss - sr) % 60);
    g.text(160, 111, b, F_S, INK, DIM, CENTER);
    g.text(50, 135, idleData.sunrise.c_str(), F_B, AMBER, 256, CENTER);
    g.text(270, 135, idleData.sunset.c_str(), F_B, AMBER, 256, CENTER);
  } else g.text(160, 95, "En attente de la météo...", F_M, INK, DIM, CENTER);

  g.glass(10, 155, 300, 79, 18);
  static const char* const P[8] = { "Nouvelle lune", "Premier croissant", "Premier quartier", "Lune gibbeuse", "Pleine lune", "Lune gibbeuse", "Dernier quartier", "Dernier croissant" };
  const float ph = moonPhase(time(nullptr)), k = cosf(2 * PI * ph), cx = 55, cy = 194, r = 27;
  g.circle(cx, cy, r, INK, 34);
  g.sdf(cx - r, cy - r, cx + r, cy + r, hex(0xFFF1CF), 256, [=](float x, float y) {
    const float dx = x - cx, dy = y - cy, w = sqrtf(max(0.0f, r * r - dy * dy));
    return min(r - sqrtf(dx * dx + dy * dy), ph < 0.5f ? dx - k * w : -k * w - dx);
  });
  g.text(100, 178, P[(int)(ph * 8 + 0.5f) & 7], F_L, INK, 256, LEFT, 200);
  sprintf(b, "Éclairée à %d %%", (int)lroundf((1 - k) * 50));
  g.text(100, 199, b, F_M, INK, DIM);
  const int full = (int)lroundf(fmodf(1.5f - ph, 1.0f) * 29.53f);
  if (full < 1 || full > 28) strcpy(b, "Pleine en ce moment"); else sprintf(b, "Pleine dans %d jour%s", full, full > 1 ? "s" : "");
  g.text(100, 217, b, F_M, INK, DIM);
}

// ---- galerie : pochettes HD de la carte SD
static char (*galNames)[25] = nullptr;
static int  galN = 0, galAt = 0;
static uint32_t galMs = 0;
static bool galOk = false;
static const int GAL_MAX = 160;

static void sceneGallery(Canvas& g) {
  zoneTab[Z_ANY] = { 0, 0, SCR_W, SCR_H };
  if (galOk) return;
  g.glass(10, 84, 300, 72, 18);
  g.text(160, 110, "Aucune pochette HD", F_B, INK, 256, CENTER);
  g.text(160, 131, "Touche une pochette en lecture pour l'ajouter", F_S, INK, DIM, CENTER, 280);
}
static void galShow() {
  galMs = millis(); galOk = false;
  size_t len = 0;
  for (int tries = 0; tries < 4 && galN && !galOk; tries++) {
    if (bigEnsure() && sdLoad(SD_DIR_B, galNames[galAt], bigBuf, BIG_MAX_BYTES, len)) {
      memset(coverPx, 0, COVER_SZ * COVER_SZ * 2);
      galOk = decodeTo(coverPx, COVER_SZ, COVER_SZ, 0, 0, bigBuf, len, 240, "galerie", 2);
    }
    if (!galOk) galAt = (galAt + 1) % galN;
  }
  touchBus();
  coverPxId = ""; ambStale = true;   // cette memoire et le fond sont a refaire en quittant
  if (galOk) { ambientFromImage(coverPx, COVER_SZ); if (showJpegFull(bigBuf, len)) return; galOk = false; }
  paintAll();
}
static void openGallery() {
  if (!galNames) galNames = (char(*)[25])malloc(GAL_MAX * 25);
  galN = 0;
  if (galNames && sdOk && cfg.sdCache) {
    sdBus();
    if (File d = SD.open(SD_DIR_B)) {
      for (String p = d.getNextFileName(); p.length() && galN < GAL_MAX; p = d.getNextFileName()) {
        const int a = p.lastIndexOf('/') + 1, z = p.lastIndexOf('.');
        if (z > a && z - a < 25) strlcpy(galNames[galN++], p.substring(a, z).c_str(), 25);
      }
      d.close();
    }
    touchBus();
  }
  for (int i = galN - 1; i > 0; i--) { const int j = random(i + 1); char t[25]; memcpy(t, galNames[i], 25); memcpy(galNames[i], galNames[j], 25); memcpy(galNames[j], t, 25); }
  Serial.printf("[galerie] %d pochettes HD\n", galN);
  galAt = 0; cur = SCR_GALLERY;
  galShow();
}
static void galStep(int d) { if (galN) { galAt = (galAt + d + galN) % galN; galShow(); } }

// ---- grande horloge
static void sceneClock(Canvas& g) {
  struct tm t; const bool ok = timeNow(&t);
  char b[48], c[12];
  g.glass(10, 22, 300, 196, 26);
  if (ok) sprintf(b, "%02d:%02d", t.tm_hour, t.tm_min); else strcpy(b, "--:--");
  g.text(160, 90, b, F_X, INK, 256, CENTER);
  bar(g, 36, 142, 248, 5, ok ? t.tm_sec / 59.0f : 0, accentText);
  if (ok) { dateTxt(b, t); g.text(160, 168, b, F_L, INK, 256, CENTER, 280); }
  if (idleData.hasData) {
    snprintf(b, sizeof(b), "%s  %s", degTxt(c, idleData.temp), idleData.description.c_str());
    const int w = min(textW(F_M, b), 220);
    wxIcon(g, 160 - w / 2 - 12, 196, idleData.weatherCode, 0.5f, isNightNow());
    g.text(160 - w / 2 + 8, 196, b, F_M, INK, DIM, LEFT, 220);
  }
  zoneTab[Z_ANY] = { 0, 0, SCR_W, SCR_H };
}

static void leavePage() {
  if (cur == SCR_RECENT) closeRecent();
  if (cur == SCR_GALLERY) { bigRelease(); free(galNames); galNames = nullptr; galN = 0; }
}
// Quitte la galerie ou les Recents vers une autre page que l'accueil : le fond doit etre recalcule.
static void openPage(Screen s) { leavePage(); if (ambStale) coverRefresh(); go(s); }
static void openStats() { statsLoad(); openPage(SCR_STATS); }

static void tickExtra() {
  struct tm t;
  const uint32_t s = timeNow(&t) ? t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec : 0;
  if (cur == SCR_TIMER) {
    static uint32_t last = 0;
    if (tmTab == 1) { if (swRun && millis() - last >= 100) { last = millis(); paint(60, 54, 220, 80); } }
    else if (alarmMs) { if (millis() - last >= 500) { last = millis(); paint(10, 41, 300, 104); } }
    else if ((tmTab ? cdFocus : cdTimer).run && s != extraSec) { extraSec = s; paint(36, 48, 248, 86); }
  } else if (cur == SCR_CLOCK && s != extraSec) {
    if (s / 60 != extraSec / 60) paintAll(); else paint(32, 138, 256, 12);
    extraSec = s;
  } else if (cur == SCR_SKY && s / 60 != extraSec / 60) { extraSec = s; paintAll(); }
  else if (cur == SCR_SERVER || cur == SCR_APPS) tickServer();
  else if (cur == SCR_GALLERY && galN > 1 && millis() - galMs > 12000) galStep(1);
}
