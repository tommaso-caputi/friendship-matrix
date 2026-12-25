#pragma once
#include <Arduino.h>

/*
  Batti cinque: due display che si toccano quasi insieme. Qui si decide solo se e' successo.

  Di solito chi tocca per secondo ha gia' ricevuto il primo tocco: decide lui, e lo scrive nel suo ("both": id del primo),
  cosi' i due display sono sempre d'accordo. Se invece i tocchi si incrociano in viaggio nessuno dei due lo scrive:
  allora ognuno vede arrivare quello dell'altro subito dopo aver mandato il proprio.
*/

static const uint32_t TOGETHER_MS = 10000;  // tempo per rispondere
static const uint32_t TOGETHER_CROSS_MS = 2000;  // tocchi incrociati: ritardo massimo di internet

const char *togetherWith();                          // se tocco adesso: id di chi mi ha appena toccato, "" se nessuno
void togetherSent();                                 // ho mandato il tocco
bool togetherReceived(const char *pid, bool marked);  // tocco in arrivo, marked = "both" sono io; true = insieme
