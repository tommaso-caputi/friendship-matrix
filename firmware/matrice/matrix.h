#pragma once
#include "state.h"
#include <ArduinoJson.h>

/*
  Matrice LED MAX7219 (4 moduli 8x8 = 32x8 pixel) sul davanti.

  Uso normale, scelto dall'app: orologio, meteo, un testo (fisso se ci sta, altrimenti scorre), un disegno o spenta.
  Disegno = 32 colonne da 8 bit (bit 0 = riga in alto, colonna 0 a sinistra), scritto come 64 cifre esadecimali.
  Quando arriva un segnale, qualunque sia la modalita' (anche spenta): cornice che lampeggia,
  cuore che batte, poi scorre "<nome> ti pensa <cuore>". Poi torna alla modalita' di prima.
*/

enum class MatrixMode : uint8_t { Clock, Text, Off, Draw, Weather };  // Weather = icona + temperatura, alternata all'orologio se alt

void matrixBegin();
void matrixUpdate();                      // nel loop
void matrixIncoming(const char *name, bool together = false);  // e' arrivato un segnale; together = batti cinque
void matrixMessage(const char *name, const char *text, uint8_t repeats = 3);
void matrixDrawing(const char *name, const char *hex);  // disegno da un'altra matrice: segnale, "nome:", poi il disegno per 10 s
bool matrixParseDrawing(const char *hex, uint8_t cols[32]);  // 64 cifre esadecimali -> 32 colonne; false se non valido  // e' arrivato un messaggio: come il segnale, poi scorre "nome: testo" 3 volte
int matrixCleanText(const char *in, char *out, size_t n);  // tiene solo i caratteri che il font sa disegnare (UTF-8)
void matrixSent();                        // conferma breve del mio segnale
void matrixToggle();                      // tocco lungo: spegne / riaccende con la modalita' di prima
bool matrixIsOn();
void matrixConfigure(JsonVariantConst c);  // dall'app: {"mode","text","draw","bright","speed","alt","wx","night"}, solo i campi presenti
void matrixToJson(JsonObject o);
