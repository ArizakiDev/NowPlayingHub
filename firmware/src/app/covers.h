// Pochette decodee en memoire (120x120) : dessin, vignette et couleurs du fond
#pragma once

static const int COVER_SZ = 120;
static uint16_t* coverPx = nullptr;      // sert aussi de planche de 4 vignettes a la page Recents
static uint16_t  coverMini[46 * 46];
static String    coverPxId;              // pochette actuellement decodee
static bool     miniOk = false;
static bool     ambStale = false;        // le fond a ete emprunte par la galerie
static uint16_t  iconPx[24 * 24];
static String    iconPxId;

static bool coverReady() { return miniOk; }
static const uint16_t* coverSmall() { return coverMini; }

static bool decodeTo(uint16_t* dst, int w, int h, int x, int y, const uint8_t* buf, size_t len, int maxDim, const char* tag, int scale = 1) {
  if (!dst || !buf || len < 4) return false;
  uint16_t jw = 0, jh = 0;
  JRESULT r = TJpgDec.getJpgSize(&jw, &jh, buf, (uint32_t)len);
  if (r != JDR_OK || !jw || !jh || jw > maxDim || jh > maxDim) {
    Serial.printf("[%s] en-tete JPEG refuse : %s (%ux%u, %u o)\n", tag, diag::jpegErr((int)r), (unsigned)jw, (unsigned)jh, (unsigned)len);
    return false;
  }
  jpgDst = dst; jpgDstW = w; jpgDstH = h;
  TJpgDec.setJpgScale(scale);
  r = TJpgDec.drawJpg(x, y, buf, (uint32_t)len);
  TJpgDec.setJpgScale(1);
  jpgDst = nullptr;
  if (r != JDR_OK) Serial.printf("[%s] decodage echoue : %s\n", tag, diag::jpegErr((int)r));
  return r == JDR_OK;
}

static bool coverValid() { return coverLen > 0 && np.coverId.length() && coverIdStored == np.coverId; }

// Met a jour l'image decodee et le fond. A appeler avant d'afficher un ecran qui en depend.
static void coverRefresh() {
  static uint32_t ambKey = 0xFFFFFFFF;
  static String ambId;
  if (ambStale) { ambStale = false; ambId = ""; ambKey = 0xFFFFFFFF; }
  if (!hasTrack) { miniOk = false; coverPxId = ""; }
  else if (coverValid()) {
    if (coverPxId != coverIdStored && coverPx) {
      memset(coverPx, 0, COVER_SZ * COVER_SZ * 2);
      if (decodeTo(coverPx, COVER_SZ, COVER_SZ, 0, 0, coverBuf, coverLen, 240, "cover-draw")) {
        coverPxId = coverIdStored; miniOk = true;
        for (int y = 0; y < 46; y++) for (int x = 0; x < 46; x++) coverMini[y * 46 + x] = coverPx[(y * 120 / 46) * COVER_SZ + x * 120 / 46];
      } else {
        const String bad = coverIdStored;
        registerCoverFail(bad, "decodage TJpgDec");
        sdDrop(SD_DIR_S, bad);
        coverLen = 0; coverIdStored = ""; coverPxId = ""; miniOk = false;
      }
    }
  } else if (coverPxId.length() && coverPxId != np.coverId) { coverPxId = ""; miniOk = false; }

  if (coverPxId.length()) {
    if (ambId != coverPxId) { ambId = coverPxId; ambKey = 0xFFFFFFFF; ambientFromImage(coverPx, COVER_SZ); }
  } else if (!hasTrack || !np.coverId.length()) {   // pochette en route : on garde le fond actuel
    const uint32_t k = dynAccent ? dynAccent : cfg.accent;
    if (k != ambKey || ambId.length()) { ambKey = k; ambId = ""; ambientFromAccent(accent); }
  }
  if (iconLen > 0 && iconPxId != iconIdStored) {
    memset(iconPx, 0, sizeof(iconPx));
    iconPxId = decodeTo(iconPx, 24, 24, 0, 0, iconBuf, iconLen, 64, "icon") ? iconIdStored : String();
    if (!iconPxId.length()) iconLen = 0;
  }
}
static bool coverShown() { return coverPxId.length() && coverPxId == np.coverId; }
