#pragma once
#include <Arduino.h>

/*
  Il dinosauro: corre sulla matrice e salta gli ostacoli con un tocco. Un punto per ostacolo, sempre piu' veloce.
  Qui c'e' solo il gioco (posizioni, urti, punti): lo disegnano matrix.cpp e display.cpp, il record lo condivide net.cpp.

  Ready = fermo, il primo tocco fa partire. Over = finita: per qualche secondo un tocco rigioca, poi si esce da soli.
*/

enum class DinoState : uint8_t { Idle, Ready, Run, Over };

static const int DINO_X = 3;       // prima colonna del dinosauro (4x4 pixel)
static const int DINO_GROUND = 7;  // riga del terreno
static const int DINO_OBSTACLES = 4;
struct DinoObstacle {
  float x;       // colonna a sinistra
  uint8_t w, h;  // w = 0: posto libero
};

void dinoStart();
void dinoStop();
void dinoTouch();                     // salta / parte / rigioca
void dinoTick(uint16_t recordToBeat);  // nel loop; recordToBeat = record del gruppo

DinoState dinoState();
bool dinoActive();
bool dinoBusy();  // in corsa, o punteggio appena uscito: segnali e avvisi aspettano
uint32_t dinoStateMs();  // da quanto siamo in questo stato
int dinoHeight();        // di quante righe e' sollevato
uint32_t dinoDistance();  // colonne percorse, per il terreno e le zampe
const DinoObstacle *dinoObstacles();
uint16_t dinoScore();
bool dinoNewRecord();  // l'ultima partita ha battuto il record del gruppo

uint32_t dinoMaxGap();  // attesa piu' lunga tra due giri del loop nell'ultima corsa (ms): se e' alta il gioco va a scatti

uint16_t dinoBest();  // il mio record
void dinoSetBest(uint16_t b);  // tiene il piu' alto
