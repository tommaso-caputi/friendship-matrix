#include "dino.h"
#include "game.h"
#include <math.h>

static const int COLS = 32;
static const float JUMP_SLOW = 0.62f, JUMP_FAST = 0.38f, JUMP_H = 4.0f;  // durata del salto (piano / al massimo) e altezza
static const float SPEED0 = 14, SPEED_MAX = 36, SPEED_UP = 0.4f;  // colonne al secondo, e quanto cresce a ogni punto
static const float TALL_SPEED = 19;  // sotto questa velocita' niente ostacoli alti 3: non si salterebbero
static const float BUFFER_S = 0.12f;  // tocco poco prima di atterrare: salta appena tocca terra

static float airS = -1;          // da quanto e' in aria, -1 = a terra
static float jumpS = JUMP_SLOW;  // durata del salto in corso
static float wantJump = 0;       // per quanto vale ancora l'ultimo tocco
static float distance = 0, untilNext = 0;
static DinoObstacle obs[DINO_OBSTACLES];

static float speed() { return min(SPEED_MAX, SPEED0 + SPEED_UP * gameScore()); }
static float jumpTime() { return JUMP_SLOW - (JUMP_SLOW - JUMP_FAST) * (speed() - SPEED0) / (SPEED_MAX - SPEED0); }

void dinoReset() {
  for (auto &o : obs) o.w = 0;
  distance = untilNext = wantJump = 0;
  airS = -1;
}

void dinoJump() { wantJump = BUFFER_S; }

static void spawn() {
  for (auto &o : obs) {
    if (o.w) continue;
    int kind = random(0, speed() >= TALL_SPEED ? 4 : 3);
    o.x = COLS;
    o.w = kind == 1 ? 2 : 1;
    o.h = kind == 3 ? 3 : kind == 2 ? 1 : 2;
    break;
  }
  // lo spazio cresce con la velocita': c'e' sempre il tempo di atterrare e ripartire
  untilNext = speed() * (jumpTime() + 0.25f + random(0, 800) / 1000.0f);
}

int dinoHeight() {
  if (airS < 0) return 0;
  float u = 2 * airS / jumpS - 1;  // parabola: 0 a terra, JUMP_H a meta' salto
  return lroundf(JUMP_H * (1 - u * u));
}

// Conta solo il corpo (le due colonne centrali): muso e coda possono sfiorare.
static bool hits(const DinoObstacle &o) {
  int x = lroundf(o.x);
  return x <= DINO_X + 2 && x + o.w - 1 >= DINO_X + 1 && dinoHeight() < o.h;
}

bool dinoStep(float dt) {
  if (airS >= 0 && (airS += dt) >= jumpS) airS = -1;
  if (wantJump > 0) {
    if (airS < 0) {
      airS = 0;
      jumpS = jumpTime();
      wantJump = 0;
    } else wantJump -= dt;
  }
  float d = speed() * dt;
  distance += d;
  for (auto &o : obs) {
    if (!o.w) continue;
    o.x -= d;
    if (hits(o)) return false;
    if (o.x + o.w < DINO_X) {
      o.w = 0;
      gamePoint();
    }
  }
  if ((untilNext -= d) <= 0) spawn();
  return true;
}

uint32_t dinoDistance() { return distance; }
const DinoObstacle *dinoObstacles() { return obs; }
