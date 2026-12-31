// Configuration de la veille, pages web et portail
#pragma once

void handleGetIdleConfig() {
  JsonDocument d;
  d["lat"]    = idleCfg.lat;
  d["lon"]    = idleCfg.lon;
  d["loc"]    = idleCfg.loc;
  d["rssUrl"] = idleCfg.rssUrl;
  d["tz"]     = idleCfg.tz;
  String out; serializeJson(d, out);
  server.send(200, "application/json", out);
}
void handlePostIdleConfig() {
  JsonDocument d;
  if (!server.hasArg("plain") || deserializeJson(d, server.arg("plain"))) {
    server.send(400, "application/json", "{\"ok\":false}"); return;
  }
  const float  oLat = idleCfg.lat, oLon = idleCfg.lon;
  const String oRss = idleCfg.rssUrl, oTz = idleCfg.tz;
  if (!d["lat"].isNull())    idleCfg.lat    = d["lat"].as<float>();
  if (!d["lon"].isNull())    idleCfg.lon    = d["lon"].as<float>();
  if (!d["loc"].isNull())    idleCfg.loc    = d["loc"].as<String>();
  if (!d["rssUrl"].isNull()) idleCfg.rssUrl = d["rssUrl"].as<String>();
  if (!d["tz"].isNull() && d["tz"].as<String>().length() > 2) {
    idleCfg.tz = d["tz"].as<String>();
    setenv("TZ", idleCfg.tz.c_str(), 1);
    tzset();
  }
  saveIdleConfig();
  if (fabsf(idleCfg.lat - oLat) > 0.0001f || fabsf(idleCfg.lon - oLon) > 0.0001f || idleCfg.rssUrl != oRss || idleCfg.tz != oTz) {
    lastWxFetch  = 0;
    firstFetchDone = false;
  }
  handleGetIdleConfig();
}
static String htmlEsc(String t) {
  t.replace("&", "&amp;"); t.replace("<", "&lt;"); t.replace(">", "&gt;"); t.replace("\"", "&quot;");
  return t;
}

static const char PAGE_HEAD[] =
  "<!DOCTYPE html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
  "<title>Now Playing</title><style>body{font:16px system-ui,sans-serif;background:#0e0e14;color:#f2f2f6;margin:0;padding:20px;max-width:480px}"
  "h1{font-size:20px}h2{font-size:15px;margin-top:28px;color:#8d8da0}input,button{width:100%;box-sizing:border-box;padding:10px;margin:6px 0 12px;"
  "border-radius:8px;border:1px solid #333;background:#171722;color:#fff;font:inherit}button{background:#fa2d48;border:0;font-weight:600}"
  "td{padding:3px 14px 3px 0;color:#bbb}small{color:#8d8da0}</style></head><body>";

void handlePortalPage() {
  String h = PAGE_HEAD;
  h += "<h1>Connecter la carte au Wi-Fi</h1><form method=POST action=/wifi>";
  h += "<label>Reseau</label><input name=ssid list=nets required autocomplete=off><datalist id=nets>" + portalNets + "</datalist>";
  h += "<label>Mot de passe</label><input name=pass type=password autocomplete=off>";
  h += "<label>Jeton de mise a jour (optionnel)</label><input name=tok autocomplete=off placeholder='a recopier dans l appli PC'>";
  h += "<button>Enregistrer et redemarrer</button></form><small>Seuls les reseaux 2,4 GHz sont pris en charge.</small></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
}

void handleRoot() {
  if (portalActive) { handlePortalPage(); return; }
  String h = PAGE_HEAD;
  h += "<h1>Now Playing</h1><table>";
  h += "<tr><td>Firmware</td><td>v" FW_VERSION "</td></tr>";
  h += "<tr><td>Wi-Fi</td><td>" + htmlEsc(WiFi.SSID()) + " (" + String(WiFi.RSSI()) + " dBm)</td></tr>";
  h += "<tr><td>Adresse</td><td>" + WiFi.localIP().toString() + " / " HOSTNAME ".local</td></tr>";
  h += "<tr><td>Allume depuis</td><td>" + String(millis() / 60000UL) + " min</td></tr>";
  h += "<tr><td>Memoire libre</td><td>" + String(ESP.getFreeHeap() / 1024) + " Ko</td></tr>";
  h += "<tr><td>Lecture</td><td>" + (hasTrack ? htmlEsc(np.state + " - " + np.title) : String("rien")) + "</td></tr></table>";
  h += "<h2>Actions (jeton requis)</h2>";
  h += "<form method=POST action=/api/reboot><input name=token type=password placeholder='Jeton (OTA_TOKEN)'><button>Redemarrer la carte</button></form>";
  h += "<form method=POST action=/api/wifireset><input name=token type=password placeholder='Jeton (OTA_TOKEN)'><button>Oublier le Wi-Fi</button></form>";
  h += "<small>Reglages complets : panel de l'appli PC.</small></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
}

void handlePortalSave() {
  if (!portalActive) { server.send(403, "text/plain", "interdit"); return; }
  String ssid = server.arg("ssid"), pass = server.arg("pass");
  ssid.trim();
  if (!ssid.length()) { server.send(400, "text/plain", "SSID vide"); return; }
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  String tok = server.arg("tok"); tok.trim();
  if (tok.length() >= 4 && tok.length() <= 64) prefs.putString("otk", tok);
  prefs.end();
  server.send(200, "text/html; charset=utf-8", String(PAGE_HEAD) +
    "<h1>Enregistre</h1><p>La carte redemarre et se connecte a &laquo; " + htmlEsc(ssid) + " &raquo;.</p></body></html>");
  delay(800);
  ESP.restart();
}

void handleReboot() {
  if (!tokenOk(server.arg("token"))) { server.send(403, "text/plain", "jeton refuse"); return; }
  server.send(200, "text/html; charset=utf-8", String(PAGE_HEAD) + "<p>Redemarrage...</p></body></html>");
  delay(400);
  ESP.restart();
}

void handleWifiReset() {
  if (!tokenOk(server.arg("token"))) { server.send(403, "text/plain", "jeton refuse"); return; }
  prefs.begin("wifi", false);
  prefs.clear();
  prefs.putString("otk", otaToken);
  prefs.end();
  server.send(200, "text/html; charset=utf-8", String(PAGE_HEAD) + "<p>Wi-Fi oublie, la carte redemarre.</p></body></html>");
  delay(400);
  ESP.restart();
}

void handleNotFound() {
  if (portalActive) {
    server.sendHeader("Location", "http://192.168.4.1/");
    server.send(302, "text/plain", "");
    return;
  }
  server.send(404, "text/plain", "not found");
}
