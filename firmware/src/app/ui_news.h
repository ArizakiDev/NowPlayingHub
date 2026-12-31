// Actualites : liste et article
#pragma once

static void sceneArticle(Canvas& g, int k) {
  const NewsMeta& m = idleData.newsMeta[k];
  const int total = min(idleData.newsCount, 5);
  char b[72];
  snprintf(b, sizeof(b), "Actualité %d/%d", k + 1, total);
  header(g, b);
  snprintf(b, sizeof(b), "%s%s%s", m.src.c_str(), m.src.length() && m.when.length() ? " • " : "", m.when.c_str());
  g.glass(10, 42, 300, 192, 18);
  g.text(26, 60, b, F_S, accentText, 256, LEFT, 268);
  const char* title = idleData.news[k].c_str();
  // Beaucoup de flux repetent le titre en guise de description : dans ce cas on ne l'affiche pas deux fois.
  const bool desc = m.desc.length() > 20 && strncasecmp(m.desc.c_str(), title, 18) != 0;
  const int n = para(g, 26, 82, 268, title, F_L, INK, 256, desc ? 3 : 6, 23);
  if (desc) {
    const int y = 82 + n * 23;
    g.fill(26, y - 7, 268, 1, 0, INK, 44);
    para(g, 26, y + 6, 268, m.desc.c_str(), F_M, INK, DIM, min(6, (226 - y) / 18), 18);
  }
  zone(g, Z_ANY, 10, 42, 300, 192, 18);
}

static void sceneNews(Canvas& g) {
  if (newsDetailIdx >= 0 && newsDetailIdx < idleData.newsCount) { sceneArticle(g, newsDetailIdx); return; }
  header(g, "Actualités");
  if (idleData.newsCount == 0) {
    g.glass(10, 84, 300, 72, 18);
    g.text(160, 110, "Aucune actualité disponible", F_B, INK, 256, CENTER);
    g.text(160, 131, "Elles arrivent de l'appli PC (flux RSS)", F_M, INK, DIM, CENTER);
    return;
  }
  char b[72];
  for (int i = 0; i < min(idleData.newsCount, 5); i++) {
    const NewsMeta& m = idleData.newsMeta[i];
    const int y = 41 + i * 39;
    g.glass(10, y, 300, 36, 12);
    g.fill(18, y + 9, 3, 18, 1, accentText);
    snprintf(b, sizeof(b), "%s%s%s", m.src.c_str(), m.src.length() && m.when.length() ? " • " : "", m.when.c_str());
    if (b[0]) g.text(30, y + 10, b, F_S, INK, DIM, LEFT, 250);
    g.text(30, y + (b[0] ? 25 : 18), idleData.news[i].c_str(), F_B, INK, 256, LEFT, 256);
    g.line(296, y + 14, 300, y + 18, 1.8f, INK, DIM); g.line(300, y + 18, 296, y + 22, 1.8f, INK, DIM);
    zone(g, Z_ITEM0 + i, 10, y, 300, 36, 12);
  }
}
static void openArticle(int k) { newsDetailIdx = k; newsDetailTitle = idleData.news[k]; paintAll(); }
