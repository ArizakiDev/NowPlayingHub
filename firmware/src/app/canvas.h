// Moteur de rendu : chaque zone est composee hors ecran en 24 bits (transparence, bords lisses),
// puis envoyee d'un bloc a l'ecran. Rien n'est jamais efface sous les yeux de l'utilisateur.
#pragma once
#include "Fonts.h"
#pragma GCC push_options
#pragma GCC optimize ("O3")

static uint32_t nextCp(const char*& p, const char* end) {
  uint32_t c = (uint8_t)*p++;
  if (c < 0x80) return c;
  int extra = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : 0;
  c &= extra == 1 ? 0x1F : 0x0F;
  while (extra-- && p < end && ((uint8_t)*p & 0xC0) == 0x80) c = (c << 6) | ((uint8_t)*p++ & 0x3F);
  return c;
}
static const Glyph* findGlyph(const Font& f, uint32_t cp) {
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) {
    const int m = (lo + hi) / 2;
    if (f.g[m].cp == cp) return &f.g[m];
    if (f.g[m].cp < cp) lo = m + 1; else hi = m - 1;
  }
  return nullptr;
}
static int textW(const Font& f, const char* s, int n = -1) {
  const char* end = s + (n < 0 ? strlen(s) : n);
  int w = 0;
  while (s < end) if (const Glyph* g = findGlyph(f, nextCp(s, end))) w += g->adv16;
  return (w + 15) >> 4;
}

enum Align : uint8_t { LEFT, CENTER, RIGHT };

class Canvas {
 public:
  Canvas(uint8_t* buf, int x, int y, int w, int h) : px(buf), ox(x), oy(y), stride(w), bx0(x), by0(y), bx1(x + w), by1(y + h) { noClip(); }

  // Limite le dessin a un rectangle ; fade : fondu sur les bords gauche/droit pour les textes defilants.
  void clip(int x, int y, int w, int h, int fadePx = 0) {
    x0 = max(x, bx0); y0 = max(y, by0); x1 = min(x + w, bx1); y1 = min(y + h, by1);
    fade = fadePx; fx0 = x; fx1 = x + w;
  }
  void noClip() { x0 = bx0; y0 = by0; x1 = bx1; y1 = by1; fade = 0; }
  bool hidden(int x, int y, int w, int h) const { return x >= x1 || y >= y1 || x + w <= x0 || y + h <= y0; }

  // Rectangle arrondi. sh(pixel, i, j, couverture, bord) : couverture et bord sur 256.
  template <class S> void shape(int x, int y, int w, int h, int r, S sh) {
    if (w <= 0 || h <= 0 || hidden(x, y, w, h)) return;
    r = min(r, min(w, h) / 2);
    const int ya = max(y, y0), yb = min(y + h, y1), xa = max(x, x0), xb = min(x + w, x1);
    const float ro = (r + 0.5f) * (r + 0.5f), ri = r > 2 ? (r - 1.5f) * (r - 1.5f) : 0;
    for (int j = ya; j < yb; j++) {
      const float dy = j < y + r ? y + r - j - 0.5f : j >= y + h - r ? j + 0.5f - (y + h - r) : 0;
      uint8_t* p = at(xa, j);
      for (int i = xa; i < xb; i++, p += 3) {
        int c = 256, e = 0;
        if (dy > 0 && (i < x + r || i >= x + w - r)) {
          const float dx = i < x + r ? x + r - i - 0.5f : i + 0.5f - (x + w - r), d2 = dx * dx + dy * dy;
          if (d2 >= ro) continue;
          if (d2 > ri) {
            const float d = sqrtf(d2);
            c = constrain((int)((r + 0.5f - d) * 256), 0, 256);
            e = c - constrain((int)((r - 0.5f - d) * 256), 0, 256);
          }
        } else if (j == y || j == y + h - 1 || i == x || i == x + w - 1) e = 256;
        sh(p, i, j, c, e);
      }
    }
  }

