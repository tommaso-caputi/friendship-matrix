#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

/*
  Meteo da Open-Meteo (gratis, senza chiave): temperatura e tipo di tempo della citta' scelta dall'app.
  Si aggiorna ogni 15 minuti in un task a parte (la richiesta HTTP non blocca le animazioni della matrice).

  Dall'app: {"lat":45.46,"lon":9.19,"place":"Milano"} dentro il comando "matrix" (campo "wx").
  Verso l'app: {"place","lat","lon","t","c","day","ts"} (t, c, day, ts solo quando c'e' un dato).
*/

struct Weather {
  bool valid;   // c'e' un dato recente (meno di 3 ore)
  int temp;     // gradi, arrotondati
  int code;     // codice WMO (0 sereno, 3 coperto, 61 pioggia...)
  bool day;     // giorno o notte (sole o luna)
  time_t at;    // quando e' stato letto (0 se l'orologio non era sincronizzato)
};

void weatherBegin();
Weather weatherNow();
bool weatherHasPlace();
void weatherConfigure(JsonVariantConst c);  // nuova localita': aggiorna subito
void weatherToJson(JsonObject o);
