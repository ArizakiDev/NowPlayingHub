// Reglages persistants (NVS) et couleur d'accent
#pragma once

struct Settings {
  uint8_t  briPct     = 100;
  uint32_t accent     = 0xFA2D48;
  uint16_t scroll     = 45;
  bool     showApp    = true;
  bool     nightOn    = true;
  uint8_t  nightStart = 22;
  uint8_t  nightEnd   = 7;
  uint8_t  nightBri   = 8;
  uint8_t  dimMin     = 3;
  uint8_t  dimBri     = 15;
  bool     autoBri    = false;
  int16_t  ldrDark    = 2600;
  int16_t  ldrBright  = 300;
  uint8_t  ledMode    = 0;
  uint8_t  ledBri     = 40;
  bool     ledNightOff = true;
  bool     sdCache    = false;
  uint16_t sdMax      = 150;
  uint8_t  standby    = 0;    // page de veille : 0 accueil, 1 serveur, 2 horloge, 3 ciel, 4 galerie
  uint16_t standbySec = 20;
  int16_t  calX0 = 200, calX1 = 3700, calY0 = 240, calY1 = 3800;   // tactile : valeurs brutes aux bords
} cfg;
static bool standbyNow = false;   // page de veille changee dans l'appli : on la montre tout de suite
Preferences prefs;

void loadSettings() {
  prefs.begin("np", true);
  cfg.briPct     = prefs.getUChar("bPc", 100);
  cfg.accent     = prefs.getUInt("acc", 0xFA2D48);
  cfg.scroll     = prefs.getUShort("scr", 45);
  cfg.showApp    = prefs.getBool("app", true);
  cfg.nightOn    = prefs.getBool("nOn", true);
  cfg.nightStart = prefs.getUChar("nSt", 22);
  cfg.nightEnd   = prefs.getUChar("nEn", 7);
  cfg.nightBri   = prefs.getUChar("nBr", 8);
  cfg.dimMin     = prefs.getUChar("dMi", 3);
  cfg.dimBri     = prefs.getUChar("dBr", 15);
  cfg.autoBri    = prefs.getBool("aBr", false);
  cfg.ldrDark    = prefs.getShort("ldD", 2600);
  cfg.ldrBright  = prefs.getShort("ldB", 300);
  cfg.ledMode    = prefs.getUChar("lMo", 0);
  cfg.ledBri     = prefs.getUChar("lBr", 40);
  cfg.ledNightOff = prefs.getBool("lNo", true);
  cfg.sdCache    = prefs.getBool("sdC", false);
  cfg.sdMax      = prefs.getUShort("sdM", 150);
  cfg.standby    = prefs.getUChar("sbP", 0);
  cfg.standbySec = prefs.getUShort("sbS", 20);
  cfg.calX0      = prefs.getShort("cX0", 200);
  cfg.calX1      = prefs.getShort("cX1", 3700);
  cfg.calY0      = prefs.getShort("cY0", 240);
  cfg.calY1      = prefs.getShort("cY1", 3800);
  prefs.end();
}
void saveSettings() {
  prefs.begin("np", false);
  prefs.putUChar("bPc", cfg.briPct);
  prefs.putUInt("acc", cfg.accent);
  prefs.putUShort("scr", cfg.scroll);
  prefs.putBool("app", cfg.showApp);
  prefs.putBool("nOn", cfg.nightOn);
  prefs.putUChar("nSt", cfg.nightStart);
  prefs.putUChar("nEn", cfg.nightEnd);
  prefs.putUChar("nBr", cfg.nightBri);
  prefs.putUChar("dMi", cfg.dimMin);
  prefs.putUChar("dBr", cfg.dimBri);
  prefs.putBool("aBr", cfg.autoBri);
  prefs.putShort("ldD", cfg.ldrDark);
  prefs.putShort("ldB", cfg.ldrBright);
  prefs.putUChar("lMo", cfg.ledMode);
  prefs.putUChar("lBr", cfg.ledBri);
  prefs.putBool("lNo", cfg.ledNightOff);
  prefs.putBool("sdC", cfg.sdCache);
  prefs.putUShort("sdM", cfg.sdMax);
  prefs.putUChar("sbP", cfg.standby);
  prefs.putUShort("sbS", cfg.standbySec);
  prefs.putShort("cX0", cfg.calX0);
  prefs.putShort("cX1", cfg.calX1);
  prefs.putShort("cY0", cfg.calY0);
  prefs.putShort("cY1", cfg.calY1);
  prefs.end();
}
uint32_t dynAccent = 0;
void applyAccent() {
  uint32_t a = dynAccent ? dynAccent : cfg.accent;
  setAccent(a);
}
