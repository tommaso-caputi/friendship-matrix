#pragma once
#include <Arduino.h>

/*
  Flappy: l'uccellino cade, ogni tocco gli da' una spinta in su. Bisogna passare nei varchi; un punto per varco.
  Toccare terra e' la fine, il soffitto no.
*/

static const int FLAPPY_X = 6, FLAPPY_W = 2;  // colonne dell'uccellino (alto 1)
static const int FLAPPY_PIPE_W = 2, FLAPPY_PIPES = 4;
struct FlappyPipe {
  float x;
  int8_t top, gap;  // prima riga libera e quante; gap = 0: posto libero
};

void flappyReset();
void flappyFlap();
bool flappyStep(float dt);

int flappyRow();
bool flappyRising();
const FlappyPipe *flappyPipes();
