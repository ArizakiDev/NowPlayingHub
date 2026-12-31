// Lecture, paroles, spectre, pochette plein ecran
#pragma once

static const int CV_X = 10, CV_Y = 38, COL_X = 142, COL_W = 168, BTN_Y = 116, BTN_H = 42;
static int      titleW = 0, titleOff = 0;
static uint32_t titleT0 = 0;
static int      lastSec = -1;

static bool lyricPanel() { return lyricSeen || np.lyric.length(); }
static int  seekY() { return lyricPanel() ? 166 : 180; }

static void playIcon(Canvas& g, int i, int cx, int cy, RGB c) {
  if (i == 1 && np.state == "playing") { g.fill(cx - 8, cy - 9, 6, 18, 2, c); g.fill(cx + 2, cy - 9, 6, 18, 2, c); }
  else if (i == 1) g.tri(cx - 6, cy - 10, cx - 6, cy + 10, cx + 11, cy, c);
  else {
    const int s = i ? 1 : -1;
    g.tri(cx - 8 * s, cy - 7, cx - 8 * s, cy + 7, cx + 1 * s, cy, c);
    g.tri(cx + 1 * s, cy - 7, cx + 1 * s, cy + 7, cx + 10 * s, cy, c);
  }
}
static void placeholder(Canvas& g, int x, int y, int sz) { g.glass(x, y, sz, sz, 16); note(g, x + sz / 2 + 1, y + sz / 2 + 1, sz / 50.0f, INK, FAINT); }

static void seekBar(Canvas& g, int x, int y, int w) {
  const float pos = curPos();
  bar(g, x, y, w, 5, np.duration > 0 ? pos / np.duration : 0, accentText);
  if (np.duration > 0) g.circle(constrain(x + (int)(w * pos / np.duration), x + 5, x + w - 5), y + 2.5f, 6, INK);
}

