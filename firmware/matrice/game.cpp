#include "game.h"
#include "dino.h"
#include "tower.h"
#include "flappy.h"
#include "reflex.h"

static const GameRules GAMES[GAME_COUNT] = {
  {"dino", "Dinosauro", "al dinosauro", dinoReset, dinoJump, dinoStep},
  {"tower", "Torre", "alla torre", towerReset, towerDrop, towerStep},
  {"flappy", "Flappy", "a Flappy", flappyReset, flappyFlap, flappyStep},
  {"reflex", "Riflessi", "ai riflessi", reflexReset, reflexTouch, reflexStep},
};

static const uint32_t STEP_MS = 10;
static const uint32_t READY_MS = 30000, OVER_MS = 12000, OVER_BUSY_MS = 3500, OVER_GUARD_MS = 700;
static const uint32_t AWAY_MS = 20000;  // in corsa senza toccare: se n'e' andato, chiudo (la torre da sola non finirebbe mai)

static GameId id = GameId::Dino;
static GameState state = GameState::Idle;
static uint32_t stateAt = 0, simAt = 0, tickAt = 0, touchAt = 0, maxGap = 0;
static uint32_t pressedAt = 0;
static uint16_t score = 0, best[GAME_COUNT] = {};
static bool newRecord = false;

const GameRules &gameRules(GameId g) { return GAMES[(uint8_t)g]; }
bool gameByKey(const char *key, GameId &out) {
  for (uint8_t i = 0; i < GAME_COUNT; i++)
    if (!strcmp(GAMES[i].key, key)) {
      out = (GameId)i;
      return true;
    }
  return false;
}

static void go(GameState s) {
  state = s;
  stateAt = millis();
}

static void reset() {
  score = 0;
  newRecord = false;
  gameRules(id).reset();
}

static void run() {
  reset();
  simAt = tickAt = touchAt = millis();
  maxGap = 0;
  go(GameState::Run);
}

void gameStart(GameId g) {
  id = g;
  reset();
  go(GameState::Ready);
}
void gameStop() { go(GameState::Idle); }

void gameTouch(uint32_t at) {
  pressedAt = at;
  switch (state) {
    case GameState::Ready: run(); break;
    case GameState::Over:
      if (gameStateMs() <= OVER_GUARD_MS) break;  // i tocchi nervosi dopo l'urto non contano
      if (id != GameId::Reflex || !reflexRematch()) run();
      break;
    case GameState::Run:
      touchAt = millis();
      gameRules(id).touch();
      break;
    default: break;
  }
}

void gameTick(uint16_t recordToBeat) {
  uint32_t now = millis();
  if (state == GameState::Ready && now - stateAt > READY_MS) gameStop();
  if (state == GameState::Over && now - stateAt > OVER_MS) gameStop();
  if (state != GameState::Run) return;
  maxGap = max(maxGap, now - tickAt);
  tickAt = now;
  if (now - simAt > 250) simAt = now - STEP_MS;  // il loop si e' fermato un attimo: non recupero, sarebbe un salto in avanti
  bool alive = id == GameId::Reflex || now - touchAt < AWAY_MS;  // i riflessi se ne accorgono da soli
  while (alive && now - simAt >= STEP_MS) {
    simAt += STEP_MS;
    alive = gameRules(id).step(STEP_MS / 1000.0f);
  }
  if (alive) return;
  newRecord = score > recordToBeat && score > gameBest(id);
  gameSetBest(id, score);
  go(GameState::Over);
}

GameId gameId() { return id; }
GameState gameState() { return state; }
bool gameActive() { return state != GameState::Idle; }
uint32_t gameStateMs() { return millis() - stateAt; }
bool gameBusy() { return state == GameState::Run || (state == GameState::Over && gameStateMs() < OVER_BUSY_MS); }
uint16_t gameScore() { return score; }
void gamePoint() { score++; }
void gameSetScore(uint16_t s) { score = s; }
uint16_t gameShown(GameId g, uint16_t p) { return g == GameId::Reflex && p ? REFLEX_BASE - p : p; }
uint32_t gameTouchAt() { return pressedAt; }
bool gameNewRecord() { return newRecord; }
uint32_t gameMaxGap() { return maxGap; }
uint16_t gameBest(GameId g) { return best[(uint8_t)g]; }
void gameSetBest(GameId g, uint16_t b) {
  if (b > best[(uint8_t)g]) best[(uint8_t)g] = b;
}