  // Aplat arrondi dont l'opacite va de a0 (haut) a a1 (bas) : boucle serree au centre, calcul fin dans les coins.
  void wash(int x, int y, int w, int h, int r, RGB col, int a0, int a1) {
    if (w <= 0 || h <= 0 || hidden(x, y, w, h)) return;
    r = min(r, min(w, h) / 2);
    for (int j = max(y, y0), yb = min(y + h, y1); j < yb; j++) {
      const int a = a0 + (a1 - a0) * (j - y) / h, cr = col.r * a, cg = col.g * a, cb = col.b * a, k = 256 - a;
      const float dy = j < y + r ? y + r - j - 0.5f : j >= y + h - r ? j + 0.5f - (y + h - r) : 0;
      const int m = dy > 0 ? r : 0, xa = max(x + m, x0), xb = min(x + w - m, x1);
      if (xb > xa) for (uint8_t *p = at(xa, j), *e = p + (xb - xa) * 3; p < e; p += 3) {
        p[0] = (p[0] * k + cr) >> 8; p[1] = (p[1] * k + cg) >> 8; p[2] = (p[2] * k + cb) >> 8;
      }
      for (int i = 0; i < m; i++) {
        const float dx = r - i - 0.5f, d2 = dx * dx + dy * dy;
        if (d2 >= (r + 0.5f) * (r + 0.5f)) continue;
        const int c = d2 < (r - 0.5f) * (r - 0.5f) ? a : (int)((r + 0.5f - sqrtf(d2)) * a);
        if (x + i >= x0 && x + i < x1) blend(at(x + i, j), col, c);
        const int q = x + w - 1 - i;
        if (q >= x0 && q < x1) blend(at(q, j), col, c);
      }
    }
  }
  void fill(int x, int y, int w, int h, int r, RGB col, int a = 256) { wash(x, y, w, h, r, col, a, a); }
  // Lisere d'un pixel ; al(i, j) donne son opacite
  template <class F> void border(int x, int y, int w, int h, int r, F al) {
    if (hidden(x, y, w, h)) return;
    r = min(r, min(w, h) / 2);
    for (int j = max(y, y0), yb = min(y + h, y1); j < yb; j++) {
      const bool corner = j < y + r || j >= y + h - r;
      if (j == y || j == y + h - 1) { const int xa = max(x + r, x0), xb = min(x + w - r, x1); for (int i = xa; i < xb; i++) blend(at(i, j), INK, al(i, j)); }
      if (!corner) {
        if (x >= x0 && x < x1) blend(at(x, j), INK, al(x, j));
        if (x + w - 1 >= x0 && x + w - 1 < x1) blend(at(x + w - 1, j), INK, al(x + w - 1, j));
        continue;
      }
      const float dy = j < y + r ? y + r - j - 0.5f : j + 0.5f - (y + h - r);
      for (int i = 0; i < r; i++) {
        const float dx = r - i - 0.5f, d2 = dx * dx + dy * dy;
        if (d2 >= (r + 0.5f) * (r + 0.5f)) continue;
        if (d2 <= (r - 1.5f) * (r - 1.5f)) break;
        const int c = (int)((1 - fabsf(r - 0.5f - sqrtf(d2))) * 256);
        if (c <= 0) continue;
        if (x + i >= x0 && x + i < x1) blend(at(x + i, j), INK, al(x + i, j) * c >> 8);
        const int q = x + w - 1 - i;
        if (q >= x0 && q < x1) blend(at(q, j), INK, al(q, j) * c >> 8);
      }
    }
  }
  // Degrade horizontal ou vertical
  void grad(int x, int y, int w, int h, int r, RGB c0, RGB c1, bool vertical, int a = 256) {
    const int n = max(1, (vertical ? h : w) - 1);
    shape(x, y, w, h, r, [=](uint8_t* p, int i, int j, int c, int) { blend(p, mix(c0, c1, (vertical ? j - y : i - x) * 256 / n), (a * c) >> 8); });
  }
  // Plaque de verre : voile blanc plus dense en haut, lisere lumineux qui s'eteint vers le bas a droite.
  void glass(int x, int y, int w, int h, int r = 14, int k = 256) {
    wash(x, y, w, h, r, INK, 30 * k >> 8, 20 * k >> 8);
    const int q = 24 * 65536 / (w + h);
    border(x, y, w, h, r, [=](int i, int j) { return 54 - ((i - x + j - y) * q >> 16); });
  }
  void tinted(int x, int y, int w, int h, int r, RGB col, int a) { fill(x, y, w, h, r, col, a); edge(x, y, w, h, r, 70); }
  void edge(int x, int y, int w, int h, int r, int a) {
    border(x, y, w, h, r, [=](int, int) { return a; });
  }

