// Socle de l'interface : zones tactiles, elements communs, icones, affichage d'un ecran
#pragma once

enum Zone : int8_t {
  Z_NONE = -1, Z_BACK, Z_TAB0, Z_TAB1, Z_TAB2, Z_DOCK0, Z_DOCK1, Z_DOCK2, Z_DOCK3, Z_DOCK4, Z_WX, Z_CLOCK, Z_TICKER, Z_MINI,
  Z_PREV, Z_PLAY, Z_NEXT, Z_COVER, Z_SEEK, Z_LYRICS, Z_VIZ, Z_HOME, Z_VOL, Z_VDOWN, Z_VMUTE, Z_VUP, Z_ANY,
  Z_ITEM0, Z_ITEM1, Z_ITEM2, Z_ITEM3, Z_ITEM4, Z_ITEM5, Z_ITEM6, Z_ITEM7, Z_ITEM8, Z_ITEM9, Z_COUNT
};
// Chaque ecran declare ses zones en se dessinant : ce que l'on touche est toujours ce que l'on voit.
struct ZoneRect { int16_t x, y, w, h; };
static ZoneRect zoneTab[Z_COUNT];
static int8_t   zonePressed = Z_NONE;
static uint32_t uiShownMs = 0;   // un geste commence avant l'affichage de la page ne la concerne pas

static void zone(Canvas& g, int id, int x, int y, int w, int h, int r = 12) {
  zoneTab[id] = { (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h };
  if (zonePressed == id) g.fill(x, y, w, h, r, INK, 56);
}
static int zoneAt(int x, int y) {
  int best = Z_NONE, bestD = 11;   // tolerance de 10 px autour des petites cibles
  for (int i = 0; i < Z_COUNT; i++) {
    const ZoneRect& z = zoneTab[i];
    if (!z.w) continue;
    const int dx = max(max(z.x - x, x - (z.x + z.w - 1)), 0), dy = max(max(z.y - y, y - (z.y + z.h - 1)), 0), d = max(dx, dy);
    if (d < bestD) { bestD = d; best = i; }
  }
  return best;
}

static void sceneDraw(Canvas& g);
static void paint(int x, int y, int w, int h) {
  tft.startWrite();
  int lastY = -2;
  compose(x, y, w, h, sceneDraw, [&](const uint16_t* line, int j) {
    const int xx = max(x, 0), ww = min(x + w, SCR_W) - xx;
    if (j != lastY + 1) tft.setAddrWindow(xx, j, ww, min(y + h, SCR_H) - j);
    lastY = j;
    tft.pushPixels(line, ww);
  });
  tft.endWrite();
}
static void paintZone(int id) { if (id >= 0) { const ZoneRect z = zoneTab[id]; if (z.w) paint(z.x, z.y, z.w, z.h); } }
static void paintAll() {
#ifdef NPH_DEBUG
  const uint32_t t0 = micros();
#endif
  memset(zoneTab, 0, sizeof(zoneTab));
  zonePressed = Z_NONE;
  paint(0, 0, SCR_W, SCR_H);
  uiShownMs = millis();
#ifdef NPH_DEBUG
  Serial.printf("[ui] ecran complet en %u us\n", (unsigned)(micros() - t0));
#endif
}
// Redessine une bande horizontale quand le reste de la page ne change pas (changement d'onglet).
static void paintBand(int y, int h) {
  memset(zoneTab, 0, sizeof(zoneTab));
  zonePressed = Z_NONE;
  paint(0, y, SCR_W, h);
  uiShownMs = millis();
}
static void go(Screen s) { cur = s; paintAll(); }

// ---- elements communs
static void header(Canvas& g, const char* title, int maxW = 200) {
  g.glass(8, 5, 32, 30, 15);
  g.line(27, 13, 20, 20, 2.4f, INK); g.line(20, 20, 27, 27, 2.4f, INK);
  zone(g, Z_BACK, 8, 5, 32, 30, 15);
  g.text(50, 20, title, F_L, INK, 256, LEFT, maxW);
}
static void tabs(Canvas& g, const char* const* names, int active) {
  g.glass(10, 206, 300, 30, 15);
  for (int i = 0; i < 3; i++) {
    const int x = 13 + i * 98;
    if (i == active) g.tinted(x, 209, 98, 24, 12, INK, 232);
    g.text(x + 49, 221, names[i], i == active ? F_B : F_M, i == active ? NIGHT : INK, i == active ? 256 : DIM, CENTER);
    zone(g, Z_TAB0 + i, x, 209, 98, 24, 12);
  }
}
static void bar(Canvas& g, int x, int y, int w, int h, float frac, RGB col) {
  g.fill(x, y, w, h, h / 2, INK, 52);
  const int fw = (int)(w * constrain(frac, 0.0f, 1.0f));
  if (fw > 0) g.fill(x, y, max(fw, h), h, h / 2, col);
}
static void note(Canvas& g, float cx, float cy, float k, RGB c, int a) {
  g.line(cx - 6 * k, cy + 9 * k, cx - 6 * k, cy - 9 * k, 2.6f * k, c, a);
  g.line(cx + 8 * k, cy + 6 * k, cx + 8 * k, cy - 12 * k, 2.6f * k, c, a);
  g.line(cx - 6 * k, cy - 8 * k, cx + 8 * k, cy - 11 * k, 5 * k, c, a);
  g.circle(cx - 9.5f * k, cy + 9 * k, 4.6f * k, c, a);
  g.circle(cx + 4.5f * k, cy + 6 * k, 4.6f * k, c, a);
}
static void barsIcon(Canvas& g, float cx, float cy, RGB c, int a) {
  static const uint8_t H[4] = { 5, 10, 7, 3 };
  for (int i = 0; i < 4; i++) g.line(cx - 6.8f + i * 4.5f, cy - H[i] * 0.7f, cx - 6.8f + i * 4.5f, cy + H[i] * 0.7f, 2.4f, c, a);
}

// ---- meteo
enum WxIcon : uint8_t { WX_SUN, WX_PARTLY, WX_CLOUD, WX_RAIN, WX_SNOW, WX_STORM, WX_FOG };
static WxIcon wmoToIcon(int c) {
  if (c == 0) return WX_SUN;
  if (c >= 1 && c <= 2) return WX_PARTLY;
  if (c == 45 || c == 48) return WX_FOG;
  if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82)) return WX_RAIN;
  if ((c >= 71 && c <= 77) || c == 85 || c == 86) return WX_SNOW;
  return c >= 95 ? WX_STORM : WX_CLOUD;
}
static bool isNightHour(int h) {
  const int sr = idleData.sunrise.length() >= 2 ? idleData.sunrise.toInt() : 7, ss = idleData.sunset.length() >= 2 ? idleData.sunset.toInt() : 20;
  return h <= sr - 1 || h > ss;
}
static bool isNightNow() { struct tm t; return timeNow(&t) && isNightHour(t.tm_hour); }

