// Decodage JPEG et cache de pochettes sur carte SD
#pragma once

// Destination du decodeur JPEG : une image en memoire (dst), sinon l'ecran directement.
static uint16_t* jpgDst = nullptr;
static int jpgDstW = 0, jpgDstH = 0;
bool tftOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  if (!jpgDst) {
    if (y >= tft.height()) return false;
    tft.pushImage(x, y, w, h, bitmap);
    return true;
  }
  for (int j = 0; j < h; j++) {
    if (y + j < 0 || y + j >= jpgDstH) continue;
    for (int i = 0; i < w; i++)
      if (x + i >= 0 && x + i < jpgDstW) jpgDst[(y + j) * jpgDstW + x + i] = bitmap[j * w + i];
  }
  return true;
}

bool decodeJpegBody(uint8_t* buf, size_t cap, size_t& outLen, const char* tag = "img") {
  outLen = 0;
  if (!buf) { Serial.printf("[%s] buffer non alloue\n", tag); return false; }
  const String& b64 = server.arg("plain");
  const size_t n64 = b64.length();
  if (n64 < 8) { Serial.printf("[%s] corps vide/tronque (len=%u) : RAM ou timeout reseau ?\n", tag, (unsigned)n64); return false; }
  const size_t est = (n64 / 4) * 3;
  if (est > cap + 3) { Serial.printf("[%s] trop gros : ~%u o > %u o\n", tag, (unsigned)est, (unsigned)cap); return false; }
  size_t o = 0;
  int rc = mbedtls_base64_decode(buf, cap, &o, (const uint8_t*)b64.c_str(), n64);
  if (rc != 0 || o < 4 || buf[0] != 0xFF || buf[1] != 0xD8) {
    Serial.printf("[%s] base64/SOI invalide rc=%d o=%u\n", tag, rc, (unsigned)o);
    return false;
  }
  bool eoi = false;
  for (size_t i = o >= 8 ? o - 8 : 0; i + 1 < o; i++) if (buf[i] == 0xFF && buf[i + 1] == 0xD9) { eoi = true; break; }
  if (!eoi) { Serial.printf("[%s] JPEG tronque (pas de EOI), %u o\n", tag, (unsigned)o); return false; }
  outLen = o;
  return true;
}

static const int SD_CS = 5, SD_SCK = 18, SD_MISO = 19, SD_MOSI = 23;
static SPIClass sdSPI(VSPI);
static bool     sdOk = false;
static uint32_t sdCount = 0;
static bool     sdCounted = false;
static uint32_t sdSizeMB = 0;
static const char* SD_DIR_S = "/np_s";
static const char* SD_DIR_B = "/np_b";

// Le bus SPI est partage entre la carte SD (boucle) et le tactile (tache) : busMx protege le changement.
static SemaphoreHandle_t busMx = xSemaphoreCreateMutex();
static volatile uint8_t busOwner = 0;
static void sdBus() {
  if (busOwner == 1) return;
  xSemaphoreTake(busMx, portMAX_DELAY);
  touchSPI.end();
  sdSPI.end();
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  busOwner = 1;
  xSemaphoreGive(busMx);
}
static void touchBus() {
  if (busOwner == 0) return;
  xSemaphoreTake(busMx, portMAX_DELAY);
  sdSPI.end();
  touchSPI.end();
  touchSPI.begin(25, 39, 32, 33);
  busOwner = 0;
  xSemaphoreGive(busMx);
}

static void sdMount() {
  sdOk = false;
  sdBus();
  if (!SD.begin(SD_CS, sdSPI, 20000000) || SD.cardType() == CARD_NONE) {
    Serial.println("[sd] pas de carte");
    return;
  }
  sdOk = true;
  sdSizeMB = (uint32_t)(SD.cardSize() / (1024ULL * 1024ULL));
  SD.mkdir(SD_DIR_S);
  SD.mkdir(SD_DIR_B);
  sdCount = 0; sdCounted = false;
  Serial.printf("[sd] carte OK : %u Mo\n", (unsigned)sdSizeMB);
}

