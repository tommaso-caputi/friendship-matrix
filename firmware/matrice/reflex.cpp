#include "reflex.h"
#include "game.h"
#include "net.h"
#include "display.h"

static const uint8_t SOLO_ROUNDS = 5, MAX_ROUNDS = 9;  // MAX_ROUNDS: solo se continuano a pareggiare
static const uint16_t MISS_MS = 2000, FALSE_MS = 3000;  // non ha toccato; ha toccato prima della luce
static const uint16_t TOO_FAST_MS = 100;                // piu' veloce di cosi' ha tirato a indovinare
static const uint32_t WAIT_MIN = 1500, WAIT_MAX = 4500, SHOW_MS = 2500, LOST_MS = 10000;

static ReflexPhase phase = ReflexPhase::Sync;
static uint32_t phaseAt = 0, waitMs = 0;
static uint32_t litAt = 0;
static bool lit = false;      // la luce e' davvero accesa (litAt valido)
static bool begun = false;    // la corsa attuale e' stata impostata

static bool inviting = false;       // ho lanciato io e aspetto
static char inviter[7] = "", inviterName[24] = "";
static bool dueling = false;        // sfida in corso: se esco devo avvisare
static bool duel = false, host = false, aborted = false;
static char rival[7] = "", rivalName[24] = "";
static uint8_t round_ = 0, wins = 0, losses = 0, misses = 0;
static uint16_t mine = 0, theirs = 0, bestMs = 0;  // 0 = non ancora arrivato
static bool judged = false;

static void send(const char *what, const char *to = nullptr, int r = -1, const char *key = nullptr, int value = 0) {
  JsonDocument doc;
  doc["do"] = what;
  if (to) doc["to"] = to;
  if (r >= 0) doc["r"] = r;
  if (key) doc[key] = value;
  netSendDuel(doc);
}

static bool here(GameState s) { return gameId() == GameId::Reflex && gameState() == s; }

static void go(ReflexPhase p) {
  phase = p;
  phaseAt = millis();
}

static void startRound(uint8_t r, uint32_t wait) {
  round_ = r;
  waitMs = wait;
  mine = theirs = 0;
  judged = lit = false;
  go(ReflexPhase::Wait);
}

static void nextRound() {
  uint32_t wait = random(WAIT_MIN, WAIT_MAX + 1);
  if (duel) send("go", rival, round_ + 1, "wait", wait);
  startRound(round_ + 1, wait);
}

static void finishRound(uint16_t ms) {
  mine = ms;
  misses = ms == MISS_MS ? misses + 1 : 0;
  if (ms < MISS_MS && (!bestMs || ms < bestMs)) bestMs = ms;
  if (duel) send("time", rival, round_, "ms", ms);
  go(ReflexPhase::Result);
}

// Prima mossa della corsa: decide se e' una sfida o una partita da soli.
static void begin() {
  begun = true;
  if (inviter[0]) {
    duel = dueling = true;
    host = false;
    strlcpy(rival, inviter, sizeof(rival));
    strlcpy(rivalName, inviterName, sizeof(rivalName));
    inviter[0] = 0;
    send("join", rival);
    go(ReflexPhase::Sync);
    return;
  }
  if (!dueling) {  // nessuno ha accettato: da solo
    duel = false;
    host = true;
    if (inviting) send("cancel");
  }
  inviting = false;
  nextRound();
}

void reflexReset() {
  begun = lit = aborted = judged = false;
  phase = ReflexPhase::Sync;
  round_ = wins = losses = misses = 0;
  mine = theirs = bestMs = 0;
}

void reflexTouch() {
  if (phase != ReflexPhase::Wait && phase != ReflexPhase::Lit) return;
  int32_t ms = lit ? (int32_t)(gameTouchAt() - litAt) : -1;
  finishRound(ms < TOO_FAST_MS ? FALSE_MS : min<int32_t>(ms, MISS_MS));
}

static bool end(bool abort) {
  if (abort) {
    aborted = true;
    if (dueling) send("bye", rival);
  }
  dueling = false;
  gameSetScore(bestMs && bestMs < REFLEX_BASE ? REFLEX_BASE - bestMs : 0);
  return false;
}

