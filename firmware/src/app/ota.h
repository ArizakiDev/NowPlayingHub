// Mise a jour par Wi-Fi
#pragma once

bool otaDenied = false, otaOk = false, otaReady = false;
size_t otaTotal = 0, otaWritten = 0;
int otaLastPct = -1;

static int otaPct = 0;
static void sceneOta(Canvas& g) {
  char b[8]; sprintf(b, "%d %%", otaPct);
  g.glass(30, 66, 260, 108, 20);
  g.text(160, 92, "Mise à jour", F_L, INK, 256, CENTER);
  g.text(160, 116, "Ne débranche pas la carte", F_M, INK, DIM, CENTER);
  bar(g, 52, 137, 170, 8, otaPct / 100.0f, accentText);
  g.text(268, 141, b, F_B, INK, 256, RIGHT);
}
static void drawOtaScreen(int pct) {
  otaPct = max(pct, 0); otaScreen = true;
  if (pct < 0) paintAll(); else paint(46, 130, 230, 22);
}

void handleUpdateDone() {
  if (otaDenied) {
    server.send(403, "application/json", "{\"ok\":false,\"error\":\"token\"}");
    return;
  }
  bool ok = otaOk && !Update.hasError();
  server.send(ok ? 200 : 500, "application/json",
              ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"update\"}");
  if (ok) { delay(600); ESP.restart(); }
  otaScreen = false;
  cur = SCR_NONE;
}

void handleUpdateUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaDenied = !tokenOk(server.arg("token"));
    otaOk = false; otaReady = false; otaWritten = 0; otaLastPct = -1;
    otaTotal = (size_t)server.arg("size").toInt();
    if (otaDenied) return;
    drawOtaScreen(-1);
    otaReady = Update.begin(otaTotal > 0 ? otaTotal : UPDATE_SIZE_UNKNOWN);
    if (!otaReady) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    feedLoopWDT();   // un envoi lent ne doit pas passer pour un blocage
    if (otaDenied || !otaReady) return;
    if (Update.write(up.buf, up.currentSize) != up.currentSize) { Update.printError(Serial); otaReady = false; return; }
    otaWritten += up.currentSize;
    int pct = otaTotal ? (int)min((size_t)100, (otaWritten * 100) / otaTotal) : 0;
    if (pct != otaLastPct && pct % 2 == 0) { otaLastPct = pct; drawOtaScreen(pct); }
  } else if (up.status == UPLOAD_FILE_END) {
    if (otaDenied || !otaReady) return;
    otaOk = Update.end(true);
    if (!otaOk) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (!otaDenied) Update.abort();
  }
}
