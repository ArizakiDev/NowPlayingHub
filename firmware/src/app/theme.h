// Couleurs de l'interface
#pragma once

static const int SCR_W = 320, SCR_H = 240;

struct RGB { uint8_t r, g, b; };
static constexpr RGB hex(uint32_t c) { return { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c }; }
static inline RGB mix(RGB a, RGB b, int t) {   // t : 0 (a) .. 256 (b)
  return { (uint8_t)(a.r + (((b.r - a.r) * t) >> 8)), (uint8_t)(a.g + (((b.g - a.g) * t) >> 8)), (uint8_t)(a.b + (((b.b - a.b) * t) >> 8)) };
}
static inline int lum(RGB c) { return (c.r * 77 + c.g * 150 + c.b * 29) >> 8; }

static constexpr RGB INK = { 255, 255, 255 }, NIGHT = { 17, 17, 18 };
static constexpr RGB AMBER = hex(0xFFC24A), SKY = hex(0x7CCBFF), OK_ = hex(0x5BE38A), BAD = hex(0xFF7A70);
static const int DIM = 196, FAINT = 140;   // opacite du texte secondaire / discret (sur 256)

static RGB accent = hex(0xFA2D48);   // aplats
static RGB accentInk = INK;          // texte pose sur l'accent
static RGB accentText = INK;         // accent utilise comme couleur de texte sur fond sombre
static void setAccent(uint32_t c) {
  accent = hex(c);
  accentInk = lum(accent) > 150 ? NIGHT : INK;
  accentText = accent;
  for (int i = 0; i < 8 && lum(accentText) < 150; i++) accentText = mix(accentText, INK, 48);
}
