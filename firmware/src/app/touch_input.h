// Tactile : lu en continu par une tache, meme pendant un dessin. La boucle recoit des evenements propres.
#pragma once

enum TouchKind : uint8_t { T_DOWN, T_MOVE, T_UP };
struct TouchEv { TouchKind kind; int16_t x, y, sx, sy, rx, ry; uint32_t downMs; };
static QueueHandle_t touchQ = nullptr;
#ifdef NPH_DEBUG
static volatile int injX = 0, injY = 0, injX2 = 0, injY2 = 0;
static volatile uint32_t injT0 = 0, injDur = 0;
#endif

static int16_t median(const int16_t* v, int n) {
  int16_t t[5]; memcpy(t, v, n * sizeof(*t));
  std::sort(t, t + n);
  return t[n / 2];
}

static void touchTask(void*) {
  int16_t hx[5], hy[5], rx = 0, ry = 0, x = 0, y = 0, sx = 0, sy = 0;
  int n = 0, at = 0;
  bool down = false;
  uint32_t seen = 0, downMs = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(8));
    bool hit = false;
    TS_Point p;
    if (xSemaphoreTake(busMx, pdMS_TO_TICKS(2))) {
      if (busOwner == 0 && ts.touched()) { p = ts.getPoint(); hit = p.z > 350; }
      xSemaphoreGive(busMx);
    }
    const uint32_t now = millis();
#ifdef NPH_DEBUG
    if (injDur && now - injT0 < injDur) {
      const float k = (float)(now - injT0) / injDur;
      hit = true;
      p.x = map((int)(injX + (injX2 - injX) * k), 0, SCR_W, cfg.calX0, cfg.calX1);
      p.y = map((int)(injY + (injY2 - injY) * k), 0, SCR_H, cfg.calY0, cfg.calY1);
    }
#endif
    if (hit) {
      seen = now;
      hx[at] = p.x; hy[at] = p.y; at = (at + 1) % 5;
      if (n < 5) n++;
      if (n < 3) continue;   // les premieres mesures d'un contact sont fausses : on attend qu'il se stabilise
      rx = median(hx, n); ry = median(hy, n);
      const int16_t nx = constrain(map(rx, cfg.calX0, cfg.calX1, 0, SCR_W), 0, SCR_W - 1), ny = constrain(map(ry, cfg.calY0, cfg.calY1, 0, SCR_H), 0, SCR_H - 1);
      TouchEv e = { T_DOWN, nx, ny, nx, ny, rx, ry, now };
      if (!down) {
        down = true; downMs = now; sx = x = nx; sy = y = ny;
        xQueueSend(touchQ, &e, 0);
      } else if (abs(nx - x) + abs(ny - y) >= 3) {
        x = nx; y = ny;
        e = { T_MOVE, x, y, sx, sy, rx, ry, downMs };
        if (uxQueueSpacesAvailable(touchQ) > 3) xQueueSend(touchQ, &e, 0);
      }
      lastTouchMs = now;
    } else if (n && now - seen > 60) {   // un doigt qui tremble ne compte pas comme deux appuis
      if (down) { TouchEv e = { T_UP, x, y, sx, sy, rx, ry, downMs }; xQueueSend(touchQ, &e, pdMS_TO_TICKS(50)); }
      down = false; n = at = 0;
    }
  }
}
static void touchStart() {
  touchQ = xQueueCreate(16, sizeof(TouchEv));
  xTaskCreatePinnedToCore(touchTask, "touch", 3072, nullptr, 2, nullptr, 1);
}
