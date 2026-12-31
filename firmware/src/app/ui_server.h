// Serveur domestique : etat releve par l'appli PC (la carte n'est pas forcement sur le meme reseau)
#pragma once

struct ServerData {
  bool on = false, ok = false;   // configure dans l'appli / serveur joignable
  uint32_t atMs = 0, up = 0, rx = 0, tx = 0;   // rx, tx : octets par seconde
  float cpu = 0, load = 0, ramU = 0, ramT = 0, dskU = 0, dskT = 0;   // Go
  int temp = -1, gpu = -1, gpuT = -1, svcN = 0, nProj = 0, nBad = 0;
  char name[20] = "", os[32] = "", bad[40] = "";
  struct Proj {
    char n[22] = "", msg[64] = "", etat[16] = "";
    uint8_t s = 0;                    // 0 en panne, 1 en ligne, 2 construction
    uint16_t port = 0; int16_t http = 0;   // http : 0 pas de page web, -1 pas de reponse, sinon code
    uint32_t date = 0;                // mise en ligne
    int16_t ms[30]; uint8_t nMs = 0;  // temps de reponse, une mesure par minute ; -1 : echec
  } proj[10];
  char host[24] = "";
};
static ServerData srv;
static bool    srvDirty = false;
static uint8_t srvTab = 0;
static int8_t  srvProj = -1;   // fiche ouverte

static bool srvStale() { return millis() - srv.atMs > 120000; }
static int  srvAlerts() { int n = srv.nBad; for (int i = 0; i < srv.nProj; i++) n += srv.proj[i].s == 0; return n; }
static const char* srvState(RGB& col) {
  if (srvStale()) { col = AMBER; return "PC éteint"; }
  if (!srv.ok) { col = BAD; return "Injoignable"; }
  if (srvAlerts()) { col = BAD; return "Alerte"; }
  col = OK_; return "En ligne";
}
static const char* goTxt(char* b, float v) {   // 5,1 ou 452
  if (v >= 100) sprintf(b, "%d", (int)lroundf(v)); else sprintf(b, "%d,%d", (int)(v * 10 + 0.5f) / 10, (int)(v * 10 + 0.5f) % 10);
  return b;
}
static const char* rateTxt(char* b, uint32_t o) {
  char t[12];
  if (o < 1000000) sprintf(b, "%u Ko/s", (unsigned)((o + 500) / 1000)); else sprintf(b, "%s Mo/s", goTxt(t, o / 1e6f));
  return b;
}

static char srvOpen[22] = "";
static void handleServer() {
  JsonDocument d;
  if (!server.hasArg("plain") || deserializeJson(d, server.arg("plain"))) { server.send(400, "application/json", "{\"ok\":false}"); return; }
  srv.on = d["on"] | false;
  srv.ok = d["ok"] | false;
  srv.atMs = millis();
  if (srv.ok) {   // injoignable : on garde les dernieres valeurs connues
    strlcpy(srv.name, d["name"] | "", sizeof(srv.name)); strlcpy(srv.os, d["os"] | "", sizeof(srv.os)); strlcpy(srv.bad, d["bad"] | "", sizeof(srv.bad));
    srv.up = d["up"] | 0u; srv.rx = d["rx"] | 0u; srv.tx = d["tx"] | 0u;
    srv.cpu = d["cpu"] | 0.0f; srv.load = d["load"] | 0.0f;
    srv.ramU = d["ramU"] | 0.0f; srv.ramT = d["ramT"] | 0.0f; srv.dskU = d["dskU"] | 0.0f; srv.dskT = d["dskT"] | 0.0f;
    srv.temp = d["temp"] | -1; srv.gpu = d["gpu"] | -1; srv.gpuT = d["gpuT"] | -1;
    srv.svcN = d["svcN"] | 0; srv.nBad = d["nBad"] | 0;
    strlcpy(srv.host, d["host"] | "", sizeof(srv.host));
    if (srvProj >= 0) strlcpy(srvOpen, srv.proj[srvProj].n, sizeof(srvOpen));
    srv.nProj = 0;
    for (JsonObject p : d["proj"].as<JsonArray>()) {
      if (srv.nProj == 10) break;
      ServerData::Proj& q = srv.proj[srv.nProj++];
      strlcpy(q.n, p["n"] | "", sizeof(q.n)); cleanUTF8Into(p["m"] | "", q.msg, sizeof(q.msg)); cleanUTF8Into(p["e"] | "", q.etat, sizeof(q.etat));
      q.s = p["s"] | 0; q.port = p["p"] | 0; q.http = p["h"] | 0; q.date = p["d"] | 0u;
      q.nMs = 0;
      for (JsonVariant v : p["t"].as<JsonArray>()) if (q.nMs < 30) q.ms[q.nMs++] = v | -1;
    }
  }
  if (srvProj >= 0 && srv.ok) {   // l'ordre peut changer (pannes d'abord) : on reste sur le meme projet
    int k = 0; while (k < srv.nProj && strcmp(srv.proj[k].n, srvOpen)) k++;
    srvProj = k < srv.nProj ? k : -1;
  }
  srvDirty = true;
  server.send(200, "application/json", "{\"ok\":true}");
}