  // Forme quelconque decrite par une distance signee (positive a l'interieur)
  template <class D> void sdf(float ax, float ay, float bx, float by, RGB col, int a, D dist) {
    const int xa = max((int)floorf(ax) - 1, x0), xb = min((int)ceilf(bx) + 2, x1), ya = max((int)floorf(ay) - 1, y0), yb = min((int)ceilf(by) + 2, y1);
    for (int j = ya; j < yb; j++) {
      uint8_t* p = at(xa, j);
      for (int i = xa; i < xb; i++, p += 3) {
        const float d = dist(i + 0.5f, j + 0.5f) + 0.5f;
        if (d > 0) blend(p, col, d >= 1 ? a : (int)(d * a));
      }
    }
  }
  void circle(float cx, float cy, float r, RGB col, int a = 256) {
    sdf(cx - r, cy - r, cx + r, cy + r, col, a, [=](float x, float y) { const float dx = x - cx, dy = y - cy; return r - sqrtf(dx * dx + dy * dy); });
  }
  void ring(float cx, float cy, float r, float th, RGB col, int a = 256) {
    sdf(cx - r, cy - r, cx + r, cy + r, col, a, [=](float x, float y) { const float dx = x - cx, dy = y - cy; return th / 2 - fabsf(r - th / 2 - sqrtf(dx * dx + dy * dy)); });
  }
  void moon(float cx, float cy, float r, RGB col) {
    sdf(cx - r, cy - r, cx + r, cy + r, col, 256, [=](float x, float y) {
      const float dx = x - cx, dy = y - cy, ex = dx - r * 0.45f, ey = dy + r * 0.35f;
      return min(r - sqrtf(dx * dx + dy * dy), sqrtf(ex * ex + ey * ey) - r * 0.82f);
    });
  }
  void line(float ax, float ay, float bx, float by, float w, RGB col, int a = 256) {
    const float ux = bx - ax, uy = by - ay, l2 = ux * ux + uy * uy, hw = w / 2;
    sdf(min(ax, bx) - hw, min(ay, by) - hw, max(ax, bx) + hw, max(ay, by) + hw, col, a, [=](float x, float y) {
      const float px = x - ax, py = y - ay, t = l2 > 0 ? constrain((px * ux + py * uy) / l2, 0.0f, 1.0f) : 0, dx = px - t * ux, dy = py - t * uy;
      return hw - sqrtf(dx * dx + dy * dy);
    });
  }
  void tri(float ax, float ay, float bx, float by, float cx, float cy, RGB col, int a = 256) {
    if ((bx - ax) * (cy - ay) - (by - ay) * (cx - ax) < 0) { std::swap(bx, cx); std::swap(by, cy); }
    const float l0 = 1 / hypotf(bx - ax, by - ay), l1 = 1 / hypotf(cx - bx, cy - by), l2 = 1 / hypotf(ax - cx, ay - cy);
    sdf(min(ax, min(bx, cx)), min(ay, min(by, cy)), max(ax, max(bx, cx)), max(ay, max(by, cy)), col, a, [=](float x, float y) {
      const float d0 = ((bx - ax) * (y - ay) - (by - ay) * (x - ax)) * l0, d1 = ((cx - bx) * (y - by) - (cy - by) * (x - bx)) * l1,
                  d2 = ((ax - cx) * (y - cy) - (ay - cy) * (x - cx)) * l2;
      return min(d0, min(d1, d2));
    });
  }

  // Texte centre verticalement sur cy. maxW > 0 : coupe avec des points de suspension.
  void text(int x, int cy, const char* s, const Font& f, RGB col, int a = 256, Align al = LEFT, int maxW = 0, int n = -1) {
    if (cy - f.lineH >= y1 || cy + f.lineH <= y0) return;
    const char* end = s + (n < 0 ? strlen(s) : n);
    int w = (al != LEFT || maxW) ? textW(f, s, end - s) : 0;
    bool cut = false;
    if (maxW > 0 && w > maxW) {
      const int room = (maxW - textW(f, "…")) << 4;
      const char* p = s; int sum = 0;
      while (p < end) {
        const char* q = p; const Glyph* g = findGlyph(f, nextCp(q, end));
        if (g && sum + g->adv16 > room) break;
        if (g) sum += g->adv16;
        p = q;
      }
      while (p > s && p[-1] == ' ') p--;
      end = p; cut = true; w = textW(f, s, end - s) + textW(f, "…");
    }
    int pen = (x - (al == CENTER ? w / 2 : al == RIGHT ? w : 0)) << 4;
    const int base = cy + (f.capH + 1) / 2;
    while (s < end) pen += glyph(f, findGlyph(f, nextCp(s, end)), pen, base, col, a);
    if (cut) glyph(f, findGlyph(f, 0x2026), pen, base, col, a);
  }

