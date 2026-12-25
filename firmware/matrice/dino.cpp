#include "dino.h"
#include <math.h>

static const int COLS = 32;
static const uint32_t STEP_MS = 10;
static const float JUMP_SLOW = 0.62f, JUMP_FAST = 0.38f, JUMP_H = 4.0f;  // durata del salto (piano / al massimo) e altezza
static const float SPEED0 = 14, SPEED_MAX = 36, SPEED_UP = 0.4f;  // colonne al secondo, e quanto cresce a ogni punto
static const float TALL_SPEED = 19;                      // sotto questa velocita' niente ostacoli alti 3: non si salterebbero
static const uint32_t BUFFER_MS = 120;                   // tocco poco prima di atterrare: salta appena tocca terra
static const uint32_t READY_MS = 30000, OVER_MS = 12000, OVER_BUSY_MS = 3500, OVER_GUARD_MS = 700;

static DinoState state = DinoState::Idle;
static uint32_t stateAt = 0, simAt = 0;
static uint32_t tickAt = 0, maxGap = 0;
static float airS = -1;  // da quanto e' in aria, -1 = a terra
static float jumpS = JUMP_SLOW;  // durata del salto in corso
static uint32_t wantJumpAt = 0;
static bool wantJump = false;
static float distance = 0, untilNext = 0;
static DinoObstacle obs[DINO_OBSTACLES];
static uint16_t score = 0, best = 0;
static bool newRecord = false;

static void go(DinoState s) {
  state = s;
  stateAt = millis();
}

static float speed() { return min(SPEED_MAX, SPEED0 + SPEED_UP * score); }

static float jumpTime() { return JUMP_SLOW - (JUMP_SLOW - JUMP_FAST) * (speed() - SPEED0) / (SPEED_MAX - SPEED0); }

static void reset() {
  for (auto &o : obs) o.w = 0;
  score = 0;
  distance = 0;
  airS = -1;
  wantJump = false;
  newRecord = false;
  untilNext = 0;
}

void dinoStart() {
  reset();
  go(DinoState::Ready);
}
void dinoStop() { go(DinoState::Idle); }

static void run() {
  reset();
  simAt = tickAt = millis();
  maxGap = 0;
  go(DinoState::Run);
}

void dinoTouch() {
  switch (state) {
    case DinoState::Ready: run(); break;
    case DinoState::Over:
      if (dinoStateMs() > OVER_GUARD_MS) run();  // i tocchi nervosi dopo l'urto non contano
      break;
    case DinoState::Run:
      wantJump = true;
      wantJumpAt = millis();
      break;
    default: break;
  }
}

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

static bool step() {  // false = urto
  const float dt = STEP_MS / 1000.0f;
  if (airS >= 0 && (airS += dt) >= jumpS) airS = -1;
  if (wantJump && airS < 0) {
    if (simAt - wantJumpAt <= BUFFER_MS || (int32_t)(simAt - wantJumpAt) < 0) {
      airS = 0;
      jumpS = jumpTime();
    }
    wantJump = false;
  }
  float d = speed() * dt;
  distance += d;
  for (auto &o : obs) {
    if (!o.w) continue;
    o.x -= d;
    if (hits(o)) return false;
    if (o.x + o.w < DINO_X) {
      o.w = 0;
      score++;
    }
  }
  if ((untilNext -= d) <= 0) spawn();
  return true;
}

void dinoTick(uint16_t recordToBeat) {
  uint32_t now = millis();
  if (state == DinoState::Ready && now - stateAt > READY_MS) dinoStop();
  if (state == DinoState::Over && now - stateAt > OVER_MS) dinoStop();
  if (state != DinoState::Run) return;
  maxGap = max(maxGap, now - tickAt);
  tickAt = now;
  if (now - simAt > 250) simAt = now - STEP_MS;  // il loop si e' fermato un attimo: non recupero, sarebbe un salto in avanti
  while (now - simAt >= STEP_MS) {
    simAt += STEP_MS;
    if (step()) continue;
    newRecord = score > recordToBeat && score > best;
    dinoSetBest(score);
    go(DinoState::Over);
    return;
  }
}

DinoState dinoState() { return state; }
bool dinoActive() { return state != DinoState::Idle; }
uint32_t dinoStateMs() { return millis() - stateAt; }
bool dinoBusy() { return state == DinoState::Run || (state == DinoState::Over && dinoStateMs() < OVER_BUSY_MS); }
uint32_t dinoDistance() { return distance; }
const DinoObstacle *dinoObstacles() { return obs; }
uint16_t dinoScore() { return score; }
bool dinoNewRecord() { return newRecord; }
uint32_t dinoMaxGap() { return maxGap; }
uint16_t dinoBest() { return best; }
void dinoSetBest(uint16_t b) {
  if (b > best) best = b;
}
