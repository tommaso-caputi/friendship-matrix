#include "state.h"

LampState S;

bool timeValid() {
  return time(nullptr) > 1700000000;  // NTP sincronizzato
}

Peer *peerFind(const char *id, bool create) {
  for (uint8_t i = 0; i < S.peerCount; i++)
    if (strcmp(S.peers[i].id, id) == 0) return &S.peers[i];
  if (!create || S.peerCount >= MAX_PEERS) return nullptr;
  Peer &p = S.peers[S.peerCount++];
  memset(&p, 0, sizeof(p));
  strlcpy(p.id, id, sizeof(p.id));
  strlcpy(p.name, id, sizeof(p.name));  // finche' non arriva il nome vero
  return &p;
}

int matricesOnline() {
  int n = 0;
  for (uint8_t i = 0; i < S.peerCount; i++)
    if (S.peers[i].online && S.peers[i].matrix) n++;
  return n;
}

uint16_t groupBest(GameId g, const char **name) {
  uint16_t b = gameBest(g);
  const char *who = S.name;
  for (uint8_t i = 0; i < S.peerCount; i++)
    if (S.peers[i].best[(uint8_t)g] > b) b = S.peers[i].best[(uint8_t)g], who = S.peers[i].name;
  if (name) *name = who;
  return b;
}

int peersOnline() {
  int n = 0;
  for (uint8_t i = 0; i < S.peerCount; i++)
    if (S.peers[i].online) n++;
  return n;
}

const Peer *lastToucher() {
  const Peer *best = nullptr;
  for (uint8_t i = 0; i < S.peerCount; i++)
    if (S.peers[i].lastTouch && (!best || S.peers[i].lastTouch > best->lastTouch)) best = &S.peers[i];
  return best;
}

void showOverlay(Overlay o, uint32_t ms, const char *name, int value, const char *text) {
  S.overlay = o;
  S.overlayStart = millis();
  S.overlayUntil = S.overlayStart + ms;
  S.overlayValue = value;
  strlcpy(S.overlayName, name ? name : "", sizeof(S.overlayName));
  strlcpy(S.overlayText, text ? text : "", sizeof(S.overlayText));
}

void logAdd(bool out, const char *name, time_t ts, const char *msg) {
  LogEntry &e = S.log[S.logHead];
  e.out = out;
  e.ts = ts;
  strlcpy(e.name, name ? name : "", sizeof(e.name));
  strlcpy(e.msg, msg ? msg : "", sizeof(e.msg));
  S.logHead = (S.logHead + 1) % LOG_SIZE;
  if (S.logCount < LOG_SIZE) S.logCount++;
}

const LogEntry &logGet(uint8_t i) {
  return S.log[(S.logHead + LOG_SIZE - 1 - i) % LOG_SIZE];
}