static void scenePlay(Canvas& g) {
  char b[24];
  int x = 12;
  if (cfg.showApp && iconPxId.length() && iconPxId == np.appId) { g.image(12, 8, 20, 20, iconPx, 24, 5); x = 40; }
  g.text(x, 18, cfg.showApp && np.app.length() ? np.app.c_str() : "En lecture", F_B, INK, 230, LEFT, 150 - x);
  g.text(178, 18, clockStr().c_str(), F_B, INK, 230, CENTER);
  static const int8_t HZ[3] = { Z_VOL, Z_VIZ, Z_HOME };
  for (int i = 0; i < 3; i++) {
    const int bx = 208 + i * 35, cx = bx + 16;
    g.glass(bx, 4, 32, 28, 14);
    if (i == 0) { g.fill(cx - 8, 15, 5, 6, 1, INK); g.tri(cx - 7, 18, cx, 11, cx, 25, INK); g.line(cx + 4, 15, cx + 4, 21, 2, INK, pcMute ? 70 : 256); g.line(cx + 8, 12, cx + 8, 24, 2, INK, pcMute ? 70 : 256); }
    else if (i == 1) barsIcon(g, cx, 18, INK, 256);
    else { g.tri(cx - 9, 18, cx, 10, cx + 9, 18, INK); g.fill(cx - 6, 17, 12, 8, 1, INK); }
    zone(g, HZ[i], bx, 4, 32, 28, 14);
  }

  if (coverShown()) g.image(CV_X, CV_Y, COVER_SZ, COVER_SZ, coverPx, COVER_SZ, 14); else placeholder(g, CV_X, CV_Y, COVER_SZ);
  zone(g, Z_COVER, CV_X, CV_Y, COVER_SZ, COVER_SZ, 14);

  if (volToastUntil) {
    g.glass(COL_X, 40, COL_W, 68, 16);
    if (pcMute || pcVol < 0) strcpy(b, pcMute ? "Muet" : "--"); else sprintf(b, "%d %%", pcVol);
    g.text(COL_X + 14, 54, "Volume", F_M, INK, DIM);
    g.text(COL_X + COL_W - 14, 54, b, F_B, INK, 256, RIGHT);
    bar(g, COL_X + 14, 66, COL_W - 28, 4, pcMute ? 0 : pcVol / 100.0f, accentText);
    static const char* const V[3] = { "–", "Muet", "+" };
    for (int i = 0; i < 3; i++) {
      const int bx = COL_X + 8 + i * 52;
      g.fill(bx, 77, 48, 25, 12, INK, i == 1 && pcMute ? 110 : 40);
      g.text(bx + 24, 89, V[i], i == 1 ? F_S : F_L, INK, 256, CENTER);
      zone(g, Z_VDOWN + i, bx, 77, 48, 25, 12);
    }
  } else {
    if (titleW > COL_W) {
      g.clip(COL_X, 40, COL_W, 28, 10);
      g.text(COL_X - titleOff, 54, np.title.c_str(), F_L, INK);
      g.text(COL_X - titleOff + titleW + 40, 54, np.title.c_str(), F_L, INK);
      g.noClip();
    } else g.text(COL_X, 54, np.title.c_str(), F_L, INK);
    g.text(COL_X, 77, np.artist.c_str(), F_M, INK, 220, LEFT, COL_W);
    g.text(COL_X, 97, np.album.c_str(), F_S, INK, FAINT + 20, LEFT, COL_W);
  }

  static const int BX[3] = { COL_X, COL_X + 53, COL_X + 122 }, BW[3] = { 46, 62, 46 };
  for (int i = 0; i < 3; i++) {
    if (i == 1) g.tinted(BX[i], BTN_Y, BW[i], BTN_H, 21, INK, 232); else g.glass(BX[i], BTN_Y, BW[i], BTN_H, 21);
    playIcon(g, i, BX[i] + BW[i] / 2, BTN_Y + BTN_H / 2, i == 1 ? NIGHT : INK);
    zone(g, Z_PREV + i, BX[i], BTN_Y, BW[i], BTN_H, 21);
  }

  const int y = seekY();
  g.glass(10, y, 300, lyricPanel() ? 70 : 42, 16);
  seekBar(g, 24, y + 12, 272);
  fmtTime((int)curPos(), b, sizeof(b));
  g.text(24, y + 28, b, F_S, INK, DIM);
  if (np.duration > 0) fmtTime((int)np.duration, b, sizeof(b)); else strcpy(b, "Direct");
  g.text(296, y + 28, b, F_S, INK, DIM, RIGHT);
  zoneTab[Z_SEEK] = { 14, (int16_t)y, 292, 34 };
  if (lyricPanel()) {
    txt::Line ln[2];
    const char* s = np.lyric.length() ? np.lyric.c_str() : "•  •  •";
    const int n = txt::wrap(s, 276, [&](const char* p, int k) { return textW(F_M, p, k); }, ln, 2);
    para(g, 160, y + (n == 2 ? 42 : 51), 276, s, F_M, INK, np.lyric.length() ? 256 : FAINT, 2, 17, CENTER);
    zone(g, Z_LYRICS, 14, y + 36, 292, 32, 12);
  }
}

static uint8_t lyricPages = 1;
static void sceneLyrics(Canvas& g) {
  char b[160];
  snprintf(b, sizeof(b), "%s – %s", np.title.c_str(), np.artist.c_str());
  g.text(160, 14, b, F_S, INK, DIM, CENTER, 296);
  g.glass(10, 62, 300, 116, 20);
  auto width = [](const Font& f) { return [&f](const char* p, int k) { return textW(f, p, k); }; };
  txt::Line ln[16];
  bool cut = false;
  int n = txt::wrap(np.lyricPrev.c_str(), 290, width(F_M), ln, 2, &cut);
  for (int i = 0; i < n; i++) g.text(160, 48 - (n - 1 - i) * 17, np.lyricPrev.c_str() + ln[i].start, F_M, INK, FAINT, CENTER, 0, ln[i].len);

  const char* s = np.lyric.length() ? np.lyric.c_str() : lyricSeen ? "•  •  •" : "Pas de paroles";
  static const struct { const Font* f; int lineH, per; } F[3] = { { &F_H, 32, 3 }, { &F_L, 25, 4 }, { &F_B, 20, 5 } };
  int k = 0;
  for (; k < 3; k++) { n = txt::wrap(s, 272, width(*F[k].f), ln, 16, &cut); if (n <= F[k].per && !cut) break; }
  if (k == 3) k = 2;
  lyricPages = (uint8_t)txt::pageCount(n, F[k].per);
  const int page = lyricPage % lyricPages, first = page * F[k].per, cnt = min(n - first, F[k].per);
  for (int i = 0; i < cnt; i++)
    g.text(160, 120 - (cnt - 1) * F[k].lineH / 2 + i * F[k].lineH, s + ln[first + i].start, *F[k].f, INK, 256, CENTER, 0, ln[first + i].len);
  if (lyricPages > 1) for (int p = 0; p < lyricPages; p++) g.circle(160 - (lyricPages - 1) * 6 + p * 12, 170, 2.6f, p == page ? accentText : INK, p == page ? 256 : 90);

  para(g, 160, 194, 290, np.lyricNext.c_str(), F_M, INK, DIM, 2, 17, CENTER);
  bar(g, 10, 229, 300, 4, np.duration > 0 ? curPos() / np.duration : 0, accentText);
  zoneTab[Z_ANY] = { 0, 0, SCR_W, SCR_H };
}

