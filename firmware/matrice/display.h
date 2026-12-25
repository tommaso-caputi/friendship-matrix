#pragma once
#include "state.h"

bool displayBegin();       // false se l'OLED non risponde (la matrice funziona lo stesso)
void displayUpdate();      // nel loop: ridisegna al massimo ogni 200 ms
void displayWake();        // un evento: riporta l'OLED alla luminosita' piena
bool displayIsOff();  // OLED spento per inattivita'
