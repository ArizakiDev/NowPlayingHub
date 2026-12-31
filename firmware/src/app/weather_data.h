// Donnees de veille et releve Open-Meteo
#pragma once

uint32_t pausedSince  = 0;
bool     forcedIdle   = false;

struct DayForecast { float tMax = 0, tMin = 0; int code = 0; };
struct HourFc { int8_t t = 0; uint8_t pop = 0, code = 0, hour = 0; };
struct NewsMeta { String desc, when, src; };
static const size_t NEWS_DESC_MAX = 320;
struct IdleInfo {
  float  temp        = 0;
  float  feelsLike   = 0;
  float  humidity    = 0;
  float  uvIndex     = 0;
  int    weatherCode = -1;
  String description;
  float  windSpeed   = 0;
  String location;
  String sunrise;
  String sunset;
  String news[10];
  int    newsCount   = 0;
  NewsMeta newsMeta[10];
  bool   hasData     = false;
  DayForecast forecast[7];
  int    forecastDays = 0;
  HourFc hourly[12];
  int    hourlyN = 0;
  float  pressure = 0;
} idleData;

struct IdleNetConfig {
  float  lat    = 50.8504f;
  float  lon    = 4.3517f;
  String loc    = "Bruxelles";
  String rssUrl = "https://news.google.com/rss?hl=fr&gl=FR&ceid=FR:fr";
  String tz     = "CET-1CEST,M3.5.0,M10.5.0/3";
} idleCfg;

void loadIdleConfig() {
  prefs.begin("idle", true);
  idleCfg.lat     = prefs.getFloat("ilat",  50.8504f);
  idleCfg.lon     = prefs.getFloat("ilon",  4.3517f);
  idleCfg.loc    = prefs.getString("iloc", "Bruxelles");
  idleCfg.rssUrl = prefs.getString("irss", "https://news.google.com/rss?hl=fr&gl=FR&ceid=FR:fr");
  idleCfg.tz     = prefs.getString("itz",  "CET-1CEST,M3.5.0,M10.5.0/3");
  prefs.end();
}
void saveIdleConfig() {
  prefs.begin("idle", false);
  prefs.putFloat("ilat",  idleCfg.lat);
  prefs.putFloat("ilon",  idleCfg.lon);
  prefs.putString("iloc", idleCfg.loc);
  prefs.putString("irss", idleCfg.rssUrl);
  prefs.putString("itz",  idleCfg.tz);
  prefs.end();
}

static uint32_t lastWxFetch  = 0;
static bool     firstFetchDone = false;

static bool     idleDrawn     = false;
static String wmoDesc(int code) {
  if (code == 0)        return "Ciel dégagé";
  if (code <= 1)        return "Peu nuageux";
  if (code <= 2)        return "Éclaircies";
  if (code <= 3)        return "Couvert";
  if (code <= 48)       return "Brouillard";
  if (code <= 55)       return "Bruine";
  if (code <= 65)       return "Pluie";
  if (code <= 67)       return "Pluie verglaçante";
  if (code <= 77)       return "Neige";
  if (code <= 82)       return "Averses";
  if (code <= 86)       return "Averses de neige";
  return "Orage";
}

struct WxRes {
  float temp, feels, wind, hum, uv; int code;
  char  sr[8], ss[8];
  int   days; float tMax[7], tMin[7]; int dCode[7];
  int   hn; int8_t hT[12]; uint8_t hP[12], hC[12], hH[12]; float press;
};
static WxRes wxRes;
static volatile bool wxReady = false, wxBusy = false, wxFailed = false;
static float wxLat = 0, wxLon = 0;

