// Accueil
#pragma once

static int  tickerW = 0, tickerOff = 0;
static uint32_t tickerHold = 0;
static int  homeSec = -1, homeMin = -1;

void buildNewsTicker() {
  newsFullStr = "";
  for (int i = 0; i < idleData.newsCount; i++) {
    if (i > 0) newsFullStr += "   •   ";
    newsFullStr += idleData.news[i];
  }
  tickerW = textW(F_M, newsFullStr.c_str());
  tickerOff = 0; tickerHold = millis() + 1800;
}

static void dockIcon(Canvas& g, int i, int cx, int cy, int a) {
  switch (i) {
    case 0: note(g, cx + 1, cy + 1, 0.72f, INK, a); break;
    case 1: g.circle(cx - 5, cy + 2, 4.5f, INK, a); g.circle(cx + 1, cy - 2, 6, INK, a); g.circle(cx + 7, cy + 2, 4, INK, a); g.line(cx - 5, cy + 5, cx + 7, cy + 5, 3.5f, INK, a); break;
    case 2: g.fill(cx - 9, cy - 8, 18, 16, 3, INK, a); for (int k = 0; k < 3; k++) g.line(cx - 5, cy - 4 + k * 4, cx + (k == 2 ? 1 : 5), cy - 4 + k * 4, 1.6f, NIGHT, 200); break;
    case 3: g.ring(cx, cy, 9, 2.2f, INK, a); g.line(cx, cy - 4, cx, cy, 2, INK, a); g.line(cx, cy, cx + 3.5f, cy + 2, 2, INK, a); break;
    default: for (int k = 0; k < 4; k++) g.fill(cx - 9 + (k & 1) * 10, cy - 9 + (k >> 1) * 10, 8, 8, 2, INK, a);
  }
}

static void sceneHome(Canvas& g) {
  struct tm t; const bool ok = timeNow(&t);
  char b[48], c[12];

  g.glass(8, 5, 304, 26, 13);
  if (idleData.newsCount > 0 && newsFullStr.length()) {
    g.clip(20, 5, 280, 26, 14);
    g.text(22 - tickerOff, 18, newsFullStr.c_str(), F_M, INK, 220);
    if (tickerW > 276) g.text(22 - tickerOff + tickerW + 48, 18, newsFullStr.c_str(), F_M, INK, 220);
    g.noClip();
  } else g.text(160, 18, "En attente des actualités...", F_M, INK, DIM, CENTER);
  zone(g, Z_TICKER, 8, 5, 304, 26, 13);

  g.glass(8, 37, 170, 92, 16);
  if (ok) sprintf(b, "%02d:%02d", t.tm_hour, t.tm_min); else strcpy(b, "--:--");
  g.text(93, 68, b, F_C, INK, 256, CENTER);
  bar(g, 24, 97, 138, 4, ok ? t.tm_sec / 59.0f : 0, accentText);
  if (anyCountdown()) { strcpy(b, cdTimer.run ? "Minuteur " : focusBreak ? "Pause " : "Focus "); leftTxt(b + strlen(b), cdLeft(cdTimer.run ? cdTimer : cdFocus)); g.text(93, 115, b, F_B, accentText, 256, CENTER, 158); }
  else if (ok) { dateTxt(b, t); g.text(93, 115, b, F_M, INK, DIM, CENTER, 158); }
  zone(g, Z_CLOCK, 8, 37, 170, 92, 16);

  g.glass(184, 37, 128, 92, 16);
  if (idleData.hasData) {
    wxIcon(g, 210, 63, idleData.weatherCode, 0.82f, isNightNow());
    g.text(302, 64, degTxt(c, idleData.temp), F_T, INK, 256, RIGHT);
    g.text(248, 96, idleData.description.c_str(), F_B, INK, 256, CENTER, 118);
    if (idleData.forecastDays) {
      sprintf(b, "%d° / %d°  •  %d%%", (int)lroundf(idleData.forecast[0].tMin), (int)lroundf(idleData.forecast[0].tMax), (int)lroundf(idleData.humidity));
      g.text(248, 115, b, F_S, INK, DIM, CENTER, 118);
    }
  } else g.text(248, 83, "Météo...", F_M, INK, DIM, CENTER);
  zone(g, Z_WX, 184, 37, 128, 92, 16);

  g.glass(8, 135, 304, 60, 16);
  if (hasTrack) {
    if (coverReady()) g.image(15, 142, 46, 46, coverSmall(), 46, 10);
    else { g.fill(15, 142, 46, 46, 10, INK, 40); note(g, 38, 165, 0.9f, INK, DIM); }
    g.text(72, 156, np.title.c_str(), F_B, INK, 256, LEFT, 186);
    g.text(72, 175, np.artist.c_str(), F_M, INK, DIM, LEFT, 186);
    g.circle(286, 165, 16, INK);
    g.tri(281, 157, 281, 173, 294, 165, NIGHT);
    zone(g, Z_MINI, 8, 135, 304, 60, 16);
  } else if (idleData.hourlyN >= 6) {
    for (int i = 0; i < 6; i++) {
      const HourFc& h = idleData.hourly[min(i * 2, idleData.hourlyN - 1)];
      const int cx = 34 + i * 50;
      sprintf(b, i ? "%dh" : "Auj.", (int)h.hour);
      g.text(cx, 146, b, F_S, INK, DIM, CENTER);
      wxIcon(g, cx - 10, 169, h.code, 0.46f, isNightHour(h.hour));
      g.text(cx + 14, 169, degTxt(c, h.t), F_B, INK, 256, CENTER);
      if (h.pop >= 10) { sprintf(b, "%d%%", (int)h.pop); g.text(cx, 187, b, F_S, SKY, 256, CENTER); }
    }
    zone(g, Z_MINI, 8, 135, 304, 60, 16);
  } else g.text(160, 165, "Prévisions en attente...", F_M, INK, DIM, CENTER);

  g.glass(8, 201, 304, 35, 17);
  for (int i = 0; i < 5; i++) {
    dockIcon(g, i, 38 + i * 61, 218, i == 0 && !hasTrack ? 90 : 256);
    zone(g, Z_DOCK0 + i, 10 + i * 60, 203, 60, 31, 15);
  }
}

static void tickHome() {
  struct tm t;
  if (!idleDrawn) { idleDrawn = true; if (timeNow(&t)) { homeMin = t.tm_min; homeSec = t.tm_sec; } paintAll(); return; }
  if (timeNow(&t)) {
    if (t.tm_min != homeMin) { homeMin = t.tm_min; homeSec = t.tm_sec; paint(8, 37, 170, 92); }
    else if (t.tm_sec != homeSec) { homeSec = t.tm_sec; paint(20, 94, 146, anyCountdown() ? 32 : 10); }
  }
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (tickerW > 276 && now - last >= 33 && (int32_t)(now - tickerHold) >= 0) {
    last = now;
    if (++tickerOff >= tickerW + 48) { tickerOff = 0; tickerHold = now + 1800; }
    paint(20, 8, 280, 20);
  }
}