bool reflexStep(float) {
  if (!begun) {
    begin();
    return true;
  }
  uint32_t t = millis() - phaseAt;
  if (aborted) return end(false);  // l'altro se n'e' andato
  switch (phase) {
    case ReflexPhase::Sync: return t < LOST_MS || end(true);
    case ReflexPhase::Wait:
      if (t >= waitMs) go(ReflexPhase::Lit);
      return true;
    case ReflexPhase::Lit:
      if (lit && millis() - litAt >= MISS_MS) finishRound(MISS_MS);
      return true;
    case ReflexPhase::Result: break;
  }
  if (duel && !theirs) return t < LOST_MS || end(true);
  if (!judged) {
    judged = true;
    phaseAt = millis();
    t = 0;
    if (duel && reflexOutcome() > 0) wins++;
    if (duel && reflexOutcome() < 0) losses++;
  }
  if (t < SHOW_MS) return true;
  bool over = duel ? max(wins, losses) >= REFLEX_WINS || round_ >= MAX_ROUNDS : round_ >= SOLO_ROUNDS;
  if (over) return end(false);
  if (misses >= 2) return end(true);  // non c'e' nessuno davanti al display
  if (host) nextRound();
  else if (t > LOST_MS) return end(true);  // il via non arriva
  return true;
}

void reflexOpen() {
  if (here(GameState::Ready) && inviter[0]) {
    gameTouch();
    return;
  }
  if (dueling) send("bye", rival);
  dueling = duel = false;
  inviter[0] = 0;
  gameStart(GameId::Reflex);
  inviting = true;
  send("invite");
}

bool reflexRematch() {
  if (!duel) return false;
  reflexOpen();
  return true;
}

void reflexLoop() {
  if (here(GameState::Run)) return;
  if (dueling) {
    dueling = false;
    send("bye", rival);
  }
  if (here(GameState::Ready)) return;
  if (inviting) send("cancel");
  inviting = false;
  inviter[0] = 0;
}

void reflexMessage(const char *pid, JsonVariantConst m) {
  const char *what = m["do"] | "", *to = m["to"] | "";
  bool forMe = !strcmp(to, S.id);

  if (!strcmp(what, "invite")) {
    bool waiting = here(GameState::Ready) && inviting;
    if (waiting && strcmp(pid, S.id) > 0) return;  // ci siamo sfidati insieme: comanda l'id piu' basso
    if (gameActive() && !waiting && !here(GameState::Over)) return;
    if (waiting) send("cancel");
    inviting = dueling = duel = false;
    gameStart(GameId::Reflex);
    strlcpy(inviter, pid, sizeof(inviter));
    strlcpy(inviterName, m["name"] | pid, sizeof(inviterName));
    displayWake();
    if (waiting) gameTouch();  // volevo giocare anch'io: accetto subito
    return;
  }

  // chi mi sfidava ha ritirato la sfida o gioca con un altro
  if (here(GameState::Ready) && !strcmp(pid, inviter) && !forMe) {
    gameStop();
    return;
  }
  if (!forMe) return;

  if (!strcmp(what, "join")) {
    if (!here(GameState::Ready) || !inviting) {
      if (!dueling || strcmp(pid, rival)) send("bye", pid);
      return;
    }
    duel = dueling = host = true;
    strlcpy(rival, pid, sizeof(rival));
    strlcpy(rivalName, m["name"] | pid, sizeof(rivalName));
    gameTouch();
    displayWake();
    return;
  }

  if (!dueling || strcmp(pid, rival)) return;
  int r = m["r"] | 0;
  if (!strcmp(what, "bye")) {
    dueling = false;
    aborted = true;
  } else if (!strcmp(what, "go") && !host && r == round_ + 1) {
    // il via arriva quando qui il round e' gia' deciso, magari un attimo prima che me ne accorga
    if (round_ && !judged) reflexStep(0);
    startRound(r, constrain(m["wait"] | 0, 500, 6000));
  } else if (!strcmp(what, "time") && r == round_) {
    theirs = constrain(m["ms"] | 0, 1, (int)FALSE_MS);
  }
}

ReflexPhase reflexPhase() { return phase; }
void reflexLit() {
  if (lit || phase != ReflexPhase::Lit) return;
  litAt = millis();
  lit = true;
}
bool reflexDuel() { return duel; }
const char *reflexInvitedBy() { return inviter[0] ? inviterName : ""; }
const char *reflexRival() { return rivalName; }
uint8_t reflexWins(bool me) { return me ? wins : losses; }
uint16_t reflexMs() { return mine < MISS_MS ? mine : 0; }
int reflexOutcome() {
  if (!duel) return mine < MISS_MS ? 1 : -1;
  if (!mine || !theirs || mine == theirs || (mine >= MISS_MS && theirs >= MISS_MS)) return 0;
  return mine < theirs ? 1 : -1;
}

void reflexSummary(char *out, size_t n) {
  if (duel && aborted) strlcpy(out, "Sfida interrotta", n);
  else if (duel) snprintf(out, n, "%s %u-%u", wins > losses ? "Vinto!" : wins < losses ? "Perso" : "Pari", wins, losses);
  else if (bestMs) snprintf(out, n, "%u ms", bestMs);
  else strlcpy(out, "Nessun tempo", n);
}