static void wxTask(void*) {
  {
    char url[480];
    snprintf(url, sizeof(url),
      "http://api.open-meteo.com/v1/forecast"
      "?latitude=%.4f&longitude=%.4f"
      "&current=temperature_2m,apparent_temperature,weather_code"
      ",wind_speed_10m,relative_humidity_2m,uv_index,pressure_msl"
      "&daily=sunrise,sunset,temperature_2m_max,temperature_2m_min,weather_code"
      "&hourly=temperature_2m,precipitation_probability,weather_code&forecast_hours=12"
      "&timezone=auto&forecast_days=7", wxLat, wxLon);
    HTTPClient http;
    http.useHTTP10(true);   // reponse non decoupee : analysable au fil de l'eau
    http.begin(url);
    http.setConnectTimeout(3000);
    http.setTimeout(4000);
    const int code = http.GET();
    if (code == 200) {
      JsonDocument doc;
      if (!deserializeJson(doc, http.getStream())) {
        WxRes w; memset(&w, 0, sizeof(w));
        JsonObject c = doc["current"].as<JsonObject>();
        w.temp  = c["temperature_2m"]       | 0.0f;
        w.feels = c["apparent_temperature"] | 0.0f;
        w.code  = c["weather_code"]         | 0;
        w.wind  = c["wind_speed_10m"]       | 0.0f;
        w.hum   = c["relative_humidity_2m"] | 0.0f;
        w.uv    = c["uv_index"]             | -1.0f;
        const char* sr = doc["daily"]["sunrise"][0] | "";
        const char* ss = doc["daily"]["sunset"][0]  | "";
        if (strlen(sr) >= 16) { memcpy(w.sr, sr + 11, 5); w.sr[5] = 0; }
        if (strlen(ss) >= 16) { memcpy(w.ss, ss + 11, 5); w.ss[5] = 0; }
        JsonArray tMax = doc["daily"]["temperature_2m_max"];
        JsonArray tMin = doc["daily"]["temperature_2m_min"];
        JsonArray wc   = doc["daily"]["weather_code"];
        for (int i = 0; i < 7 && i < (int)tMax.size(); i++) {
          w.tMax[i] = tMax[i] | 0.0f; w.tMin[i] = tMin[i] | 0.0f; w.dCode[i] = wc[i] | 0; w.days++;
        }
        w.press = c["pressure_msl"] | 0.0f;
        JsonArray hT = doc["hourly"]["temperature_2m"];
        JsonArray hP = doc["hourly"]["precipitation_probability"];
        JsonArray hC = doc["hourly"]["weather_code"];
        JsonArray hS = doc["hourly"]["time"];
        for (int i = 0; i < 12 && i < (int)hT.size(); i++) {
          w.hT[i] = (int8_t)lroundf(hT[i] | 0.0f);
          w.hP[i] = (uint8_t)constrain((int)(hP[i] | 0), 0, 100);
          w.hC[i] = (uint8_t)(hC[i] | 0);
          const char* tt = hS[i] | "";
          w.hH[i] = strlen(tt) >= 13 ? (uint8_t)((tt[11] - '0') * 10 + (tt[12] - '0')) : 0;
          w.hn++;
        }
        wxRes = w;
        wxReady = true;
      } else {
        wxFailed = true;
      }
    } else {
      Serial.printf("[wx-esp] HTTP %d\n", code);
      wxFailed = true;
    }
    http.end();
  }
  wxBusy = false;
  vTaskDelete(NULL);
}

void fetchWeatherFromNet() {
  if (wxBusy || WiFi.status() != WL_CONNECTED) return;
  wxBusy = true; wxLat = idleCfg.lat; wxLon = idleCfg.lon;
  if (xTaskCreatePinnedToCore(wxTask, "wx", 8192, nullptr, 1, nullptr, 0) != pdPASS) wxBusy = false;
}

static void applyWx() {
  if (!wxReady) return;
  wxReady = false;
  idleData.temp = wxRes.temp; idleData.feelsLike = wxRes.feels; idleData.weatherCode = wxRes.code;
  idleData.windSpeed = wxRes.wind; idleData.humidity = wxRes.hum; idleData.uvIndex = wxRes.uv;
  idleData.description = wmoDesc(wxRes.code);
  idleData.location    = idleCfg.loc;
  idleData.sunrise = wxRes.sr; idleData.sunset = wxRes.ss;
  idleData.forecastDays = 0;
  for (int i = 0; i < wxRes.days && i < 7; i++) {
    idleData.forecast[i].tMax = wxRes.tMax[i]; idleData.forecast[i].tMin = wxRes.tMin[i]; idleData.forecast[i].code = wxRes.dCode[i];
    idleData.forecastDays++;
  }
  idleData.pressure = wxRes.press;
  idleData.hourlyN = 0;
  for (int i = 0; i < wxRes.hn && i < 12; i++) {
    idleData.hourly[i].t = wxRes.hT[i]; idleData.hourly[i].pop = wxRes.hP[i];
    idleData.hourly[i].code = wxRes.hC[i]; idleData.hourly[i].hour = wxRes.hH[i];
    idleData.hourlyN++;
  }
  idleData.hasData = true;
  idleDrawn = false;
  Serial.printf("[wx-esp] %.1fC code=%d\n", idleData.temp, idleData.weatherCode);
}

void tickNetFetch() {
  applyWx();
  if (WiFi.status() != WL_CONNECTED) return;
  const uint32_t now = millis();
  if (!firstFetchDone) { firstFetchDone = true; fetchWeatherFromNet(); lastWxFetch = now; return; }
  if (wxFailed && !wxBusy) { wxFailed = false; lastWxFetch = now - 900000UL + 60000UL; }
  if (now - lastWxFetch >= 900000UL) { lastWxFetch = now; fetchWeatherFromNet(); }
}