static void sdEnsureCount() {
  if (sdCounted || !sdOk) return;
  sdCounted = true; sdCount = 0;
  const char* dirs[2] = { SD_DIR_S, SD_DIR_B };
  for (int k = 0; k < 2; k++) {
    File d = SD.open(dirs[k]);
    if (!d) continue;
    File f = d.openNextFile();
    while (f) { sdCount++; f.close(); f = d.openNextFile(); }
    d.close();
  }
}

static String sdName(const char* dir, const String& id) {
  String o;
  for (size_t i = 0; i < id.length() && o.length() < 24; i++) {
    char c = id[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_') o += c;
  }
  if (!o.length()) return "";
  return String(dir) + "/" + o + ".jpg";
}

static bool sdLoad(const char* dir, const String& id, uint8_t* buf, size_t cap, size_t& outLen) {
  if (!sdOk || !cfg.sdCache || !buf) return false;
  String p = sdName(dir, id);
  if (!p.length()) return false;
  sdBus();
  File f = SD.open(p, FILE_READ);
  if (!f) return false;
  size_t n = f.size();
  bool ok = n > 4 && n <= cap && f.read(buf, n) == n && buf[0] == 0xFF && buf[1] == 0xD8;
  f.close();
  if (ok) outLen = n;
  return ok;
}

static void sdPrune() {
  uint32_t target = (uint32_t)cfg.sdMax * 2 * 9 / 10;
  const char* dirs[2] = { SD_DIR_S, SD_DIR_B };
  while (sdCount > target) {
    String victims[24];
    int got = 0;
    for (int k = 0; k < 2 && got < 24; k++) {
      File d = SD.open(dirs[k]);
      if (!d) continue;
      File f = d.openNextFile();
      while (f && got < 24) { victims[got++] = String(f.path()); f.close(); f = d.openNextFile(); }
      if (f) f.close();
      d.close();
    }
    if (!got) break;
    bool any = false;
    for (int i = 0; i < got; i++) if (SD.remove(victims[i])) { any = true; if (sdCount) sdCount--; }
    if (!any) break;
  }
}

static void sdSave(const char* dir, const String& id, const uint8_t* buf, size_t len) {
  if (!sdOk || !cfg.sdCache || !buf || len == 0) return;
  String p = sdName(dir, id);
  if (!p.length()) return;
  sdBus();
  sdEnsureCount();
  if (SD.exists(p)) return;
  File f = SD.open(p, FILE_WRITE);
  if (!f) return;
  size_t w = f.write(buf, len);
  f.close();
  if (w != len) { SD.remove(p); return; }
  sdCount++;
  if (sdCount > (uint32_t)cfg.sdMax * 2) sdPrune();
}

static void sdClear() {
  if (!sdOk) return;
  sdBus();
  const char* dirs[2] = { SD_DIR_S, SD_DIR_B };
  for (int pass = 0; pass < 40; pass++) {
    String victims[24];
    int got = 0;
    for (int k = 0; k < 2 && got < 24; k++) {
      File d = SD.open(dirs[k]);
      if (!d) continue;
      File f = d.openNextFile();
      while (f && got < 24) { victims[got++] = String(f.path()); f.close(); f = d.openNextFile(); }
      if (f) f.close();
      d.close();
    }
    if (!got) break;
    for (int i = 0; i < got; i++) SD.remove(victims[i]);
  }
  sdCount = 0;
}

static void sdDrop(const char* dir, const String& id) {
  if (!sdOk || !cfg.sdCache) return;
  String p = sdName(dir, id);
  if (!p.length()) return;
  sdBus();
  if (SD.exists(p) && SD.remove(p) && sdCount) sdCount--;
}

static void registerCoverFail(const String& id, const char* why) {
  if (id != coverFailId) { coverFailId = id; coverFails = 0; }
  if (coverFails < 255) coverFails++;
  coverFailMs = millis();
  Serial.printf("[cover] ECHEC %u/%u (%s) id=%s | free=%u maxBlk=%u\n", (unsigned)coverFails, (unsigned)COVER_MAX_FAILS,
                why, id.c_str(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
}
