#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

/*
  Timer e pomodoro: solo la logica del tempo, senza disegnare (lo fanno matrix.cpp e display.cpp).

  E' uno strato sopra la modalita' della matrice (orologio, testo...): mentre e' "shown" copre la modalita',
  quando finisce o lo fermi si torna a quello che c'era. Se scegli un'altra modalita' continua di nascosto
  e l'avviso finale si vede lo stesso.

  Pomodoro: lavoro, pausa, lavoro... per "rounds" volte; dopo l'ultimo lavoro finisce (niente pausa).
  Usa millis(): funziona anche senza internet, ma si perde se la matrice si riavvia.
*/

enum class TimerState : uint8_t { Idle, Run, Pause, Done };  // Done = tempo scaduto, avviso in corso

void timerCommand(JsonVariantConst c);  // comando "timer" dall'app, vedi ble.h
void timerTick();                       // nel loop: cambia fase, fa partire e finire gli avvisi

TimerState timerState();
bool timerActive();       // in corso o in pausa
bool timerShown();        // la matrice deve mostrarlo
void timerShow(bool on);  // mostra/nascondi senza fermarlo
bool timerIsPomodoro();
bool timerIsRest();       // pomodoro: siamo nella pausa
uint8_t timerRound();
uint8_t timerRounds();
uint32_t timerLeftMs();
uint32_t timerTotalMs();  // durata della fase attuale

const char *timerAlert();  // testo dell'avviso da mostrare adesso, nullptr = nessuno
void timerHoldAlert();       // l'avviso aspetta: ricomincia da capo
bool timerDismiss();       // toglie l'avviso (tocco breve); false se non ce n'era uno

void timerToJson(JsonObject o);  // senza "left", che cambia di continuo: lo aggiunge ble.cpp quando manda lo stato