static void srvCard(Canvas& g, int i, const char* name, float pct, const char* right, const char* sub) {
  const int x = 10 + (i & 1) * 153, y = 41 + (i >> 1) * 82;
  char b[12];
  g.glass(x, y, 147, 77, 16);
  g.text(x + 13, y + 15, name, F_M, INK, DIM, LEFT, 90);
  g.text(x + 135, y + 15, right, F_B, INK, 256, RIGHT);
  sprintf(b, "%d %%", (int)lroundf(pct));
  g.text(x + 13, y + 39, b, F_H, INK);
  g.text(x + 135, y + 43, sub, F_S, INK, DIM, RIGHT, 76);
  bar(g, x + 13, y + 61, 121, 5, pct / 100, pct > 85 ? BAD : accentText);
}
static RGB projCol(const ServerData::Proj& p) { return p.s == 1 ? OK_ : p.s == 2 ? AMBER : BAD; }
static void sceneProject(Canvas& g, const ServerData::Proj& p) {
  char b[64], c[16];
  header(g, p.n, 170);
  sprintf(b, "%d / %d", srvProj + 1, srv.nProj);
  g.text(306, 20, b, F_M, INK, DIM, RIGHT);
  g.glass(10, 41, 300, 102, 18);
  const char* L[4] = { "État", "Adresse", "Mis en ligne", "Réponse" };
  for (int i = 0; i < 4; i++) {
    const int y = 55 + i * 25;
    RGB col = INK;
    if (i == 0) { strlcpy(b, p.etat[0] ? p.etat : "inconnu", sizeof(b)); if ((uint8_t)b[0] < 0x80) b[0] = toupper(b[0]); col = projCol(p); }
    else if (i == 1) { if (p.port) snprintf(b, sizeof(b), "%s:%u", srv.host, (unsigned)p.port); else strcpy(b, "pas de page web"); }
    else if (i == 2) {
      const time_t t = p.date; struct tm m; localtime_r(&t, &m);
      if (p.date) sprintf(b, "%d %s à %02d:%02d", m.tm_mday, MONTHS[m.tm_mon], m.tm_hour, m.tm_min); else strcpy(b, "–");
    } else if (!p.http) strcpy(b, "–");
    else if (p.http < 0) { strcpy(b, "aucune"); col = BAD; }
    else { snprintf(b, sizeof(b), "%d ms (code %d)", p.nMs ? p.ms[p.nMs - 1] : 0, p.http); if (p.http >= 500) col = BAD; }
    g.text(24, y, L[i], F_M, INK, DIM);
    g.text(296, y, b, F_B, col, 256, RIGHT, 180);
    if (i) g.fill(24, y - 13, 272, 1, 0, INK, 26);
  }
  g.glass(10, 149, 300, 85, 18);
  if (!p.http) {   // sans page web : seul le message du serveur est utile
    g.text(160, 191, p.msg[0] ? p.msg : "Aucun message", F_M, INK, DIM, CENTER, 276);
    return;
  }
  int top = 20, sum = 0, ok = 0;
  for (int i = 0; i < p.nMs; i++) if (p.ms[i] >= 0) { top = max(top, (int)p.ms[i]); sum += p.ms[i]; ok++; }
  g.text(24, 163, p.msg[0] ? p.msg : "Temps de réponse", F_S, INK, DIM, LEFT, p.msg[0] ? 272 : 170);
  if (ok && !p.msg[0]) { sprintf(c, "moy. %d ms", sum / ok); g.text(296, 163, c, F_S, INK, DIM, RIGHT); }
  for (int i = 0; i < 30; i++) {
    const int k = i - (30 - p.nMs), x = 24 + i * 9 + i / 10;   // la mesure la plus recente est a droite
    if (k < 0) g.fill(x, 222, 7, 3, 1, INK, 36);
    else if (p.ms[k] < 0) g.fill(x, 178, 7, 47, 2, BAD);
    else { const int h = max(3, p.ms[k] * 47 / top); g.fill(x, 225 - h, 7, h, 2, INK, k == p.nMs - 1 ? 240 : 130); }
  }
}
static void sceneServer(Canvas& g) {
  if (srvProj >= 0 && srvProj < srv.nProj) { sceneProject(g, srv.proj[srvProj]); return; }
  static const char* const T[3] = { "État", "Projets", "Détails" };
  char b[48], c[16], e[24];
  header(g, srv.name[0] ? srv.name : "Serveur", 130);
  RGB col; const char* st = srvState(col);
  g.text(306, 20, st, F_B, INK, 256, RIGHT);
  g.circle(306 - textW(F_B, st) - 11, 20, 4, col);
  tabs(g, T, srvTab);
  if (!srv.name[0]) {
    g.glass(10, 84, 300, 72, 18);
    g.text(160, 120, srv.on ? "En attente du serveur..." : "Adresse à indiquer dans l'appli PC", F_M, INK, DIM, CENTER, 280);
    return;
  }
  if (srvTab == 0) {
    if (srv.temp >= 0) sprintf(b, "%d°", srv.temp); else b[0] = 0;
    srvCard(g, 0, "Processeur", srv.cpu, b, "");
    sprintf(b, "%s Go", goTxt(c, srv.ramU)); sprintf(e, "/ %s Go", goTxt(c, srv.ramT));
    srvCard(g, 1, "Mémoire", srv.ramT > 0 ? srv.ramU * 100 / srv.ramT : 0, b, e);
    sprintf(b, "%s Go", goTxt(c, srv.dskU)); sprintf(e, "/ %s Go", goTxt(c, srv.dskT));
    srvCard(g, 2, "Disque", srv.dskT > 0 ? srv.dskU * 100 / srv.dskT : 0, b, e);
    if (srv.gpu >= 0) { if (srv.gpuT >= 0) sprintf(b, "%d°", srv.gpuT); else b[0] = 0; srvCard(g, 3, "Graphique", srv.gpu, b, ""); }
  } else if (srvTab == 1) {
    if (!srv.nProj) { g.glass(10, 84, 300, 72, 18); g.text(160, 120, "Aucun projet", F_M, INK, DIM, CENTER); }
    for (int i = 0; i < srv.nProj; i++) {
      const int x = 10 + (i & 1) * 153, y = 41 + (i >> 1) * 33;
      g.glass(x, y, 147, 28, 12);
      g.circle(x + 15, y + 14, 4, projCol(srv.proj[i]));
      g.text(x + 27, y + 14, srv.proj[i].n, F_B, INK, 256, LEFT, 112);
      zone(g, Z_ITEM0 + i, x, y, 147, 28, 12);
    }
  } else {
    g.glass(10, 41, 300, 160, 18);
    const char* L[6] = { "Allumé depuis", "Charge moyenne", "Reçu / envoyé", "Services", "Système", "Relevé" };
    for (int i = 0; i < 6; i++) {
      const int y = 56 + i * 26;
      RGB col2 = INK;
      if (i == 0) { const uint32_t h = srv.up / 3600; if (h >= 24) sprintf(b, "%u j %u h", (unsigned)(h / 24), (unsigned)(h % 24)); else sprintf(b, "%u h %02u", (unsigned)h, (unsigned)(srv.up / 60 % 60)); }
      else if (i == 1) goTxt(b, srv.load);
      else if (i == 2) { rateTxt(c, srv.rx); rateTxt(e, srv.tx); snprintf(b, sizeof(b), "%s / %s", c, e); }
      else if (i == 3) { if (srv.nBad) { snprintf(b, sizeof(b), "Arrêté : %s", srv.bad); col2 = BAD; } else sprintf(b, "%d actifs", srv.svcN); }
      else if (i == 4) strlcpy(b, srv.os, sizeof(b));
      else { const uint32_t s = (millis() - srv.atMs) / 1000; if (s < 60) strcpy(b, "à l'instant"); else sprintf(b, "il y a %u min", (unsigned)(s / 60)); }
      g.text(24, y, L[i], F_M, INK, DIM);
      g.text(296, y, b, F_B, col2, 256, RIGHT, 180);
      if (i) g.fill(24, y - 13, 272, 1, 0, INK, 26);
    }
  }
}
static void tickServer() {
  static uint32_t t = 0;
  if (zonePressed != Z_NONE || (!srvDirty && millis() - t < 20000)) return;
  if (cur == SCR_SERVER) paintAll();
  else if (cur == SCR_APPS && srvDirty) paintAll();
  srvDirty = false; t = millis();
}
