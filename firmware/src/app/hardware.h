// Retroeclairage, capteur de lumiere, LED RGB
#pragma once

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  static void blInit()          { ledcAttach(TFT_BL, 5000, 8); }
  static void blWrite(uint8_t v){ ledcWrite(TFT_BL, v); }
#else
  static void blInit()          { ledcSetup(7, 5000, 8); ledcAttachPin(TFT_BL, 7); }
  static void blWrite(uint8_t v){ ledcWrite(7, v); }
#endif
static uint8_t pctToPwm(int pct) { return (uint8_t)constrain(pct * 255 / 100, 13, 255); }
void applyBrightness();

static const int LDR_PIN = 34;
static int   ldrRaw = 0;
static float ldrAvg = -1;
static void tickLdr() {
  static uint32_t t = 0;
  if (millis() - t < 150) return;
  t = millis();
  ldrRaw = analogRead(LDR_PIN);
  ldrAvg = (ldrAvg < 0) ? (float)ldrRaw : ldrAvg * 0.85f + ldrRaw * 0.15f;
}
static float ldrLight() {
  if (ldrAvg < 0) return 1.0f;
  float d = (float)cfg.ldrDark, b = (float)cfg.ldrBright;
  if (fabsf(b - d) < 50.0f) return 1.0f;
  return constrain((ldrAvg - d) / (b - d), 0.0f, 1.0f);
}

static const int LED_R = 4, LED_G = 16, LED_B = 17;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  static void ledInit() { ledcAttach(LED_R, 5000, 8); ledcAttach(LED_G, 5000, 8); ledcAttach(LED_B, 5000, 8); }
  static void ledPwm(uint8_t r, uint8_t g, uint8_t b) { ledcWrite(LED_R, 255 - r); ledcWrite(LED_G, 255 - g); ledcWrite(LED_B, 255 - b); }
#else
  static void ledInit() {
    ledcSetup(1, 5000, 8); ledcSetup(2, 5000, 8); ledcSetup(3, 5000, 8);
    ledcAttachPin(LED_R, 1); ledcAttachPin(LED_G, 2); ledcAttachPin(LED_B, 3);
  }
  static void ledPwm(uint8_t r, uint8_t g, uint8_t b) { ledcWrite(1, 255 - r); ledcWrite(2, 255 - g); ledcWrite(3, 255 - b); }
#endif
