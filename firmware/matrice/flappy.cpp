#include "flappy.h"
#include "game.h"
#include <math.h>

static const int COLS = 32, ROWS = 8;
static const float GRAVITY = 22, FLAP = -9.2f, FALL_MAX = 13;     // righe al secondo (quadrato): una spinta sale di ~2 righe
static const float SPEED0 = 9, SPEED_MAX = 16, SPEED_UP = 0.18f;  // colonne al secondo
static const float SPACING = 13;                                  // colonne tra un tubo e l'altro
static const int NARROW_FROM = 25;                                // da qui in poi varchi da 3 righe invece di 4

static float y = 3, v = 0, untilNext = 0;
static int lastTop = 2;
static FlappyPipe pipes[FLAPPY_PIPES];

void flappyReset() {
  for (auto &p : pipes) p.gap = 0;
  y = 3;
  v = FLAP;  // il tocco che fa partire e' gia' una spinta
  untilNext = 0;
  lastTop = 2;
}

void flappyFlap() { v = FLAP; }

static void spawn() {
  for (auto &p : pipes) {
    if (p.gap) continue;
    p.gap = gameScore() >= NARROW_FROM ? 3 : 4;
    int lo = max(0, lastTop - 3), hi = min(ROWS - 1 - p.gap, lastTop + 3);  // mai troppo lontano da quello prima
    p.top = lastTop = random(lo, hi + 1);
    p.x = COLS;
    break;
  }
  untilNext += SPACING;
}

bool flappyStep(float dt) {
  v = min(FALL_MAX, v + GRAVITY * dt);
  y += v * dt;
  if (y < 0) y = 0, v = max(v, 0.0f);
  if (y > ROWS - 0.5f) return false;
  float d = min(SPEED_MAX, SPEED0 + SPEED_UP * gameScore()) * dt;
  int row = flappyRow();
  for (auto &p : pipes) {
    if (!p.gap) continue;
    p.x -= d;
    int x = lroundf(p.x);
    bool over = x < FLAPPY_X + FLAPPY_W && x + FLAPPY_PIPE_W > FLAPPY_X;
    if (over && (row < p.top || row >= p.top + p.gap)) return false;
    if (p.x + FLAPPY_PIPE_W < FLAPPY_X) {
      p.gap = 0;
      gamePoint();
    }
  }
  if ((untilNext -= d) <= 0) spawn();
  return true;
}

int flappyRow() { return min(ROWS - 1, (int)lroundf(y)); }
bool flappyRising() { return v < 0; }
const FlappyPipe *flappyPipes() { return pipes; }
