#include "night.h"

static const int DAY = 24 * 60;
static bool on = false, off = false;       // off = LED spenti invece che al minimo
static int from = 23 * 60, to = 7 * 60;
static bool active = false, revealed = false;

static bool inWindow(int m) {
  if (!on || m < 0 || from == to) return false;
  return from < to ? m >= from && m < to : m >= from || m < to;  // di solito passa la mezzanotte
}

void nightTick(int minuteOfDay) {
  active = inWindow(minuteOfDay);
  if (!active) revealed = false;
}

bool nightActive() { return active; }
bool nightCanBlank() { return active && off; }
bool nightBlank() { return nightCanBlank() && !revealed; }
void nightReveal(bool r) { revealed = r && nightCanBlank(); }

void nightConfigure(JsonVariantConst c) {
  if (c["on"].is<bool>()) on = c["on"];
  if (c["off"].is<bool>()) off = c["off"];
  if (c["from"].is<int>()) from = constrain(c["from"].as<int>(), 0, DAY - 1);
  if (c["to"].is<int>()) to = constrain(c["to"].as<int>(), 0, DAY - 1);
  revealed = false;  // ha cambiato la notte: vuole vedere l'effetto
}

void nightToJson(JsonObject o) {
  o["on"] = on;
  o["from"] = from;
  o["to"] = to;
  o["off"] = off;
  o["now"] = nightActive();
  o["blank"] = nightBlank();
}

uint32_t nightPack() { return (uint32_t)on | (uint32_t)off << 1 | (uint32_t)from << 2 | (uint32_t)to << 13; }
void nightUnpack(uint32_t v) {
  int f = v >> 2 & 0x7FF, t = v >> 13 & 0x7FF;
  if (f >= DAY || t >= DAY) return;
  on = v & 1;
  off = v >> 1 & 1;
  from = f;
  to = t;
}
