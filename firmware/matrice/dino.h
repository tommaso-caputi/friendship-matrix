#pragma once
#include <Arduino.h>

/*
  Il dinosauro: corre e salta gli ostacoli con un tocco. Un punto per ostacolo, sempre piu' veloce.
*/

static const int DINO_X = 3;       // prima colonna del dinosauro (4x4 pixel)
static const int DINO_GROUND = 7;  // riga del terreno
static const int DINO_OBSTACLES = 4;
struct DinoObstacle {
  float x;       // colonna a sinistra
  uint8_t w, h;  // w = 0: posto libero
};

void dinoReset();
void dinoJump();
bool dinoStep(float dt);

int dinoHeight();         // di quante righe e' sollevato
uint32_t dinoDistance();  // colonne percorse, per il terreno e le zampe
const DinoObstacle *dinoObstacles();