static const int VZ_X = 22, VZ_W = 276, VZ_BASE = 214, VZ_H = 150;
static int      vzH[VIZ_MAX], vzPeak[VIZ_MAX];
static uint32_t vzPeakMs[VIZ_MAX];
static bool     vzIdle = false;

static void sceneViz(Canvas& g) {
  g.text(160, 16, np.title.c_str(), F_B, INK, 256, CENTER, 296);
  g.text(160, 34, np.artist.c_str(), F_M, INK, DIM, CENTER, 296);
  g.glass(10, 48, 300, 180, 20);
  const int n = vizN > 0 ? vizN : 24, bw = VZ_W / n, x0 = VZ_X + (VZ_W - n * bw) / 2;
  for (int i = 0; i < n; i++) {
    const int x = x0 + i * bw, w = max(2, bw - 3);
    g.fill(x, VZ_BASE - max(3, vzH[i]), w, max(3, vzH[i]), 3, accentText);
    if (vzPeak[i] > 4) g.fill(x, VZ_BASE - vzPeak[i] - 5, w, 3, 1, INK, 220);
  }
  if (vzIdle) g.text(160, 130, "En attente du signal audio...", F_M, INK, DIM, CENTER);
  zoneTab[Z_ANY] = { 0, 0, SCR_W, SCR_H };
}

static void tickViz() {
  static uint32_t last = 0;
  if (millis() - last < 33) return;
  last = millis();
  const bool live = vizN > 0 && millis() - vizRxMs < 1500;
  const int n = vizN > 0 ? vizN : 24, bw = VZ_W / n, x0 = VZ_X + (VZ_W - n * bw) / 2;
  bool flat = true;
  for (int i = 0; i < n; i++) {
    const int target = live ? (int)vizLvl[i] * VZ_H / 255 : 0, h0 = vzH[i], p0 = vzPeak[i];
    int h = target >= h0 ? target : max(target, h0 - max(3, (h0 - target) / 4)), p = p0;
    if (h > 0) flat = false;
    if (h >= p) { p = h; vzPeakMs[i] = millis(); } else if (millis() - vzPeakMs[i] > 350) p = max(h, p - 3);
    if (h == h0 && p == p0) continue;
    vzH[i] = h; vzPeak[i] = p;
    const int hi = max(max(h, h0), max(p, p0)) + 6;
    paint(x0 + i * bw, VZ_BASE - hi, bw, hi);
  }
  const bool idle = !live && flat;
  if (idle != vzIdle) { vzIdle = idle; paint(30, 118, 260, 24); }
}

