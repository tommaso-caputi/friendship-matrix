#include "tower.h"
#include "game.h"
#include <math.h>

static const int COLS = 32, START_W = 12, PERFECT_FOR_BONUS = 3;
static const float SPEED0 = 13, SPEED_MAX = 38, SPEED_UP = 0.7f;  // colonne al secondo

static TowerRow rows[TOWER_ROWS];
static int count = 0, w = START_W, dir = 1, perfect = 0;
static float x = 0;
static bool lost = false;

static void next() {
  dir = count % 2 ? 1 : -1;  // un lato per volta
  x = dir > 0 ? 0 : COLS - w;
}

static void place(int px) {
  for (int i = TOWER_ROWS - 1; i > 0; i--) rows[i] = rows[i - 1];
  rows[0] = {(int8_t)px, (int8_t)w};
  count++;
  next();
}

void towerReset() {
  count = perfect = 0;
  w = START_W;
  lost = false;
  for (auto &r : rows) r = {0, 0};
  place((COLS - START_W) / 2);
}

void towerDrop() {
  if (lost) return;
  int at = lroundf(x);
  const TowerRow &top = rows[0];
  int left = max(at, (int)top.x), right = min(at + w, top.x + top.w);
  if (right <= left) {
    lost = true;  // il prossimo step chiude la partita
    return;
  }
  perfect = right - left == w ? perfect + 1 : 0;
  w = right - left;
  if (perfect == PERFECT_FOR_BONUS) {
    perfect = 0;
    if (w < START_W) {
      w++;
      if (left + w > COLS) left--;
    }
  }
  gamePoint();
  place(left);
}

bool towerStep(float dt) {
  if (lost) return false;
  x += dir * min(SPEED_MAX, SPEED0 + SPEED_UP * gameScore()) * dt;
  if (x <= 0) x = 0, dir = 1;
  if (x >= COLS - w) x = COLS - w, dir = -1;
  return true;
}

int towerCount() { return count; }
const TowerRow &towerRow(int i) { return rows[i]; }
TowerRow towerMoving() { return {(int8_t)lroundf(x), (int8_t)w}; }
