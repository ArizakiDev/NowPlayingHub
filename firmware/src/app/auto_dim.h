// Mode nuit et attenuation automatique
#pragma once

bool autoDimReset = true;
static volatile uint32_t lastTouchMs = 0;
void tickAutoDim() {
  static bool dimmed = false;
  static int  lastPwm = -1;

  static bool     isNight = false;
  static uint32_t lastNightChk = 0;
  if (!cfg.nightOn) {
    isNight = false;
  } else if (autoDimReset || millis() - lastNightChk >= 1000UL) {
    lastNightChk = millis();
    struct tm tm;
    if (timeNow(&tm)) {
      const int h = tm.tm_hour;
      if (cfg.nightStart == cfg.nightEnd)      isNight = false;
      else if (cfg.nightStart < cfg.nightEnd)  isNight = (h >= cfg.nightStart && h < cfg.nightEnd);
      else                                     isNight = (h >= cfg.nightStart || h < cfg.nightEnd);
    }
  }

  const uint8_t nightPwm = (uint8_t)max(3, (int)cfg.nightBri * 255 / 100);
  const uint8_t dimPwm   = (uint8_t)max(3, (int)cfg.dimBri   * 255 / 100);
  uint8_t normPwm = pctToPwm(cfg.briPct);
  if (cfg.autoBri) {
    float pct = 10.0f + ((float)cfg.briPct - 10.0f) * powf(ldrLight(), 0.7f);
    normPwm = pctToPwm((int)(pct + 0.5f));
  }
  const bool shouldDim = (millis() - lastTouchMs > (uint32_t)cfg.dimMin * 60000UL);

  uint8_t want = isNight ? nightPwm : (shouldDim ? (uint8_t)min((int)dimPwm, (int)normPwm) : normPwm);
  bool stateChange = autoDimReset || isNight != gNight || shouldDim != dimmed;
  if (stateChange || abs((int)want - lastPwm) >= (cfg.autoBri ? 3 : 1)) {
    blWrite(want);
    lastPwm = want;
  }
  autoDimReset = false;
  gNight = isNight;
  dimmed = shouldDim;
}