  // Image 16 bits aux coins arrondis
  void image(int x, int y, int w, int h, const uint16_t* src, int srcStride, int r) {
    shape(x, y, w, h, r, [=](uint8_t* p, int i, int j, int c, int e) {
      const uint16_t v = src[(j - y) * srcStride + i - x];
      blend(p, { (uint8_t)((v >> 8) & 0xF8), (uint8_t)((v >> 3) & 0xFC), (uint8_t)(v << 3) }, c);
      if (e) blend(p, INK, 60 * e >> 8);
    });
  }

  uint8_t* at(int x, int y) { return px + ((y - oy) * stride + x - ox) * 3; }
  int x0, y0, x1, y1;   // zone de dessin active

 private:
  static inline void blend(uint8_t* p, RGB c, int a) {
    p[0] += ((c.r - p[0]) * a) >> 8; p[1] += ((c.g - p[1]) * a) >> 8; p[2] += ((c.b - p[2]) * a) >> 8;
  }
  int glyph(const Font& f, const Glyph* g, int pen, int base, RGB col, int a) {
    if (!g) return 0;
    // Position au 1/16 de pixel : l'encre est repartie entre deux colonnes, les lettres gardent leur espacement exact.
    int fr = pen & 15, gx = (pen >> 4) + g->left;
    const int gy = base + g->top;
    if (fr < 3) fr = 0; else if (fr > 12) { fr = 0; gx++; }   // presque entier : trait net
    if (!g->w || hidden(gx, gy, g->w + 1, g->h)) return g->adv16;
    const uint8_t* bits = f.bits + g->off;
    const int xa = max(gx, x0), xb = min(gx + g->w + (fr ? 1 : 0), x1);
    for (int j = max(gy, y0); j < min(gy + g->h, y1); j++) {
      uint8_t* p = at(xa, j);
      const int row = (j - gy) * g->w;
      auto ink = [&](int c) { if (c < 0 || c >= g->w) return 0; const int k = row + c; return (k & 1) ? bits[k >> 1] & 15 : bits[k >> 1] >> 4; };
      int prev = ink(xa - gx - 1);
      for (int i = xa; i < xb; i++, p += 3) {
        const int cur = ink(i - gx);
        int v = fr ? cur * (16 - fr) + prev * fr : cur << 4;
        prev = cur;
        if (!v) continue;
        v = v * a * 273 >> 16;   // 15 * 16 * 273 / 65536 = 1
        if (fade) v = v * constrain(min(i - fx0, fx1 - 1 - i), 0, fade) / fade;
        blend(p, col, v);
      }
    }
    return g->adv16;
  }
  uint8_t* px;
  int ox, oy, stride, bx0, by0, bx1, by1, fade = 0, fx0 = 0, fx1 = 0;
};

// Paragraphe : renvoie le nombre de lignes dessinees. cy = centre de la premiere ligne.
static int para(Canvas& g, int x, int cy, int w, const char* s, const Font& f, RGB col, int a, int maxLines, int lineH, Align al = LEFT) {
  txt::Line ln[8];
  bool cut = false;
  const int n = txt::wrap(s, w, [&](const char* p, int k) { return textW(f, p, k); }, ln, min(maxLines, 8), &cut);
  for (int i = 0; i < n; i++) {
    const bool last = i == n - 1 && cut;
    g.text(x, cy + i * lineH, s + ln[i].start, f, col, a, al, last ? w : 0, last ? -1 : ln[i].len);
  }
  return n;
}

// Fond d'ambiance : grille de couleurs tres floue (pochette ou accent), interpolee au pixel.
static uint8_t amb[16][21][3];