static void wxIcon(Canvas& g, float cx, float cy, int code, float k, bool night = false) {
  if (g.hidden(cx - 26 * k, cy - 26 * k, 52 * k + 1, 54 * k + 1)) return;
  auto sun = [&](float x, float y, float r, float r0, float r1, float w) {
    g.circle(x, y, r * k, AMBER);
    for (int i = 0; i < 8; i++) { const float a = i * 0.785398f, c = cosf(a) * k, s = sinf(a) * k; g.line(x + c * r0, y + s * r0, x + c * r1, y + s * r1, max(1.4f, w * k), AMBER); }
  };
  auto cloud = [&](float x, float y, RGB c) {
    g.circle(x - 11 * k, y + 2 * k, 9 * k, c); g.circle(x + 1 * k, y - 5 * k, 12 * k, c); g.circle(x + 13 * k, y + 3 * k, 8 * k, c);
    g.line(x - 11 * k, y + 7 * k, x + 13 * k, y + 7 * k, 8 * k, c);
  };
  const RGB C = hex(0xE6EBF5), D = hex(0xB4BDCF);
  const float w = max(1.5f, 2.6f * k);
  switch (wmoToIcon(code)) {
    case WX_SUN:    if (night) g.moon(cx, cy, 17 * k, hex(0xFFE3A0)); else sun(cx, cy, 11, 16, 22, 3); break;
    case WX_PARTLY: if (night) g.moon(cx + 9 * k, cy - 9 * k, 12 * k, hex(0xFFE3A0)); else sun(cx + 9 * k, cy - 8 * k, 8, 12, 17, 2.5f); cloud(cx - 2 * k, cy + 6 * k, C); break;
    case WX_CLOUD:  cloud(cx, cy, C); break;
    case WX_RAIN:   for (int i = 0; i < 3; i++) g.line(cx + (-9 + i * 10) * k, cy + 9 * k, cx + (-12 + i * 10) * k, cy + 19 * k, w, SKY); cloud(cx, cy - 7 * k, C); break;
    case WX_SNOW:   for (int i = 0; i < 3; i++) g.circle(cx + (-10 + i * 10) * k, cy + (13 + (i & 1) * 6) * k, max(1.2f, 2.4f * k), INK); cloud(cx, cy - 7 * k, C); break;
    case WX_STORM:  cloud(cx, cy - 7 * k, D); g.tri(cx + 4 * k, cy + 1 * k, cx - 5 * k, cy + 13 * k, cx + 2 * k, cy + 12 * k, AMBER); g.tri(cx - 1 * k, cy + 10 * k, cx + 7 * k, cy + 9 * k, cx - 3 * k, cy + 22 * k, AMBER); break;
    case WX_FOG:    for (int i = 0; i < 3; i++) g.line(cx - 17 * k, cy + (-9 + i * 9) * k, cx + (17 - i * 7) * k, cy + (-9 + i * 9) * k, 1.2f * w, C); break;
  }
}
static const char* degTxt(char* b, float v) { sprintf(b, "%d°", (int)lroundf(v)); return b; }
static RGB uvColor(float uv) { return uv < 3 ? OK_ : uv < 6 ? AMBER : BAD; }
