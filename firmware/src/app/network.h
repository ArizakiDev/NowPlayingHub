// Connexion Wi-Fi et portail de configuration
#pragma once

bool netWasUp = false, serverStarted = false;

static bool is24GHz(int32_t ch) { return ch >= 1 && ch <= 13; }

static int pick24GHz(int n, uint8_t* bssidOut) {
  int bestRssi = -9999, bestCh = -1;
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) != wifiSsid) continue;
    int ch = WiFi.channel(i);
    if (!is24GHz(ch)) { Serial.printf("[scan] ignore %s ch%d (5 GHz)\n", WiFi.BSSIDstr(i).c_str(), ch); continue; }
    int rssi = WiFi.RSSI(i);
    Serial.printf("[scan] %s ch%d rssi=%d\n", WiFi.BSSIDstr(i).c_str(), ch, rssi);
    if (rssi > bestRssi) { bestRssi = rssi; bestCh = ch; memcpy(bssidOut, WiFi.BSSID(i), 6); }
  }
  return bestCh;
}
static int scanFor24GHz(uint8_t* bssidOut) {
  int n = WiFi.scanNetworks( false,  false);
  int ch = pick24GHz(n, bssidOut);
  WiFi.scanDelete();
  return ch;
}

void startPortal() {
  if (portalActive) return;
  Serial.println("[wifi] mode configuration (portail captif)");
  WiFi.mode(WIFI_AP_STA);
  int n = WiFi.scanNetworks(false, false);
  portalNets = "";
  for (int i = 0; i < n; i++) {
    if (!is24GHz(WiFi.channel(i))) continue;
    portalNets += "<option value=\"" + htmlEsc(WiFi.SSID(i)) + "\">";
  }
  WiFi.scanDelete();
  WiFi.softAP(PORTAL_SSID);
  dnsServer.start(53, "*", WiFi.softAPIP());
  if (!serverStarted) { server.begin(); serverStarted = true; }
  portalActive = true;
  cur = SCR_NONE;
}

void stopPortal() {
  if (!portalActive) return;
  dnsServer.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  portalActive = false;
}

static String wifiReasonText(uint8_t r) {
  switch (r) {
    case 201: return "SSID introuvable";
    case 202: return "Mot de passe incorrect";
    case 204: return "Echec handshake";
    case 200: return "Beacon timeout";
    case 36:  return "Rejet routeur (band steering?)";
    case 6:   return "Non authentifie (router?)";
    default:  return "Err " + String(r);
  }
}

// Identifiants integres a la compilation (config.h) : copies en NVS une fois la connexion reussie,
// pour qu'une mise a jour vers le firmware public ne fasse pas perdre le Wi-Fi ni le jeton.
static void wifiPersist() {
  prefs.begin("wifi", false);
  if (!prefs.isKey("ssid") && wifiSsid.length()) {
    prefs.putString("ssid", wifiSsid);
    prefs.putString("pass", wifiPass);
  }
  if (!prefs.isKey("otk")) prefs.putString("otk", otaToken);
  prefs.end();
}

void wifiTask() {
  static uint32_t lastTry   = 0;
  static uint32_t lastNtpRetry = 0;
  bool up = (WiFi.status() == WL_CONNECTED);
  if (const uint8_t r = wifiReason) { wifiReason = 0; if (!up) wifiError = wifiReasonText(r); }
  if (up && !netWasUp) {
    Serial.printf("[wifi] connecte, IP %s\n", WiFi.localIP().toString().c_str());
    wifiError = "";
    everConnected = true;
    wifiFastSave(WiFi.channel(), WiFi.BSSID());
    wifiPersist();
    stopPortal();
    MDNS.end();
    if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
    if (!serverStarted) { server.begin(); serverStarted = true; }
    if (!vizUdpOn) { vizUdp.begin(VIZ_PORT); vizUdpOn = true; }
    if (!ntpConfigured) {
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      setenv("TZ", idleCfg.tz.c_str(), 1);
      tzset();
      ntpConfigured = true;
      Serial.println("[ntp] configuration lancee");
    }
    cur = SCR_NONE;
  }
  netWasUp = up;
  if (!up && wifiError != lastShownWifiErr) {
    lastShownWifiErr = wifiError;
    cur = SCR_NONE;
  }
  if (up && ntpConfigured && !ntpSynced && millis() - lastNtpRetry > 10000) {
    lastNtpRetry = millis();
    ensureNtp();
    if (ntpSynced) {
      Serial.println("[ntp] synchronise OK");
    }
  }
  if (!up && !portalActive && (wifiSsid.length() == 0 || (!everConnected && millis() > 90000UL))) startPortal();
  static bool     scanRunning = false;
  static uint32_t scanStart   = 0;
  if (up) { scanRunning = false; return; }
  if (wifiSsid.length()) {
    if (!scanRunning && millis() - lastTry > (portalActive ? 60000UL : 10000UL)) {
      lastTry = millis();
      Serial.println("[wifi] scan + reconnexion 2.4 GHz...");
      WiFi.disconnect();
      WiFi.scanNetworks( true,  false);
      scanRunning = true; scanStart = millis();
    } else if (scanRunning) {
      const int n = WiFi.scanComplete();
      if (n == WIFI_SCAN_RUNNING && millis() - scanStart < 12000UL) return;
      scanRunning = false;
      uint8_t bssid[6];
      const int ch = (n > 0) ? pick24GHz(n, bssid) : -1;
      WiFi.scanDelete();
      if (ch > 0) {
        Serial.printf("[wifi] connexion au BSSID 2.4 GHz, ch%d\n", ch);
        WiFi.begin(wifiSsid.c_str(), wifiPass.c_str(), ch, bssid);
      } else {
        Serial.println("[wifi] aucun AP 2.4 GHz trouve, essai sans BSSID");
        WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
      }
    }
  }
}
