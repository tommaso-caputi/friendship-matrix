#include "anim.h"
#include <math.h>

static const uint16_t WHITE = 1;

// ---------- curve di animazione (0..1 -> 0..1) ----------

static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float mix(float a, float b, float k) { return a + (b - a) * k; }
static float easeOutBack(float x) {  // cresce, va un po' oltre e torna: effetto "pop"
  const float c1 = 1.70158f, c3 = c1 + 1;
  x -= 1;
  return 1 + c3 * x * x * x + c1 * x * x;
}
static float easeInOut(float x) { return x < 0.5f ? 2 * x * x : 1 - powf(-2 * x + 2, 2) / 2; }

// Battito doppio "tu-tum", una volta al secondo: restituisce la scala del cuore.
static float heartbeat(uint32_t ms) {
  uint32_t p = ms % 1000;
  if (p < 90) return 1 + 0.25f * p / 90;
  if (p < 180) return 1.25f - 0.25f * (p - 90) / 90;
  if (p < 260) return 1 + 0.15f * (p - 180) / 80;
  if (p < 340) return 1.15f - 0.15f * (p - 260) / 80;
  return 1;
}

// ---------- disegni ----------

// Cuore pieno: due cerchi + un triangolo. r = raggio dei lobi.
static void heart(Adafruit_GFX &g, int cx, int cy, float r) {
  int ri = (int)(r + 0.5f);
  if (ri < 1) return;
  g.fillCircle(cx - ri, cy, ri, WHITE);
  g.fillCircle(cx + ri, cy, ri, WHITE);
  g.fillTriangle(cx - 2 * ri, cy + 1, cx + 2 * ri, cy + 1, cx, cy + 2 * ri + ri / 2 + 1, WHITE);
}

static void textCentered(Adafruit_GFX &g, const char *s, int x, int y, uint8_t size) {
  int16_t x1, y1;
  uint16_t w, h;
  g.setTextSize(size);
  g.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  g.setCursor(x - (int)w / 2, y);
  g.print(s);
}

// Cuoricini che salgono dal basso ondeggiando (posizioni fisse: niente sfarfallio).
static void floatingHearts(Adafruit_GFX &g, uint32_t t, float fade) {
  static const int8_t xs[] = {14, 36, 92, 114, 26, 104};
  static const uint16_t delay[] = {0, 450, 200, 650, 900, 1100};
  for (int i = 0; i < 6; i++) {
    if (t < delay[i]) continue;
    float k = ((t - delay[i]) % 1600) / 1600.0f;  // 0 = in basso, 1 = uscito in alto
    int y = (int)mix(70, -6, k);
    int x = xs[i] + (int)(4 * sinf(k * 6.28f * 1.5f + i));
    heart(g, x, y, (i % 2 ? 2.0f : 1.5f) * fade);
  }
}

// ---------- animazione ----------

void drawIncoming(Adafruit_GFX &g, uint32_t t, const char *name, const char *caption) {
  const uint32_t GROW = 450;      // il cuore nasce
  const uint32_t MOVE_AT = 2300;  // il cuore sale e arriva il nome
  const uint32_t MOVE = 600;
  g.setTextWrap(false);  // il nome entra da fuori schermo: non deve andare a capo
  g.setTextColor(WHITE);

  // 1) posizione e dimensione del cuore grande
  float grow = easeOutBack(clamp01(t / (float)GROW));
  float move = easeInOut(clamp01((t - (float)MOVE_AT) / MOVE));
  float cy = mix(24, 9, move);
  float r = mix(11, 6, move) * grow * (t > GROW ? heartbeat(t - GROW) : 1);

  // 2) onde che si allargano a ogni battito (solo nella prima parte)
  if (t > GROW && t < MOVE_AT + 200) {
    uint32_t p = (t - GROW) % 1000;
    if (p < 600) {
      int rr = 14 + (int)(p * 0.09f);
      g.drawCircle(64, (int)cy + 5, rr, WHITE);
      if (p > 150) g.drawCircle(64, (int)cy + 5, rr - 12, WHITE);
    }
  }

  // 3) cuoricini che salgono, poi spariscono quando arriva il nome
  float hearts = 1 - clamp01((t - (float)MOVE_AT) / 400);
  if (hearts > 0) floatingHearts(g, t, hearts);

  heart(g, 64, (int)cy, r);

  // 4) il nome entra da destra, poi "ti pensa"
  if (t > MOVE_AT) {
    float slide = easeInOut(clamp01((t - (float)MOVE_AT) / MOVE));
    char shortName[11];  // in grande ci stanno 10 caratteri
    strncpy(shortName, name, 10);
    shortName[10] = 0;
    textCentered(g, shortName, (int)mix(128 + 70, 64, slide), 28, 2);
    if (t > MOVE_AT + MOVE) textCentered(g, caption, 64, 52, 1);
  }
}
