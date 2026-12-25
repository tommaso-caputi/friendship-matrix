#include "timer.h"

static const uint32_t MINUTE = 60UL * 1000;
static const uint32_t ALERT_PHASE_MS = 6000;  // cambio lavoro/pausa
static const uint32_t ALERT_END_MS = 30000;   // fine
static const int MAX_MIN = 180, MAX_ROUNDS = 8;

static TimerState state = TimerState::Idle;
static bool pomo = false, rest = false, shown = false;
static uint8_t roundNow = 1, rounds = 1;
static uint32_t workMs = 0, restMs = 0;
static uint32_t totalMs = 0;
static uint32_t endAt = 0;     // in corso: quando finisce la fase (millis)
static uint32_t pausedMs = 0;  // in pausa: quanto mancava

static const char *alertText = nullptr;
static uint32_t alertStart = 0, alertMs = 0;

static void alert(const char *text, uint32_t ms) {
  alertText = text;
  alertStart = millis();
  alertMs = ms;
}

static void stop() {
  state = TimerState::Idle;
  shown = false;
  alertText = nullptr;
}

static uint32_t minutes(JsonVariantConst v, int def) { return constrain(v | def, 1, MAX_MIN) * MINUTE; }

void timerCommand(JsonVariantConst c) {
  const char *a = c["do"] | "";
  if (!strcmp(a, "start")) {
    pomo = !strcmp(c["kind"] | "", "pomo");
    workMs = pomo ? minutes(c["work"], 25) : minutes(c["min"], 10);
    restMs = minutes(c["rest"], 5);
    rounds = pomo ? constrain(c["rounds"] | 4, 1, MAX_ROUNDS) : 1;
    roundNow = 1;
    rest = false;
    totalMs = workMs;
    endAt = millis() + totalMs;
    alertText = nullptr;
    state = TimerState::Run;
    shown = true;
  } else if (!strcmp(a, "pause")) {
    if (state != TimerState::Run) return;
    pausedMs = timerLeftMs();
    state = TimerState::Pause;
  } else if (!strcmp(a, "resume")) {
    if (state != TimerState::Pause) return;
    endAt = millis() + pausedMs;
    state = TimerState::Run;
    shown = true;
  } else if (!strcmp(a, "show")) {
    timerShow(true);
  } else if (!strcmp(a, "stop")) {
    stop();
  }
}

void timerTick() {
  uint32_t now = millis();
  if (alertText && now - alertStart >= alertMs) timerDismiss();
  if (state != TimerState::Run || (int32_t)(now - endAt) < 0) return;

  if (!pomo || (!rest && roundNow >= rounds)) {
    state = TimerState::Done;
    alert("Fine", ALERT_END_MS);
    return;
  }
  rest = !rest;
  if (!rest) roundNow++;
  totalMs = rest ? restMs : workMs;
  endAt += totalMs;  // dalla fine della fase prima: niente ritardi che si sommano
  alert(rest ? "Pausa" : "Via!", ALERT_PHASE_MS);
}

TimerState timerState() { return state; }
bool timerActive() { return state == TimerState::Run || state == TimerState::Pause; }
bool timerShown() { return shown && timerActive(); }
void timerShow(bool on) { shown = on && timerActive(); }
bool timerIsPomodoro() { return pomo; }
bool timerIsRest() { return rest; }
uint8_t timerRound() { return roundNow; }
uint8_t timerRounds() { return rounds; }
uint32_t timerTotalMs() { return totalMs; }

uint32_t timerLeftMs() {
  if (state == TimerState::Pause) return pausedMs;
  if (state != TimerState::Run) return 0;
  int32_t left = endAt - millis();
  return left > 0 ? left : 0;
}

const char *timerAlert() { return alertText; }

void timerHoldAlert() { alertStart = millis(); }

bool timerDismiss() {
  if (!alertText) return false;
  alertText = nullptr;
  if (state == TimerState::Done) stop();
  return true;
}

void timerToJson(JsonObject o) {
  static const char *const NAMES[] = {"idle", "run", "pause", "done"};
  o["state"] = NAMES[(uint8_t)state];
  if (state == TimerState::Idle) return;
  o["kind"] = pomo ? "pomo" : "timer";
  o["rest"] = rest;
  o["round"] = roundNow;
  o["rounds"] = rounds;
  o["total"] = totalMs;
  o["shown"] = timerShown();
}
