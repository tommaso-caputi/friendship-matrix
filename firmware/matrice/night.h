#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

/*
  Modalita' notte: in una fascia oraria la matrice va alla luminosita' minima, oppure si spegne.
  Solo la logica (matrix.cpp e display.cpp la applicano). Segnali, messaggi e timer si vedono lo stesso, al minimo.

  Con "LED spenti" il tocco lungo (o scegliere una modalita' dall'app) li riaccende al minimo fino a fine notte.
  Serve l'ora giusta: finche' l'orologio non e' sincronizzato la notte non scatta.
*/

void nightTick(int minuteOfDay);  // nel loop: minuti da mezzanotte, -1 = ora sconosciuta
bool nightActive();               // siamo nella fascia
bool nightBlank();                // ... e i LED devono stare spenti
bool nightCanBlank();             // siamo nella fascia e il livello e' "spenti" (anche se riaccesi a mano)
void nightReveal(bool on);        // riaccendi / rispegni a mano, vale fino a fine notte

void nightConfigure(JsonVariantConst c);  // {"on","from","to","off"}: solo i campi presenti, minuti da mezzanotte
void nightToJson(JsonObject o);
uint32_t nightPack();                     // impostazioni in un numero, per salvarle
void nightUnpack(uint32_t v);
