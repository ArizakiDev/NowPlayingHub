// Position de lecture, heure, mise en forme du texte
#pragma once


static String newsFullStr = "";

float curPos() {
  float p = basePos;
  if (np.state == "playing") p += (millis() - baseMs) / 1000.0f;
  if (np.duration > 0 && p > np.duration) p = np.duration;
  if (p < 0) p = 0;
  return p;
}

void fmtTime(int s, char* out, size_t n) {
  if (s < 0) s = 0;
  int h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
  if (h > 0) snprintf(out, n, "%d:%02d:%02d", h, m, sec);
  else       snprintf(out, n, "%d:%02d", m, sec);
}

static bool ntpConfigured = false;
static bool ntpSynced     = false;

static void ensureNtp() {
  if (!ntpSynced) {
    struct tm t;
    if (timeNow(&t)) ntpSynced = true;
  }
}

static String clockStr() {
  struct tm t;
  if (!timeNow(&t)) return "--:--";
  char buf[6];
  snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
  return buf;
}
