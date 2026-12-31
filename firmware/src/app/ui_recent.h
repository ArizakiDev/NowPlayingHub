// Ecoutes recentes : journal et pochettes ranges sur la carte SD
#pragma once

static const char* HIST_FILE = "/np_hist.txt";
struct HistItem { uint32_t t; char id[26], title[72], artist[48]; };
static const int HIST_N = 12;
static HistItem* hist = nullptr;   // alloue seulement quand la page est ouverte
static int  histN = 0, histPage = 0;
static bool histThumb[4];

// Un morceau est note apres 15 s d'ecoute.
static void tickHistory() {
  static String last, now;
  static uint32_t since = 0;
  static uint32_t chk = 0;
  if (millis() - chk < 1000) return;
  chk = millis();
  if (!hasTrack || np.state != "playing" || !sdOk || !cfg.sdCache) { since = millis(); return; }
  const String key = np.title + "\t" + np.artist;
  if (key != now) { now = key; since = millis(); return; }
  if (key == last || millis() - since < 15000) return;
  last = key;
  struct tm t;
  if (!timeNow(&t)) return;
  sdBus();
  if (File f = SD.open(HIST_FILE, FILE_APPEND)) {
    f.printf("%u\t%s\t%s\n", (unsigned)time(nullptr), np.coverId.length() ? np.coverId.c_str() : "-", key.c_str());
    f.close();
  }
  touchBus();
}

static void histLoad() {
  histN = 0;
  if (!hist) hist = (HistItem*)malloc(sizeof(HistItem) * HIST_N);
  if (!hist || !sdOk) return;
  sdBus();
  File f = SD.open(HIST_FILE, FILE_READ);
  if (f) {
    const size_t sz = f.size(), n = min(sz, (size_t)3000);
    char* buf = (char*)malloc(n + 1);
    if (buf) {
      f.seek(sz - n); f.read((uint8_t*)buf, n); buf[n] = 0;
      char* end = buf + n;
      while (end > buf && histN < HIST_N) {   // de la derniere ligne vers la premiere
        while (end > buf && (end[-1] == '\n' || end[-1] == '\r')) *--end = 0;
        char* s = end;
        while (s > buf && s[-1] != '\n') s--;
        if (s == buf && n < sz) break;        // ligne coupee par la lecture partielle
        char *a = strchr(s, '\t'), *b = a ? strchr(a + 1, '\t') : nullptr, *c = b ? strchr(b + 1, '\t') : nullptr;
        if (c) {
          *a = *b = *c = 0;
          HistItem& h = hist[histN++];
          h.t = strtoul(s, nullptr, 10);
          strlcpy(h.id, a + 1, sizeof(h.id)); strlcpy(h.title, b + 1, sizeof(h.title)); strlcpy(h.artist, c + 1, sizeof(h.artist));
        }
        end = s;
      }
      free(buf);
    }
    f.close();
  }
  touchBus();
}

static void histThumbs() {
  coverPxId = "";   // la memoire de la pochette sert de planche de 4 vignettes de 60 px
  uint8_t* buf = (uint8_t*)malloc(COVER_MAX_BYTES);
  for (int i = 0; i < 4; i++) {
    const int k = histPage * 4 + i;
    size_t len = 0;
    histThumb[i] = buf && k < histN && sdLoad(SD_DIR_S, hist[k].id, buf, COVER_MAX_BYTES, len) &&
                   decodeTo(coverPx, COVER_SZ, COVER_SZ, (i & 1) * 60, (i >> 1) * 60, buf, len, 120, "vignette", 2);
  }
  free(buf);
  touchBus();
}
static void openRecent() { histPage = 0; histLoad(); histThumbs(); go(SCR_RECENT); }
static void closeRecent() { free(hist); hist = nullptr; histN = 0; }
static void recentPage(int d) {
  const int pages = max(1, (histN + 3) / 4), p = constrain(histPage + d, 0, pages - 1);
  if (p != histPage) { histPage = p; histThumbs(); paintAll(); }
}

static void sceneRecent(Canvas& g) {
  header(g, "Récents");
  if (!histN) {
    g.glass(10, 84, 300, 72, 18);
    g.text(160, 110, sdOk ? "Rien pour l'instant" : "Carte SD absente ou désactivée", F_B, INK, 256, CENTER, 280);
    g.text(160, 131, sdOk ? "Les morceaux écoutés s'afficheront ici" : "Active le cache SD dans l'appli PC", F_M, INK, DIM, CENTER, 280);
    return;
  }
  const int pages = (histN + 3) / 4;
  for (int p = 0; p < pages && pages > 1; p++) g.circle(300 - (pages - 1 - p) * 13, 20, 3.2f, INK, p == histPage ? 256 : 80);
  struct tm now, t; timeNow(&now);
  for (int i = 0; i < 4 && histPage * 4 + i < histN; i++) {
    const HistItem& h = hist[histPage * 4 + i];
    const int x = 10 + (i & 1) * 152, y = 41 + (i >> 1) * 98;
    g.glass(x, y, 148, 93, 16);
    if (histThumb[i]) g.image(x + 8, y + 8, 48, 48, coverPx + ((i >> 1) * 60 + 6) * COVER_SZ + (i & 1) * 60 + 6, COVER_SZ, 10);
    else { g.fill(x + 8, y + 8, 48, 48, 10, INK, 36); note(g, x + 33, y + 33, 0.9f, INK, FAINT); }
    const time_t w = h.t; localtime_r(&w, &t);
    char b[16];
    if (t.tm_yday == now.tm_yday && t.tm_year == now.tm_year) sprintf(b, "%02d:%02d", t.tm_hour, t.tm_min);
    else sprintf(b, "%s %d", DAY_S[t.tm_wday], t.tm_mday);
    g.text(x + 66, y + 32, b, F_L, INK, DIM);
    g.text(x + 9, y + 67, h.title, F_B, INK, 256, LEFT, 131);
    g.text(x + 9, y + 82, h.artist, F_S, INK, DIM, LEFT, 131);
  }
}