static void ambientFinish() {
  for (int pass = 0; pass < 5; pass++) {
    for (int c = 0; c < 3; c++) {
      for (int y = 0; y < 16; y++) { int prev = amb[y][0][c]; for (int x = 0; x < 21; x++) { const int v = amb[y][x][c], nx = amb[y][min(20, x + 1)][c]; amb[y][x][c] = (prev + 2 * v + nx + 2) >> 2; prev = v; } }
      for (int x = 0; x < 21; x++) { int prev = amb[0][x][c]; for (int y = 0; y < 16; y++) { const int v = amb[y][x][c], nx = amb[min(15, y + 1)][x][c]; amb[y][x][c] = (prev + 2 * v + nx + 2) >> 2; prev = v; } }
    }
  }
  // Une seule teinte, peu saturee : la pochette ne donne que ses ombres et sa couleur moyenne.
  int m[3] = { 0, 0, 0 };
  for (auto& row : amb) for (auto& p : row) for (int c = 0; c < 3; c++) m[c] += p[c];
  for (int& c : m) c /= 16 * 21;
  const int ml = max(24, (m[0] * 77 + m[1] * 150 + m[2] * 29) >> 8);
  int k[3];
  for (int c = 0; c < 3; c++) k[c] = 256 + constrain((m[c] - ml) * 256 / ml, -256, 256) * 22 / 100;
  for (auto& row : amb) for (auto& p : row) {
    const int l = 22 + lum({ p[0], p[1], p[2] }) * 40 / 256;
    for (int c = 0; c < 3; c++) p[c] = (uint8_t)(l * k[c] >> 8);
  }
}
static void ambientFromImage(const uint16_t* img, int n) {
  for (int y = 0; y < 16; y++) for (int x = 0; x < 21; x++) {
    const uint16_t v = img[(y * (n - 1) / 15) * n + x * (n - 1) / 20];
    amb[y][x][0] = (v >> 8) & 0xF8; amb[y][x][1] = (v >> 3) & 0xFC; amb[y][x][2] = (v << 3) & 0xF8;
  }
  ambientFinish();
}
static void ambientFromAccent(RGB a) {   // meme teinte partout, un peu plus claire en haut
  for (int y = 0; y < 16; y++) for (int x = 0; x < 21; x++) {
    const RGB v = mix(a, { 0, 0, 0 }, 60 + y * 11);
    amb[y][x][0] = v.r; amb[y][x][1] = v.g; amb[y][x][2] = v.b;
  }
  ambientFinish();
}
static void ambientDraw(Canvas& g) {
  for (int j = g.y0; j < g.y1; j++) {
    const int n = min(j >> 4, 14), fy = j - (n << 4);
    uint8_t* p = g.at(g.x0, j);
    for (int i = g.x0; i < g.x1;) {
      const int m = min(i >> 4, 19), end = min((m + 1) << 4, g.x1);
      int v[3], d[3];
      for (int c = 0; c < 3; c++) {
        const int l = amb[n][m][c] * (16 - fy) + amb[n + 1][m][c] * fy, r = amb[n][m + 1][c] * (16 - fy) + amb[n + 1][m + 1][c] * fy;
        d[c] = r - l; v[c] = l * 16 + d[c] * (i - (m << 4));
      }
      for (; i < end; i++, p += 3) for (int c = 0; c < 3; c++) { p[c] = v[c] >> 8; v[c] += d[c]; }
    }
  }
}

// Compose la zone demandee par bandes et l'envoie ; tramage 4x4 pour eviter les paliers de couleur.
static uint8_t bandBuf[SCR_W * 24 * 3];
template <class Scene, class Out> static void compose(int x, int y, int w, int h, Scene scene, Out out) {
  static const uint8_t B[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
  static uint16_t line[SCR_W];
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  w = min(w, SCR_W - x); h = min(h, SCR_H - y);
  if (w <= 0 || h <= 0) return;
  const int rows = min(h, (int)sizeof(bandBuf) / (w * 3));
  for (int yy = y; yy < y + h; yy += rows) {
    const int hh = min(rows, y + h - yy);
    Canvas g(bandBuf, x, yy, w, hh);
    ambientDraw(g);
    scene(g);
    const uint8_t* p = bandBuf;
    for (int j = yy; j < yy + hh; j++) {
      const uint8_t* row = B[j & 3];
      for (int i = 0; i < w; i++, p += 3) {
        const int d = row[(x + i) & 3];
        line[i] = ((p[0] - (p[0] >> 5) + (d >> 1)) >> 3) << 11 | ((p[1] - (p[1] >> 6) + (d >> 2)) >> 2) << 5 | (p[2] - (p[2] >> 5) + (d >> 1)) >> 3;
      }
      out(line, j);
    }
  }
}
#pragma GCC pop_options
