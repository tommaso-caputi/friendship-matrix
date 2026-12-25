#pragma once
#include <Arduino.h>

/*
  Torre: un blocco va avanti e indietro, il tocco lo ferma sopra quello prima. Quello che sporge si perde,
  se non ne resta niente e' finita. Un punto per blocco. Tre incastri perfetti di fila allargano il blocco di 1.
*/

static const int TOWER_ROWS = 6;  // blocchi che si vedono, oltre a quello in movimento
struct TowerRow {
  int8_t x, w;
};

void towerReset();
void towerDrop();
bool towerStep(float dt);

int towerCount();                 // blocchi posati, base compresa
const TowerRow &towerRow(int i);  // 0 = in cima, fino a TOWER_ROWS - 1
TowerRow towerMoving();
