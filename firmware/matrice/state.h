#pragma once
#include <Arduino.h>
#include <time.h>
#include "config.h"
#include "game.h"

enum class WifiState : uint8_t { NotConfigured, Connecting, Connected, Failed };

// Un'altra matrice (o un telefono) del gruppo, ricostruita dai messaggi retained.
struct Peer {
  char id[7];
  char name[24];
  bool online;
  bool matrix;       // e' una matrice (sa mostrare i messaggi); le lampade no
  time_t lastTouch;  // 0 = mai
  uint16_t best[GAME_COUNT];  // record ai giochi, 0 = mai giocato
};

// Registro degli ultimi segnali, inviati e ricevuti.
struct LogEntry {
  bool out;        // true = l'ho mandato io
  char name[24];   // chi l'ha mandato (per quelli in arrivo)
  time_t ts;       // 0 se l'orologio non era ancora sincronizzato
  char msg[MX_TEXT_MAX + 1];  // testo del messaggio, vuoto = semplice tocco
};

enum class Overlay : uint8_t { None, Incoming, Message, Sent, NotSent, DeskToggle, ResetHint, Restarting };

struct LampState {
  // identita'
  char id[7];      // ultimi 3 byte del MAC, es. "a1b2c3"
  char name[24];

  // rete
  WifiState wifi;
  char ssid[33];
  uint8_t wifiFailReason;
  bool mqtt;
  bool bleClient;  // un telefono e' collegato via Bluetooth

  // altre matrici
  Peer peers[MAX_PEERS];
  uint8_t peerCount;

  // registro (buffer circolare)
  LogEntry log[LOG_SIZE];
  uint8_t logCount, logHead;

  // schermata temporanea sopra quella normale
  Overlay overlay;
  uint32_t overlayStart, overlayUntil;
  char overlayName[24];
  char overlayText[MX_TEXT_MAX + 1];  // testo del messaggio in arrivo
  uint8_t overlayDraw[32];            // disegno in arrivo (se overlayHasDraw)
  bool overlayHasDraw;
  int overlayValue;
};

extern LampState S;

bool timeValid();
Peer *peerFind(const char *id, bool create);
uint16_t groupBest(GameId g, const char **name = nullptr);  // record piu' alto del gruppo (io compreso) e di chi e'
int peersOnline();          // altri dispositivi online, matrici e lampade (me escluso)
int matricesOnline();       // solo le altre matrici online (quelle che vedono i messaggi)
const Peer *lastToucher();  // chi mi ha toccato per ultimo, nullptr se nessuno
void showOverlay(Overlay o, uint32_t ms, const char *name = nullptr, int value = 0, const char *text = nullptr);

void logAdd(bool out, const char *name, time_t ts, const char *msg = nullptr);
const LogEntry &logGet(uint8_t i);  // 0 = il piu' recente