// Image HD envoyee directement par le decodeur ; seuls les cotes viennent du fond d'ambiance.
static void sceneCover(Canvas& g) {
  zoneTab[Z_ANY] = { 0, 0, SCR_W, SCR_H };
  if (coverShown()) g.image(100, 50, COVER_SZ, COVER_SZ, coverPx, COVER_SZ, 16); else placeholder(g, 100, 50, COVER_SZ);
  g.text(160, 190, np.title.c_str(), F_B, INK, 256, CENTER, 290);
  g.text(160, 212, "Chargement en HD...", F_S, INK, DIM, CENTER);
}
static bool showJpegFull(const uint8_t* buf, size_t len) {
  uint16_t w = 0, h = 0;
  if (!buf || len < 4 || TJpgDec.getJpgSize(&w, &h, buf, len) != JDR_OK || w > 240 || h > 240) return false;
  memset(zoneTab, 0, sizeof(zoneTab)); zoneTab[Z_ANY] = { 0, 0, SCR_W, SCR_H }; zonePressed = Z_NONE;
  const int x = (SCR_W - w) / 2, y = (SCR_H - h) / 2;
  auto side = [](int sx, int sy, int sw, int sh) {
    if (sw <= 0 || sh <= 0) return;
    tft.startWrite(); tft.setAddrWindow(sx, sy, sw, sh);
    compose(sx, sy, sw, sh, [](Canvas&) {}, [&](const uint16_t* l, int) { tft.pushPixels(l, sw); });
    tft.endWrite();
  };
  side(0, 0, x, SCR_H); side(x + w, 0, SCR_W - x - w, SCR_H);
  side(x, 0, w, y); side(x, y + h, w, SCR_H - y - h);
  const bool ok = TJpgDec.drawJpg(x, y, buf, len) == JDR_OK;
  uiShownMs = millis();
  return ok;
}
static void showCover() {
  if (bigLen > 4 && np.coverId.length() && bigIdStored == np.coverId) {
    if (showJpegFull(bigBuf, bigLen)) return;
    bigLen = 0; bigIdStored = "";
  }
  paintAll();
}

static void layoutTitle() { titleW = textW(F_L, np.title.c_str()); titleOff = 0; titleT0 = millis(); }

static void showPlay() {
  volToastUntil = 0; volToastDirty = trackDirty = coverDirty = stateDirty = headerDirty = clockDirty = lyricDirty = false;
  lastSec = -1;
  coverRefresh(); layoutTitle(); paintAll();
}

static void tickPlay() {
  const int sec = (int)curPos();
  if (fullCover) {
    if (trackDirty || bigDirty) { trackDirty = bigDirty = coverDirty = false; coverRefresh(); showCover(); }
    return;
  }
  if (vizMode) {
    if (trackDirty || coverDirty) { trackDirty = coverDirty = false; coverRefresh(); layoutTitle(); paintAll(); }
    tickViz();
    return;
  }
  if (lyricFull) {
    const bool turn = lyricPages > 1 && millis() - lyricPageMs > 2800;
    if (trackDirty || coverDirty) { coverRefresh(); layoutTitle(); paintAll(); }
    else if (lyricDirty || turn) {
      lyricPage = lyricDirty ? 0 : (lyricPage + 1) % lyricPages;
      lyricPageMs = millis();
      paint(0, 22, SCR_W, 204);
    } else if (sec != lastSec) paint(10, 227, 300, 8);
    trackDirty = coverDirty = lyricDirty = false; lastSec = sec;
    return;
  }
  static bool panel = false;
  if (trackDirty || coverDirty || headerDirty || panel != lyricPanel()) {
    if (trackDirty) { volToastUntil = 0; layoutTitle(); }
    trackDirty = coverDirty = headerDirty = clockDirty = stateDirty = lyricDirty = false;
    panel = lyricPanel(); lastSec = sec;
    coverRefresh(); paintAll();
    return;
  }
  if (clockDirty) { clockDirty = false; paint(154, 6, 50, 24); }
  if (stateDirty) { stateDirty = false; paintZone(Z_PLAY); lastSec = -1; }
  if (lyricDirty) { lyricDirty = false; paint(14, seekY() + 35, 292, 34); }
  if (volToastDirty) { volToastDirty = false; paint(COL_X, 40, COL_W, 70); }
  if (volToastUntil && millis() > volToastUntil) {
    volToastUntil = 0;
    for (int i = Z_VDOWN; i <= Z_VUP; i++) zoneTab[i].w = 0;
    paint(COL_X, 40, COL_W, 70);
  }
  if (sec != lastSec) { lastSec = sec; paint(14, seekY() + 4, 292, 31); }

  static uint32_t last = 0;
  if (titleW > COL_W && !volToastUntil && millis() - last >= 33) {
    last = millis();
    const int speed = max((int)cfg.scroll, 10), cycle = titleW + 40;
    const uint32_t t = (millis() - titleT0) % (1500 + (uint32_t)cycle * 1000 / speed);
    const int off = t < 1500 ? 0 : (int)((t - 1500) * speed / 1000);
    if (off != titleOff) { titleOff = off; paint(COL_X, 42, COL_W, 24); }
  }
}
