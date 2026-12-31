// Meteo : heures, jours, details, et fiche d'un jour
#pragma once

static uint8_t wxTab = 0;
static int dayCount() { return min(idleData.forecastDays, 7); }

static void sceneDay(Canvas& g, int day) {
  const DayForecast& f = idleData.forecast[day];
  const time_t when = time(nullptr) + (time_t)day * 86400;
  struct tm t; localtime_r(&when, &t);
  char b[48];
  dateTxt(b, t);
  header(g, b, 256);
  g.glass(10, 42, 300, 104, 18);
  wxIcon(g, 68, 94, f.code, 1.6f);
  g.text(128, 80, degTxt(b, f.tMax), F_T, INK);
  const int w = textW(F_T, b);
  sprintf(b, "/ %d°", (int)lroundf(f.tMin));
  g.text(136 + w, 86, b, F_H, INK, FAINT);
  g.text(128, 122, wmoDesc(f.code).c_str(), F_L, INK, DIM, LEFT, 172);

  g.glass(10, 154, 300, 78, 18);
  g.text(26, 172, "Par rapport à la semaine", F_M, INK, DIM);
  float lo = f.tMin, hi = f.tMax;
  for (int i = 0; i < dayCount(); i++) { lo = min(lo, idleData.forecast[i].tMin); hi = max(hi, idleData.forecast[i].tMax); }
  const float span = max(1.0f, hi - lo);
  const int xa = 66 + (int)((f.tMin - lo) / span * 188), xb = 66 + (int)((f.tMax - lo) / span * 188);
  g.text(54, 204, degTxt(b, lo), F_B, SKY, 256, RIGHT);
  g.text(266, 204, degTxt(b, hi), F_B, AMBER);
  g.fill(66, 200, 188, 8, 4, INK, 48);
  g.fill(xa, 200, max(10, xb - xa), 8, 4, INK, 200);
  zone(g, Z_ANY, 10, 42, 300, 190, 18);
}

static void sceneWeather(Canvas& g) {
  if (wxDetailDay >= 0 && wxDetailDay < dayCount()) { sceneDay(g, wxDetailDay); return; }
  char b[32];
  header(g, idleData.location.length() ? idleData.location.c_str() : "Météo", 180);
  if (idleData.hasData && idleData.uvIndex >= 0) {
    sprintf(b, "UV %d", (int)lroundf(idleData.uvIndex));
    g.tinted(254, 8, 56, 24, 12, uvColor(idleData.uvIndex), 70);
    g.text(282, 20, b, F_B, INK, 256, CENTER);
  }
  static const char* const T[3] = { "Heures", "Jours", "Détails" };
  tabs(g, T, wxTab);
  g.glass(10, 41, 300, 68, 18);
  if (!idleData.hasData) { g.text(160, 75, "Météo indisponible", F_M, INK, DIM, CENTER); return; }
  wxIcon(g, 45, 75, idleData.weatherCode, 1.0f, isNightNow());
  g.text(82, 66, degTxt(b, idleData.temp), F_T, INK);
  g.text(82, 97, idleData.description.c_str(), F_M, INK, DIM, LEFT, 104);
  static const char* const L[3] = { "Ressenti", "Vent", "Humidité" };
  for (int i = 0; i < 3; i++) {
    if (i == 0) degTxt(b, idleData.feelsLike);
    else sprintf(b, i == 1 ? "%d km/h" : "%d %%", (int)lroundf(i == 1 ? idleData.windSpeed : idleData.humidity));
    g.text(192, 56 + i * 19, L[i], F_S, INK, DIM);
    g.text(298, 56 + i * 19, b, F_B, INK, 256, RIGHT);
  }

  if (wxTab == 2) {
    static const char* const D[6] = { "INDICE UV", "PRESSION", "PLUIE (12 H)", "LEVER", "COUCHER", "MIN / MAX" };
    for (int i = 0; i < 6; i++) {
      const int x = 10 + (i % 3) * 102, y = 114 + (i / 3) * 46;
      RGB col = INK;
      strcpy(b, "--");
      if (i == 0 && idleData.uvIndex >= 0) {
        const float u = idleData.uvIndex;
        sprintf(b, "%d %s", (int)lroundf(u), u < 3 ? "faible" : u < 6 ? "modéré" : u < 8 ? "fort" : "extrême"); col = uvColor(u);
      } else if (i == 1 && idleData.pressure > 0) sprintf(b, "%d hPa", (int)lroundf(idleData.pressure));
      else if (i == 2) { int m = 0; for (int k = 0; k < idleData.hourlyN; k++) m = max(m, (int)idleData.hourly[k].pop); sprintf(b, "%d %%", m); col = SKY; }
      else if (i == 3 && idleData.sunrise.length()) { strlcpy(b, idleData.sunrise.c_str(), 8); col = AMBER; }
      else if (i == 4 && idleData.sunset.length())  { strlcpy(b, idleData.sunset.c_str(), 8); col = AMBER; }
      else if (i == 5 && idleData.forecastDays) sprintf(b, "%d° / %d°", (int)lroundf(idleData.forecast[0].tMin), (int)lroundf(idleData.forecast[0].tMax));
      g.glass(x, y, 96, 42, 13);
      g.text(x + 11, y + 13, D[i], F_S, INK, DIM, LEFT, 80);
      g.text(x + 11, y + 29, b, F_B, col, 256, LEFT, 80);
    }
    return;
  }

  g.glass(10, 114, 300, 87, 18);
  if (wxTab == 0) {
    if (idleData.hourlyN < 2) { g.text(160, 157, "Prévisions en attente...", F_M, INK, DIM, CENTER); return; }
    for (int i = 0; i < 6 && i * 2 < idleData.hourlyN; i++) {
      const HourFc& h = idleData.hourly[i * 2];
      const int cx = 35 + i * 50;
      if (i == 0) g.fill(cx - 21, 118, 42, 79, 14, INK, 34);
      sprintf(b, "%dh", (int)h.hour);
      g.text(cx, 126, b, i ? F_S : F_B, INK, i ? DIM : 256, CENTER);
      wxIcon(g, cx, 151, h.code, 0.58f, isNightHour(h.hour));
      g.text(cx + 1, 175, degTxt(b, h.t), F_B, INK, 256, CENTER);
      if (h.pop >= 5) { sprintf(b, "%d%%", (int)h.pop); g.text(cx, 190, b, F_S, SKY, 256, CENTER); }
    }
  } else {
    const int n = dayCount();
    if (n <= 0) { g.text(160, 157, "Prévisions en attente...", F_M, INK, DIM, CENTER); return; }
    struct tm t; timeNow(&t);
    const int w = 292 / n;
    for (int i = 0; i < n; i++) {
      const int x = 14 + i * w, cx = x + w / 2;
      if (i == 0) g.fill(x, 118, w, 79, 14, INK, 34);
      g.text(cx, 126, i ? DAY_S[(t.tm_wday + i) % 7] : "Auj.", i ? F_S : F_B, INK, i ? DIM : 256, CENTER);
      wxIcon(g, cx, 151, idleData.forecast[i].code, 0.56f);
      g.text(cx + 1, 175, degTxt(b, idleData.forecast[i].tMax), F_B, INK, 256, CENTER);
      g.text(cx + 1, 190, degTxt(b, idleData.forecast[i].tMin), F_S, INK, DIM, CENTER);
      zone(g, Z_ITEM0 + i, x, 118, w, 79, 14);
    }
  }
}
