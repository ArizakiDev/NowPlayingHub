// Calibrage du tactile : lance depuis l'appli PC, ou par un appui long sur l'horloge de l'accueil
#pragma once

static void goHome();
static int     calStep = 0;
static int16_t calRx[4], calRy[4];
static const char* calMsg = "";
static const int CAL_XY[4][2] = { { 28, 28 }, { 292, 28 }, { 292, 212 }, { 28, 212 } };
static void sceneCal(Canvas& g) {
  g.glass(46, 78, 228, 84, 18);
  g.text(160, 102, "Calibrage du tactile", F_B, INK, 256, CENTER);
  g.text(160, 124, "Touche le centre de la cible", F_M, INK, DIM, CENTER);
  char b[24]; sprintf(b, "%d / 4", calStep + 1);
  g.text(160, 145, calMsg[0] ? calMsg : b, F_S, accentText, 256, CENTER);
  const int x = CAL_XY[calStep & 3][0], y = CAL_XY[calStep & 3][1];
  g.ring(x, y, 15, 2.5f, accentText); g.circle(x, y, 3.5f, INK);
}
static void calTap(int rx, int ry) {
  calRx[calStep] = rx; calRy[calStep] = ry; calMsg = "";
  if (++calStep < 4) { paintAll(); return; }
  const float l = (calRx[0] + calRx[3]) / 2.0f, r = (calRx[1] + calRx[2]) / 2.0f, t = (calRy[0] + calRy[1]) / 2.0f, d = (calRy[2] + calRy[3]) / 2.0f;
  const bool ok = r - l > 1800 && d - t > 1600 && abs(calRx[0] - calRx[3]) < 350 && abs(calRx[1] - calRx[2]) < 350 && abs(calRy[0] - calRy[1]) < 350 && abs(calRy[2] - calRy[3]) < 350;
  calStep = 0;
  if (!ok) { calMsg = "Raté, on recommence"; paintAll(); return; }
  const float kx = (r - l) / 264, ky = (d - t) / 184;
  cfg.calX0 = (int16_t)(l - 28 * kx); cfg.calX1 = (int16_t)(r + 28 * kx);
  cfg.calY0 = (int16_t)(t - 28 * ky); cfg.calY1 = (int16_t)(d + 28 * ky);
  saveSettings();
  Serial.printf("[tactile] calibre : x %d..%d, y %d..%d\n", cfg.calX0, cfg.calX1, cfg.calY0, cfg.calY1);
  goHome();
}
static void openCalib() { calStep = 0; calMsg = ""; go(SCR_CAL); }
