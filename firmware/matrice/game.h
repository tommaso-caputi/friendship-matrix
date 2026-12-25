#pragma once
#include <Arduino.h>

/*
  Giochi a un tocco sulla matrice. Qui c'e' la parte comune: partenza, corsa, fine, punti, record.
  Le regole di ognuno stanno in dino.cpp, tower.cpp, flappy.cpp e reflex.cpp (che e' anche una sfida a due); i disegni in matrix.cpp e display.cpp;
  i record li condivide net.cpp.

  Ready = fermo, il primo tocco fa partire. Over = finita: per qualche secondo un tocco rigioca, poi si esce da soli.
  Per aggiungere un gioco: un GameId, una riga in GAMES (game.cpp), il disegno in matrix.cpp e app/src/games.ts.
*/

enum class GameId : uint8_t { Dino, Tower, Flappy, Reflex };
static const uint8_t GAME_COUNT = 4;
enum class GameState : uint8_t { Idle, Ready, Run, Over };

// Quello che ogni gioco deve saper fare.
struct GameRules {
  const char *key;     // nei topic, nelle preferenze e nei messaggi con l'app
  const char *title;
  const char *where;   // "record al dinosauro"
  void (*reset)();
  void (*touch)();
  bool (*step)(float dt);  // avanza di dt secondi; false = partita finita
};
const GameRules &gameRules(GameId id);
bool gameByKey(const char *key, GameId &id);

void gameStart(GameId id);
void gameStop();
void gameTouch(uint32_t at = millis());  // parte / gioca / rigioca; at = quando e' stato toccato
uint32_t gameTouchAt();
void gameTick(uint16_t recordToBeat);  // nel loop; recordToBeat = record del gruppo nel gioco attuale

GameId gameId();
GameState gameState();
bool gameActive();
bool gameBusy();         // in corsa, o punteggio appena uscito: segnali e avvisi aspettano
uint32_t gameStateMs();  // da quanto siamo in questo stato
uint16_t gameScore();
void gamePoint();        // lo chiamano i giochi
void gameSetScore(uint16_t s);
uint16_t gameShown(GameId id, uint16_t points);  // come si scrive un punteggio: punti, o millisecondi nei riflessi
bool gameNewRecord();    // l'ultima partita ha battuto il record del gruppo
uint32_t gameMaxGap();   // attesa piu' lunga tra due giri del loop nell'ultima corsa (ms): se e' alta si va a scatti

uint16_t gameBest(GameId id);               // il mio record
void gameSetBest(GameId id, uint16_t b);    // tiene il piu' alto
