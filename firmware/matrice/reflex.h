#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

/*
  Riflessi: la matrice si accende a sorpresa, vince chi tocca prima. Sfida tra due display, o da soli.

  Ogni display misura il proprio tempo (da quando accende i LED a quando sente il tocco): il ritardo di internet non conta.
  Chi lancia il gioco invita tutti; il primo che tocca il cuore accetta. Se chi ha lanciato tocca prima, gioca da solo.
  Chi ha lanciato da' il via a ogni round; vince chi arriva a REFLEX_WINS round. Toccare prima della luce = round perso.

  Messaggi, non retained, su duel/<chi manda> (tutti hanno "name"):
    invite            sfido chi vuole             cancel         sfida ritirata
    join  to          accetto                     bye   to       me ne vado, o sono gia' occupato
    go    to r wait   round r, luce tra wait ms   time  to r ms  il mio tempo nel round r

  Il punteggio (record) e' REFLEX_BASE - millisecondi, cosi' anche qui il piu' alto e' il migliore; gameShown() lo riporta in ms.
*/

static const uint8_t REFLEX_WINS = 3;
static const uint16_t REFLEX_BASE = 1000;

enum class ReflexPhase : uint8_t { Sync, Wait, Lit, Result };  // Sync = ho accettato, aspetto il via

// regole per game.cpp
void reflexReset();
void reflexTouch();
bool reflexStep(float dt);

void reflexOpen();     // dall'app: lancia la sfida, o accetta quella arrivata
bool reflexRematch();  // tocco a sfida finita: rilancia; false = era una partita da soli
void reflexLoop();     // sempre, anche a gioco chiuso: avvisa l'altro se esco
void reflexMessage(const char *pid, JsonVariantConst m);

ReflexPhase reflexPhase();
void reflexLit();              // la matrice ha appena acceso la luce: parte il cronometro
bool reflexDuel();             // la partita (in corso o appena finita) e' una sfida
const char *reflexInvitedBy();  // nome di chi mi sfida, "" se nessuno
const char *reflexRival();
uint8_t reflexWins(bool mine);
uint16_t reflexMs();           // il mio tempo in questo round, 0 = tocco non valido
int reflexOutcome();           // round: 1 vinto, -1 perso, 0 pari o non ancora deciso
void reflexSummary(char *out, size_t n);  // risultato finale in una riga
