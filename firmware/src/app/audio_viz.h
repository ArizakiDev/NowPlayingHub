// Reception du spectre (UDP) et LED reactive
#pragma once

static const uint16_t VIZ_PORT = 8124;
static const int VIZ_MAX = 32;
WiFiUDP  vizUdp;
bool     vizUdpOn = false;
static uint8_t  vizLvl[VIZ_MAX];
static int      vizN = 0;
static uint32_t vizRxMs = 0, vizPkts = 0;
static float    vizBass = 0;

static void pollViz() {
  if (!vizUdpOn) return;
  for (int guard = 0; guard < 6 && vizUdp.parsePacket() > 0; guard++) {
    uint8_t buf[VIZ_MAX + 4];
    int n = vizUdp.read(buf, sizeof(buf));
    if (n < 4 || buf[0] != 'V' || buf[1] != 'Z') continue;
    int cnt = min((int)buf[2], min(VIZ_MAX, n - 3));
    if (cnt < 3) continue;
    memcpy(vizLvl, buf + 3, cnt);
    vizN = cnt;
    vizRxMs = millis();
    vizPkts++;
    float b = (vizLvl[0] + vizLvl[1] + vizLvl[2]) / (3.0f * 255.0f);
    vizBass = max(b, vizBass * 0.8f);
  }
}
static bool wantViz() { return cur == SCR_PLAY && np.state == "playing" && (vizMode || cfg.ledMode == 3); }

static uint32_t alarmMs = 0;   // != 0 : le minuteur sonne
static void tickLed() {
  static uint32_t t = 0;
  if (millis() - t < 30) return;
  t = millis();
  float k = 0;
  bool show = cfg.ledMode != 0 && cur == SCR_PLAY && !(cfg.ledNightOff && gNight);
  if (show) {
    float breath = 0.45f + 0.55f * (0.5f + 0.5f * sinf(millis() / 1000.0f * 2.2f));
    if (np.state != "playing")      k = 0.15f;
    else if (cfg.ledMode == 1)      k = 1.0f;
    else if (cfg.ledMode == 2)      k = breath;
    else {
      bool live = vizN > 0 && millis() - vizRxMs < 600;
      k = live ? constrain(0.08f + vizBass, 0.0f, 1.0f) : breath;
      vizBass *= 0.9f;
    }
  }
  uint32_t a = dynAccent ? dynAccent : cfg.accent;
  float s = powf(k * cfg.ledBri / 100.0f, 1.8f);
  if (alarmMs) s = (millis() / 250) & 1 ? 1.0f : 0.0f;   // fin du minuteur
  ledPwm((uint8_t)(((a >> 16) & 0xFF) * s), (uint8_t)(((a >> 8) & 0xFF) * s), (uint8_t)((a & 0xFF) * s));
}
